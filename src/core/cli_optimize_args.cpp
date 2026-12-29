#ifdef PDFVIEWER_WITH_CLI_OPTIONS
#include "cli_optimize_args.h"

#include <glib/gi18n.h>
#include <stddef.h>
#include <string.h>

GQuark cli_optimize_error_quark(void) {
    return g_quark_from_static_string("montecristo-cli-optimize-error");
}

namespace {

struct Flag {
    const char *name;
    size_t offset;
    const char *section;
    const char *help;
};

#define F(field) offsetof(OptimizeOptions, field)

const Flag k_flags[] = {
    { "remove-unused", F(remove_unused), "Cleanup and compression (on by default)", "remove unused and duplicate objects" },
    { "compress-streams", F(compress_streams), NULL, "compress streams" },
    { "object-streams", F(object_streams), NULL, "pack small objects into object streams" },
    { "clean-content", F(clean_content), NULL, "rewrite page contents in a clean form" },
    { "images", F(images), "Images", "downsample and recompress images, lossy (--images=high|medium|low)" },
    { "convert-images", F(reencode_images), NULL, "convert JBIG2 and JPEG 2000 images to a simpler format (larger file)" },
    { "subset-fonts", F(subset_fonts), "Fonts (on by default)", "keep only the characters used in embedded fonts" },
    { "drop-info", F(drop_info), "Remove from the document", "document properties (title, author, programs, dates)" },
    { "drop-metadata", F(drop_metadata), NULL, "XMP metadata (loses PDF/A conformance)" },
    { "drop-image-metadata", F(drop_image_metadata), NULL, "image metadata (EXIF, XMP)" },
    { "drop-comment-authors", F(drop_comment_authors), NULL, "authors and dates of comments" },
    { "drop-private-data", F(drop_private_data), NULL, "private program data and metadata of single objects" },
    { "drop-thumbnails", F(drop_thumbnails), NULL, "page thumbnails" },
    { "drop-structure", F(drop_structure), NULL, "tag structure (accessibility)" },
    { "drop-attachments", F(drop_attachments), "Remove attachments and active content", "document attachment list" },
    { "drop-attachment-annots", F(drop_attachment_annots), NULL, "attachments placed on pages" },
    { "drop-associated-files", F(drop_associated_files), NULL, "files associated with pages and objects" },
    { "drop-javascript", F(drop_javascript), NULL, "JavaScript, including form calculations" },
    { "drop-xfa", F(drop_xfa), NULL, "XFA data, even if the form becomes empty" },
    { "drop-uri-actions", F(drop_uri_actions), NULL, "links to web and email addresses" },
    { "drop-launch-actions", F(drop_launch_actions), NULL, "actions opening programs and files" },
    { "drop-submit-actions", F(drop_submit_actions), NULL, "actions sending and importing form data" },
    { "drop-remote-gotos", F(drop_remote_gotos), NULL, "links to other documents" },
    { "drop-embedded-gotos", F(drop_embedded_gotos), NULL, "links to attached documents" },
    { "drop-multimedia", F(drop_multimedia), NULL, "multimedia and RichMedia content" },
    { "rasterize", F(rasterize), "Convert pages to images", "each page becomes one image (--rasterize=high|medium|low); text, links and fields are lost" },
};

struct Group {
    const char *name;
    const char *help;
    size_t offsets[12];
    int n;
};

const Group k_groups[] = {
    { "drop-all-attachments", "the three attachment items",
      { F(drop_attachments), F(drop_attachment_annots), F(drop_associated_files) }, 3 },
    { "drop-scripts", "JavaScript and XFA",
      { F(drop_javascript), F(drop_xfa) }, 2 },
    { "drop-all-links", "the five kinds of link actions",
      { F(drop_uri_actions), F(drop_launch_actions), F(drop_submit_actions), F(drop_remote_gotos),
        F(drop_embedded_gotos) }, 5 },
    { "drop-active-content", "the whole section: attachments, scripts, links and multimedia",
      { F(drop_attachments), F(drop_attachment_annots), F(drop_associated_files), F(drop_javascript),
        F(drop_xfa), F(drop_uri_actions), F(drop_launch_actions), F(drop_submit_actions),
        F(drop_remote_gotos), F(drop_embedded_gotos), F(drop_multimedia) }, 11 },
};

#undef F

const char *const k_presets[OPTIMIZE_PRESET_N] = { "secure", "anonymize", "reduce", "lock" };
const char *const k_presets_help[OPTIMIZE_PRESET_N] = {
    "all attachments and active content, and the JBIG2/JPEG 2000 conversion",
    "properties, metadata, comment authors, thumbnails and attached files",
    "cleanup, reduced fonts, medium quality images, no thumbnails or private data",
    "pages become images, without scripts or attached files",
};

const char *const k_qualities[OPTIMIZE_IMAGES_N] = { "high", "medium", "low" };

int *field(OptimizeOptions *o, size_t offset) {
    return (int *)((char *)o + offset);
}

int find_quality(const char *v) {
    for (int i = 0; i < OPTIMIZE_IMAGES_N; i++)
        if (g_ascii_strcasecmp(v, k_qualities[i]) == 0) return i;
    return -1;
}

int find_preset(const char *v) {
    for (int i = 0; i < OPTIMIZE_PRESET_N; i++)
        if (g_ascii_strcasecmp(v, k_presets[i]) == 0) return i;
    return -1;
}

const Flag *find_flag(const char *name) {
    for (const Flag &f : k_flags)
        if (strcmp(f.name, name) == 0) return &f;
    return NULL;
}

const Group *find_group(const char *name) {
    for (const Group &g : k_groups)
        if (strcmp(g.name, name) == 0) return &g;
    return NULL;
}

const char *take_value(const char *inline_value, int argc, char **argv, int *i, const char *arg,
                       GError **error) {
    if (inline_value) return inline_value;
    if (*i + 1 < argc) return argv[++*i];
    g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("option %s needs a value"), arg);
    return NULL;
}

