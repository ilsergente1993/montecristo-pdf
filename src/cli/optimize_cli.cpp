#ifdef PDFVIEWER_WITH_CLI_OPTIONS
#include "optimize_cli.h"

#include <glib.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>
#include "../worker/page_load.h"

#include "../core/sig_rewrite_warning.h"
#include "../worker/pdf_optimize.h"
#include "../worker/safe_write.h"
#include "../worker/sig_verify.h"

namespace {

gint64 file_size_or_zero(const char *path) {
    GStatBuf st;
    return g_stat(path, &st) == 0 ? (gint64)st.st_size : 0;
}

gboolean same_file(const char *a, const char *b) {
#ifndef _WIN32
    GStatBuf sa, sb;
    if (g_stat(a, &sa) == 0 && g_stat(b, &sb) == 0) return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
#endif
    char *ca = g_canonicalize_filename(a, NULL), *cb = g_canonicalize_filename(b, NULL);
#ifdef _WIN32
    gboolean same = g_ascii_strcasecmp(ca, cb) == 0;
#else
    gboolean same = strcmp(ca, cb) == 0;
#endif
    g_free(ca);
    g_free(cb);
    return same;
}

struct OptimizeSave {
    pdf_document *pdoc;
    const OptimizeOptions *o;
    OptimizeNotes notes;
};

void write_optimized(fz_context *ctx, const char *path, void *data) {
    OptimizeSave *s = (OptimizeSave *)data;
    pdf_optimize_apply_ex(ctx, s->pdoc, s->o, &s->notes);
    pdf_write_options w = pdf_optimize_write_options(s->o);
    pdf_save_document(ctx, s->pdoc, path, &w);
}

double pages_area(fz_context *ctx, fz_document *doc, int *pages) {
    double area = 0;
    fz_var(area);
    *pages = 0;
    fz_try(ctx) {
        int n = fz_count_pages(ctx, doc);
        for (int i = 0; i < n; i++) {
            fz_page *page = page_load(ctx, doc, i);
            fz_rect r = fz_bound_page(ctx, page);
            fz_drop_page(ctx, page);
            area += (double)(r.x1 - r.x0) * (double)(r.y1 - r.y0);
        }
        *pages = n;
    }
    fz_catch(ctx) {
        fz_ignore_error(ctx);
        area = 0;
    }
    return area;
}

void print_notes(FILE *out, const OptimizeNotes *n) {
    if (n->xfa_kept)
        fprintf(out, "%s\n", _("This is a dynamic XFA form: its XFA data, scripts included, was kept, because removing it would empty the form."));
    if (n->images_not_reencoded > 0) {
        fprintf(out, _("JBIG2 or JPEG 2000 images that could not be converted and were left unchanged: %d."), n->images_not_reencoded);
        fputc('\n', out);
    }
    if (n->was_repaired) fprintf(out, "%s\n", _("The file structure was damaged and has been rebuilt."));
    if (n->old_versions > 0) {
        fprintf(out, _("Earlier saved versions inside the file, not kept: %d."), n->old_versions);
        fputc('\n', out);
    }
}

void print_sizes(FILE *out, gint64 before, gint64 after) {
    char *b = g_format_size((guint64)before), *a = g_format_size((guint64)after);
    int saved = before > 0 ? (int)(100 - (100 * after + before / 2) / before) : 0;
    if (saved >= 0) fprintf(out, _("From %s to %s (%d%% smaller)."), b, a, saved);
    else fprintf(out, _("From %s to %s (%d%% larger)."), b, a, -saved);
    fputc('\n', out);
    g_free(a);
    g_free(b);
}

char *read_password_stdin(void) {
    char buf[1024];
    gboolean tty = FALSE;
#ifndef _WIN32
    struct termios old_t;
    if (isatty(STDIN_FILENO) && tcgetattr(STDIN_FILENO, &old_t) == 0) {
        tty = TRUE;
        struct termios t = old_t;
        t.c_lflag &= ~(tcflag_t)ECHO;
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &t);
    }
#else
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (h && h != INVALID_HANDLE_VALUE && GetConsoleMode(h, &mode)) {
        tty = TRUE;
        SetConsoleMode(h, mode & ~(DWORD)ENABLE_ECHO_INPUT);
    }
#endif
    if (tty) {
        fprintf(stderr, "%s", _("Password: "));
        fflush(stderr);
    }
    char *got = fgets(buf, sizeof buf, stdin);
#ifndef _WIN32
    if (tty) tcsetattr(STDIN_FILENO, TCSAFLUSH, &old_t);
#else
    if (tty) SetConsoleMode(h, mode);
#endif
    if (tty) fputc('\n', stderr);
    if (!got) return NULL;
    buf[strcspn(buf, "\r\n")] = '\0';
    char *pw = g_strdup(buf);
    memset(buf, 0, sizeof buf);
    return pw;
}

