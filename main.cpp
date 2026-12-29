#include <gtk/gtk.h>
#include <stdio.h>
#include <cstdlib>
#include <cstring>
#ifndef _WIN32
#include <signal.h>
#endif
#include <type_traits>
#include <openssl/crypto.h>
#include "src/core/app_log.h"
#include "src/core/platform.h"
#include "src/core/constants.h"
#include "src/core/job.h"
#include "src/app/application.h"
#include "src/app/app_persistence.h"
#include "src/app/app_state.h"
#ifdef PDFVIEWER_WITH_SESSION
#include "src/app/doc_state.h"
#endif
#include "src/app/document_open.h"
#include "src/app/cli_apply.h"
#include "src/core/cli_options.h"
#ifdef PDFVIEWER_WITH_CLI_OPTIONS
#include "src/cli/optimize_cli.h"
#endif
#include "src/core/tab_full.h"
#include "src/dialogs/settings_dialog.h"
#include "src/view/canvas_background.h"
#include "src/ui/window_shell.h"
#include "src/ui/win32_integration.h"
#include "src/worker/pdfengine_worker.h"
#include "src/worker/render_abort.h"
#ifdef PDFVIEWER_WITH_3D
#include "src/app/license_3d.h"
#endif
#include "src/core/build_variant.h"
#include "src/core/version.h"
#include "src/core/security.h"
#include "src/core/i18n.h"

#ifndef PDFVIEWER_APP_VERSION
#define PDFVIEWER_APP_VERSION "0.0.0"
#endif

extern "C" {
const char *app_get_build_string(void) {
    static char buf[48];

    snprintf(buf, sizeof(buf), "v%s %s", PDFVIEWER_APP_VERSION, PDFVIEWER_VARIANT_NAME);
    return buf;
}

const char *app_get_features_string(void) {

    return "montecristo-build:" PDFVIEWER_APP_VERSION ":" PDFVIEWER_VARIANT_NAME ":"
#ifdef PDFVIEWER_WITH_3D
        "3d,"
#endif
#ifdef PDFVIEWER_WITH_FORMS
        "forms,"
#endif
#ifdef PDFVIEWER_WITH_JS
        "js,"
#endif
#ifdef PDFVIEWER_WITH_EXTERNAL_LINKS
        "links,"
#endif
#ifdef PDFVIEWER_WITH_ANNOTATIONS
        "annots,"
#endif
#ifdef PDFVIEWER_WITH_SESSION
        "session,"
#endif
        "end";
}

}

static void on_activate(GtkApplication *gtk_app, gpointer user_data) {
    App *app = (App *)user_data;
    WindowShell shell(app);
    shell.build(gtk_app);

    if (app->window) {
        gtk_window_present(GTK_WINDOW(app->window));
        win32_bring_to_front(GTK_WINDOW(app->window));
    }
}

static void on_open_files(GApplication *gtk_app, GFile **files, int n_files,
                           const char *hint, gpointer user_data) {
    (void)hint;
    App *app = (App *)user_data;
    WindowShell shell(app);
    shell.build(GTK_APPLICATION(gtk_app));
    app_open_gfiles_batch(app, files, n_files);

    if (app->window) {
        gtk_window_present(GTK_WINDOW(app->window));
        win32_bring_to_front(GTK_WINDOW(app->window));
    }
}

#ifdef PDFVIEWER_WITH_CLI_OPTIONS

static int on_command_line(GApplication *gtk_app, GApplicationCommandLine *cl, gpointer user_data) {
    App *app = (App *)user_data;

    CliOptions opts;
    cli_options_init(&opts);
    GError *err = NULL;

    if (!cli_options_from_dict(g_application_command_line_get_options_dict(cl), &opts, &err)) {
        g_application_command_line_printerr(cl, "montecristo: %s\n", err ? err->message : "invalid option");
        g_clear_error(&err);
        return 1;
    }

    int argc = 0;
    char **args = g_application_command_line_get_arguments(cl, &argc);
    GPtrArray *paths = g_ptr_array_new_with_free_func(g_free);
    for (int i = 1; i < argc; i++) {
        GFile *f = g_application_command_line_create_file_for_arg(cl, args[i]);
        char *p = f ? g_file_get_path(f) : NULL;
        if (p) g_ptr_array_add(paths, p);
        else LOG_UI("cli: argument not a local file, skipped: %s", args[i]);
        if (f) g_object_unref(f);
    }
    g_strfreev(args);

    if (paths->len == 0) {

        g_application_activate(gtk_app);
    } else {
        WindowShell shell(app);
        shell.build(GTK_APPLICATION(gtk_app));
        app_open_files_cli(app, (const char *const *)paths->pdata, (int)paths->len, &opts);
        if (app->window) {
            gtk_window_present(GTK_WINDOW(app->window));
            win32_bring_to_front(GTK_WINDOW(app->window));
        }
    }
    cli_apply_to_window(app, &opts, paths->len > 0);

    g_ptr_array_free(paths, TRUE);
    cli_options_clear(&opts);
    return 0;
}
#endif

static_assert(std::is_trivially_copyable<App>::value && std::is_standard_layout<App>::value,
              "App must stay clearable with memset: no non-trivial C++ members");