gboolean set_quality(const char *value, const char *arg, int *out, GError **error) {
    int q = find_quality(value);
    if (q < 0) {
        g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("invalid value \"%s\" for %s: use high, medium or low"),
                    value, arg);
        return FALSE;
    }
    *out = q;
    return TRUE;
}

}

gboolean cli_optimize_requested(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        if (!argv[i]) continue;
        if (strcmp(argv[i], "--") == 0) break;
        if (strcmp(argv[i], "--optimize") == 0) return TRUE;
    }
    return FALSE;
}

void cli_optimize_request_clear(CliOptimizeRequest *req) {
    if (!req) return;
    g_free(req->input);
    g_free(req->output);
    memset(req, 0, sizeof *req);
}

gboolean cli_optimize_parse(int argc, char **argv, CliOptimizeRequest *out, GError **error) {
    memset(out, 0, sizeof *out);
    out->options = optimize_options_default();

    OptimizeOptions on, off;
    memset(&on, 0, sizeof on);
    memset(&off, 0, sizeof off);
    gboolean presets[OPTIMIZE_PRESET_N] = { FALSE };
    int image_quality = -1, raster_quality = -1;
    gboolean only_args = FALSE, optimize_seen = FALSE;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];
        if (!arg) continue;
        if (only_args || arg[0] != '-' || strcmp(arg, "-") == 0) {
            if (out->input) {
                g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("only one file can be optimized at a time (\"%s\", \"%s\")"),
                            out->input, arg);
                return FALSE;
            }
            out->input = g_strdup(arg);
            continue;
        }
        if (strcmp(arg, "--") == 0) { only_args = TRUE; continue; }
        if (strcmp(arg, "-h") == 0) { out->help = TRUE; return TRUE; }
        if (strcmp(arg, "-q") == 0) { out->quiet = TRUE; continue; }
        if (strcmp(arg, "-o") == 0) {
            const char *v = take_value(NULL, argc, argv, &i, arg, error);
            if (!v) return FALSE;
            g_free(out->output);
            out->output = g_strdup(v);
            continue;
        }
        if (arg[1] != '-') {
            g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("unknown option %s"), arg);
            return FALSE;
        }

        const char *eq = strchr(arg, '=');
        char *name = eq ? g_strndup(arg + 2, (gsize)(eq - arg - 2)) : g_strdup(arg + 2);
        const char *value = eq ? eq + 1 : NULL;
        gboolean ok = TRUE, known = TRUE;
        const gboolean negated = g_str_has_prefix(name, "no-");
        const char *base = negated ? name + 3 : name;
        const Flag *flag = find_flag(base);
        const Group *group = flag ? NULL : find_group(base);

        const gboolean takes_value = !negated && flag
            && (flag->offset == offsetof(OptimizeOptions, images) || flag->offset == offsetof(OptimizeOptions, rasterize));

        if (strcmp(name, "help") == 0) {
            out->help = TRUE;
            g_free(name);
            return TRUE;
        } else if (strcmp(name, "optimize") == 0 && !value) {
            optimize_seen = TRUE;
        } else if (strcmp(name, "output") == 0) {
            const char *v = take_value(value, argc, argv, &i, arg, error);
            if (v) { g_free(out->output); out->output = g_strdup(v); }
            else ok = FALSE;
        } else if (strcmp(name, "preset") == 0) {
            const char *v = take_value(value, argc, argv, &i, arg, error);
            if (!v) ok = FALSE;

            char **parts = v ? g_strsplit(v, ",", -1) : NULL;
            for (int k = 0; ok && parts && parts[k]; k++) {
                int p = find_preset(g_strstrip(parts[k]));
                if (p < 0) {
                    g_set_error(error, CLI_OPTIMIZE_ERROR, 0,
                                _("invalid value \"%s\" for --preset: use secure, anonymize, reduce or lock"), parts[k]);
                    ok = FALSE;
                } else {
                    presets[p] = TRUE;
                }
            }
            g_strfreev(parts);
        } else if (!value && strcmp(name, "replace") == 0) {
            out->replace = TRUE;
        } else if (!value && strcmp(name, "force") == 0) {
            out->force = TRUE;
        } else if (!value && strcmp(name, "dry-run") == 0) {
            out->dry_run = TRUE;
        } else if (!value && strcmp(name, "quiet") == 0) {
            out->quiet = TRUE;
        } else if (!value && strcmp(name, "password-stdin") == 0) {
            out->password_stdin = TRUE;
        } else if (!value && strcmp(name, "allow-break-signatures") == 0) {
            out->allow_break_signatures = TRUE;
        } else if (flag && (takes_value || !value)) {
            if (negated) {
                *field(&off, flag->offset) = 1;
            } else {
                *field(&on, flag->offset) = 1;
                if (value) {
                    int *q = flag->offset == offsetof(OptimizeOptions, images) ? &image_quality : &raster_quality;
                    ok = set_quality(value, arg, q, error);
                }
            }
        } else if (group && !value) {
            for (int k = 0; k < group->n; k++) *field(negated ? &off : &on, group->offsets[k]) = 1;
        } else {
            known = FALSE;
        }
        if (!known) {
            if ((flag || group) && value)
                g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("option --%s takes no value"), name);
            else
                g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("unknown option %s"), arg);
            ok = FALSE;
        }
        g_free(name);
        if (!ok) return FALSE;
    }

    if (!optimize_seen) {
        g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("missing --optimize"));
        return FALSE;
    }
    if (!out->input) {
        g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("no PDF file given"));
        return FALSE;
    }
    if (!out->dry_run && !out->output == !out->replace) {
        g_set_error(error, CLI_OPTIMIZE_ERROR, 0,
                    out->replace ? _("use either --output or --replace, not both")
                                 : _("say where to write: --output=FILE for a copy, or --replace for the original"));
        return FALSE;
    }
    if (out->dry_run && out->output && out->replace) {
        g_set_error(error, CLI_OPTIMIZE_ERROR, 0, _("use either --output or --replace, not both"));
        return FALSE;
    }

    OptimizeOptions *o = &out->options;
    for (int p = 0; p < OPTIMIZE_PRESET_N; p++)
        if (presets[p]) optimize_options_add_preset(o, p);
    int *v = (int *)o;
    const int *von = (const int *)&on, *voff = (const int *)&off;

    for (size_t k = 0; k < sizeof *o / sizeof(int); k++) {
        if (von[k]) v[k] = 1;
        if (voff[k]) v[k] = 0;
    }
    if (image_quality >= 0) o->image_preset = image_quality;
    if (raster_quality >= 0) o->raster_preset = raster_quality;
    return TRUE;
}