void quiet_mupdf(void *, const char *) {}

void wipe_free(char *s) {
    if (!s) return;
    volatile char *p = s;
    while (*p) *p++ = '\0';
    g_free(s);
}

#ifdef _WIN32

void attach_parent_console(void) {
    gboolean no_out = GetStdHandle(STD_OUTPUT_HANDLE) == NULL;
    gboolean no_err = GetStdHandle(STD_ERROR_HANDLE) == NULL;
    gboolean no_in = GetStdHandle(STD_INPUT_HANDLE) == NULL;
    if (!(no_out || no_err || no_in)) return;
    if (!AttachConsole(ATTACH_PARENT_PROCESS)) return;
    if (no_out) freopen("CONOUT$", "w", stdout);
    if (no_err) freopen("CONOUT$", "w", stderr);
    if (no_in) freopen("CONIN$", "r", stdin);
}
#endif

}

int cli_optimize_run(const CliOptimizeRequest *req, const char *password, FILE *out, FILE *err) {
    const char *input = req->input;
    const OptimizeOptions *o = &req->options;

    if (!g_file_test(input, G_FILE_TEST_IS_REGULAR)) {
        fprintf(err, _("montecristo: cannot open \"%s\": no such file"), input);
        fputc('\n', err);
        return CLI_OPTIMIZE_EXIT_OPEN;
    }
    if (req->output && !req->dry_run) {
        if (same_file(input, req->output)) {
            fprintf(err, "%s\n", _("montecristo: --output is the file being optimized: use --replace to replace it"));
            return CLI_OPTIMIZE_EXIT_USAGE;
        }
        if (g_file_test(req->output, G_FILE_TEST_EXISTS) && !req->force) {
            fprintf(err, _("montecristo: \"%s\" already exists: add --force to overwrite it"), req->output);
            fputc('\n', err);
            return CLI_OPTIMIZE_EXIT_USAGE;
        }
    }

    fz_context *ctx = fz_new_context(NULL, NULL, FZ_STORE_DEFAULT);
    if (!ctx) {
        fprintf(err, "%s\n", _("montecristo: out of memory"));
        return CLI_OPTIMIZE_EXIT_FAILED;
    }

    fz_set_warning_callback(ctx, quiet_mupdf, NULL);
    fz_set_error_callback(ctx, quiet_mupdf, NULL);
    int rc = CLI_OPTIMIZE_EXIT_OK;
    fz_document *doc = NULL;
    pdf_document *pdoc = NULL;
    char *tmp = NULL;
    fz_var(doc);
    fz_var(pdoc);
    fz_var(rc);
    fz_var(tmp);

    fz_try(ctx) {
        fz_register_document_handlers(ctx);
        doc = fz_open_document(ctx, input);
    }
    fz_catch(ctx) {
        fprintf(err, _("montecristo: cannot open \"%s\": %s"), input, fz_caught_message(ctx));
        fputc('\n', err);
        fz_ignore_error(ctx);
        fz_drop_context(ctx);
        return CLI_OPTIMIZE_EXIT_OPEN;
    }
    pdoc = pdf_document_from_fz_document(ctx, doc);
    if (!pdoc) {
        fprintf(err, _("montecristo: \"%s\" is not a PDF: only PDF files can be optimized"), input);
        fputc('\n', err);
        fz_drop_document(ctx, doc);
        fz_drop_context(ctx);
        return CLI_OPTIMIZE_EXIT_OPEN;
    }

    if (fz_needs_password(ctx, doc)) {
        const char *msg = NULL;
        if (!password) msg = _("montecristo: \"%s\" is protected by a password: give it with --password-stdin");
        else if (!fz_authenticate_password(ctx, doc, password)) msg = _("montecristo: wrong password for \"%s\"");
        if (msg) {
            fprintf(err, msg, input);
            fputc('\n', err);
            fz_drop_document(ctx, doc);
            fz_drop_context(ctx);
            return CLI_OPTIMIZE_EXIT_PASSWORD;
        }
    }

    char *sig_text = sig_rewrite_warning_text(sig_count_signed_fields(ctx, pdoc));
    if (sig_text && !req->dry_run && !req->allow_break_signatures) {
        fprintf(err, "montecristo: %s\n%s\n", sig_text, _("Add --allow-break-signatures to optimize it anyway."));
        g_free(sig_text);
        fz_drop_document(ctx, doc);
        fz_drop_context(ctx);
        return CLI_OPTIMIZE_EXIT_SIGNED;
    }

    if (req->dry_run) {
        if (!req->quiet) {
            char *desc = cli_optimize_describe(o);
            fprintf(out, "%s\n%s", _("Settings:"), desc);
            g_free(desc);
            if (o->rasterize) {
                int pages = 0;
                double area = pages_area(ctx, doc, &pages);
                double lo = 0, hi = 0;
                double est = optimize_raster_estimate_bytes(area, pages, o->raster_preset, &lo, &hi);
                char *e = g_format_size((guint64)est), *l = g_format_size((guint64)lo), *h = g_format_size((guint64)hi);
                fprintf(out, _("Estimated size: about %s (between %s and %s, depending on what the pages contain)."), e, l, h);
                fputc('\n', out);
                g_free(e);
                g_free(l);
                g_free(h);
            }
            if (sig_text) fprintf(out, "%s\n", sig_text);
            fprintf(out, "%s\n", _("Nothing was written (--dry-run)."));
        }
        g_free(sig_text);
        fz_drop_document(ctx, doc);
        fz_drop_context(ctx);
        return CLI_OPTIMIZE_EXIT_OK;
    }
    if (sig_text) fprintf(err, "montecristo: %s\n", sig_text);
    g_free(sig_text);

    gint64 before = file_size_or_zero(input);
    fz_var(before);
    gint64 after = 0;
    gboolean kept_original = FALSE;
    OptimizeSave save = { pdoc, o, {} };
    fz_var(after);
    fz_var(kept_original);
    fz_try(ctx) {
        if (req->output) {
            worker_write_replacing(ctx, req->output, write_optimized, &save);
            after = file_size_or_zero(req->output);
        } else {

            tmp = worker_temp_path_for(input);
            worker_write_or_unlink(ctx, tmp, write_optimized, &save);
            after = file_size_or_zero(tmp);
            fz_drop_document(ctx, doc);
            doc = NULL;
            pdoc = NULL;
            if (optimize_should_replace(o, before, after)) {
                worker_copy_file_mode(input, tmp);
                char *real = worker_real_path(input);
                int failed = g_rename(tmp, real);
                int e = errno;
                g_free(real);
                if (failed != 0) {
                    g_unlink(tmp);
                    fz_throw(ctx, FZ_ERROR_SYSTEM, "cannot replace %s: %s", input, g_strerror(e));
                }
            } else {
                g_unlink(tmp);
                kept_original = TRUE;
            }
        }
    }
    fz_catch(ctx) {
        fprintf(err, _("montecristo: unable to optimize the document: %s"), fz_caught_message(ctx));
        fputc('\n', err);
        fz_ignore_error(ctx);
        rc = CLI_OPTIMIZE_EXIT_FAILED;
    }
    g_free(tmp);
    if (doc) fz_drop_document(ctx, doc);
    fz_drop_context(ctx);
    if (rc != CLI_OPTIMIZE_EXIT_OK || req->quiet) return rc;

    if (kept_original) {
        fprintf(out, "%s\n", _("The optimized copy was not smaller, so the original file was kept unchanged."));
        return rc;
    }
    print_sizes(out, before, after);
    if (req->output) {
        fprintf(out, _("Saved as %s."), req->output);
        fputc('\n', out);
    }
    print_notes(out, &save.notes);
    return rc;
}

int cli_optimize_main(int argc, char **argv) {
#ifdef _WIN32
    attach_parent_console();
#endif
    CliOptimizeRequest req;
    GError *error = NULL;
    if (!cli_optimize_parse(argc, argv, &req, &error)) {
        fprintf(stderr, "montecristo: %s\n%s\n", error->message, _("Try \"montecristo --optimize --help\"."));
        g_error_free(error);
        cli_optimize_request_clear(&req);
        return CLI_OPTIMIZE_EXIT_USAGE;
    }
    if (req.help) {
        char *help = cli_optimize_help_text();
        fputs(help, stdout);
        g_free(help);
        cli_optimize_request_clear(&req);
        return CLI_OPTIMIZE_EXIT_OK;
    }
    char *password = NULL;
    if (req.password_stdin) {
        password = read_password_stdin();
        if (!password) {
            fprintf(stderr, "%s\n", _("montecristo: --password-stdin: no password on standard input"));
            cli_optimize_request_clear(&req);
            return CLI_OPTIMIZE_EXIT_PASSWORD;
        }
    }
    int rc = cli_optimize_run(&req, password, stdout, stderr);
    wipe_free(password);
    cli_optimize_request_clear(&req);
    return rc;
}

#endif