App::App() {
    memset(this, 0, sizeof(*this));
    deferred_open_lead_doc = -1;
    loading_doc_id = -1;
    open_batch_doc_ids = g_array_new(FALSE, FALSE, sizeof(int));

    settings_set_defaults(this);
    load_settings_from_disk(this);
    g_strlcpy(running_language, language, sizeof(running_language));
    tabs = g_ptr_array_new();

    source_windows = g_ptr_array_new();
    toc_count_labels = g_ptr_array_new();
#ifdef PDFVIEWER_WITH_SESSION

    if (remember_documents) doc_state_load();
#endif
    jobs = g_async_queue_new();
    worker = pdfengine_worker_start(jobs);
#ifdef PDFVIEWER_WITH_3D

    license_3d_init(this);
    init_u3d_helper_path();
    g_u3d_jobs = g_async_queue_new();
    u3d_worker = g_thread_new("u3d-worker", u3d_worker_main, g_u3d_jobs);
#endif
}

void App::shutdown() {
    LOG_UI("shutdown: requested");

    ui_torn_down = TRUE;
    Job *quit = g_new0(Job, 1);
    quit->type = JOB_QUIT;
    pushJob(quit);
    worker_render_quit();
    g_thread_join(worker);

#ifdef PDFVIEWER_WITH_3D
    U3DJob *u3d_quit = g_new0(U3DJob, 1);
    u3d_quit->quit = TRUE;
    g_async_queue_push(g_u3d_jobs, u3d_quit);
    g_thread_join(u3d_worker);
#endif

#ifdef PDFVIEWER_WITH_SESSION

    doc_state_store_all(this);
#endif
    for (guint i = 0; i < tabs->len; i++) delete (Tab *)g_ptr_array_index(tabs, i);
    g_ptr_array_free(tabs, TRUE);

    g_ptr_array_free(source_windows, TRUE);
    g_async_queue_unref(jobs);
    if (open_batch_doc_ids) g_array_free(open_batch_doc_ids, TRUE);
    app_open_deferred_free(this);
    if (wave_image_bytes) g_bytes_unref(wave_image_bytes);
    canvas_bg_free(this);
    g_free(canvas_bg_image);
    LOG_UI("shutdown: complete");
}

static void on_shutdown(GApplication *gtk_app, gpointer user_data) {
    (void)gtk_app;
    ((App *)user_data)->shutdown();
}

int main(int argc, char **argv) {

    char language[8];
    settings_read_language(language, sizeof(language));
    i18n_init(language);
    security_init_anti_debug();

    OPENSSL_init_crypto(OPENSSL_INIT_NO_ATEXIT, NULL);
#ifndef _WIN32

    signal(SIGPIPE, SIG_IGN);
#endif
#ifdef _WIN32

    g_setenv("GTK_IM_MODULE", "simple", FALSE);
    win32_integration_early_init();
    char *exe_dir = platform_exe_dir();
    if (exe_dir) {
        platform_setenv("G_SPAWN_WIN32_HELPER_DIR", exe_dir, 0);
        free(exe_dir);
    }
#endif

    gboolean new_instance = FALSE;
    gboolean detached_tab = FALSE;
#ifdef _WIN32

    char **win_argv = g_win32_get_command_line();
    argc = (int)g_strv_length(win_argv);
    argv = win_argv;
#endif

#ifndef PDFVIEWER_WITH_CLI_OPTIONS

    if (const char *bad = cli_options_rejected_arg(argc, argv)) {
        fprintf(stderr, "montecristo: option \"%s\" is not available in this build "
                        "(variant: %s): it only opens the files given on the command line\n",
                bad, PDFVIEWER_VARIANT_NAME);
#ifdef _WIN32
        g_strfreev(win_argv);
#endif
        return 2;
    }
#endif
#ifdef PDFVIEWER_WITH_CLI_OPTIONS

    if (cli_optimize_requested(argc, argv)) {
        int rc = cli_optimize_main(argc, argv);
#ifdef _WIN32
        g_strfreev(win_argv);
#endif
        return rc;
    }
#endif

    app_log_init();
    LOG_UI("=== Montecristo %s starting (pid=%d) ===",
           app_get_build_string(), (int)platform_get_pid());
    for (int i = 1; i < argc; i++) {
        if (g_strcmp0(argv[i], "--new-instance") == 0
#ifdef PDFVIEWER_WITH_CLI_OPTIONS
            || g_strcmp0(argv[i], "-n") == 0
#endif
            ) new_instance = TRUE;
        else if (g_strcmp0(argv[i], "--detached-tab") == 0) detached_tab = TRUE;
    }

    App app;

    app.close_when_empty = detached_tab;
    int status = pdfviewer_run(argc, argv, &app,
                               on_activate, on_open_files,
#ifdef PDFVIEWER_WITH_CLI_OPTIONS
                               on_command_line,
#else
                               NULL,
#endif
                               on_shutdown,
                               new_instance);
#ifdef _WIN32
    g_strfreev(win_argv);
#endif

    LOG_UI("process exiting with status=%d", status);

    if (app.restart_paths) {
        char *exe_path = platform_exe_path();
        if (exe_path) {
            GPtrArray *args = g_ptr_array_new();
            g_ptr_array_add(args, exe_path);
            for (int i = 0; app.restart_paths[i]; i++) g_ptr_array_add(args, app.restart_paths[i]);
            g_ptr_array_add(args, NULL);
            GError *error = NULL;

            if (!g_spawn_async(NULL, (char **)args->pdata, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, &error)) {
                LOG_UI("restart: spawn failed: %s", error->message);
                g_error_free(error);
            }
            g_ptr_array_free(args, TRUE);
            free(exe_path);
        }
        g_strfreev(app.restart_paths);
    }

    return status;
}