char *cli_optimize_describe(const OptimizeOptions *o) {
    GString *s = g_string_new(NULL);
    OptimizeOptions copy = *o;
    for (const Flag &f : k_flags) {
        if (!*field(&copy, f.offset)) continue;
        g_string_append_printf(s, "  --%s", f.name);
        if (f.offset == offsetof(OptimizeOptions, images) && o->image_preset >= 0 && o->image_preset < OPTIMIZE_IMAGES_N)
            g_string_append_printf(s, "=%s", k_qualities[o->image_preset]);
        if (f.offset == offsetof(OptimizeOptions, rasterize) && o->raster_preset >= 0 && o->raster_preset < OPTIMIZE_IMAGES_N)
            g_string_append_printf(s, "=%s", k_qualities[o->raster_preset]);
        g_string_append_printf(s, "  (%s)\n", f.help);
    }
    if (s->len == 0) g_string_append(s, "  (nothing)\n");
    return g_string_free(s, FALSE);
}

char *cli_optimize_help_text(void) {
    GString *s = g_string_new(NULL);
    g_string_append(s,
        "Usage:\n"
        "  montecristo --optimize FILE.pdf --output=COPY.pdf [OPTION...]\n"
        "  montecristo --optimize FILE.pdf --replace [OPTION...]\n"
        "\n"
        "Optimizes a PDF without opening a window, with the same settings as\n"
        "File > Optimize PDF. Without other options it does what the window does\n"
        "with its starting settings: lossless cleanup and reduced fonts.\n"
        "Every item has an --ITEM form that turns it on and a --no-ITEM form that\n"
        "turns it off; --no-ITEM always wins.\n"
        "\n"
        "Destination:\n"
        "  -o, --output=FILE         write an optimized copy\n"
        "  --replace                 replace the original (only if smaller, unless\n"
        "                            something is removed or pages become images)\n"
        "  --force                   overwrite an existing --output file\n"
        "\n"
        "Shortcuts (--preset=NAME, repeatable or comma separated):\n");
    for (int p = 0; p < OPTIMIZE_PRESET_N; p++)
        g_string_append_printf(s, "  %-24s  %s\n", k_presets[p], k_presets_help[p]);
    for (const Flag &f : k_flags) {
        if (f.section) g_string_append_printf(s, "\n%s:\n", f.section);
        g_string_append_printf(s, "  --%-23s %s\n", f.name, f.help);
    }
    g_string_append(s, "\nGroups (as the group boxes of the window):\n");
    for (const Group &g : k_groups) g_string_append_printf(s, "  --%-23s %s\n", g.name, g.help);
    g_string_append(s,
        "\n"
        "Other options:\n"
        "  --dry-run                 print the resulting settings, write nothing\n"
        "  --password-stdin          read the password of an encrypted PDF from\n"
        "                            standard input (never from the command line)\n"
        "  --allow-break-signatures  go on with a signed PDF (signatures become invalid)\n"
        "  -q, --quiet               no summary on standard output\n"
        "  -h, --help                this text\n"
        "\n"
        "Exit status: 0 done (also when the original is kept), 1 wrong arguments,\n"
        "3 file not readable or not a PDF, 4 password needed or wrong, 5 signed PDF\n"
        "without --allow-break-signatures, 6 optimization or writing failed.\n");
    return g_string_free(s, FALSE);
}

#endif
