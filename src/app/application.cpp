#include "application.h"

#include <glib.h>
#include <glib/gi18n.h>
#include <stdio.h>

#include "../core/build_variant.h"
#include "../core/cli_options.h"
#include "../core/version.h"

#ifdef PDFVIEWER_WITH_CLI_OPTIONS

static gint on_handle_local_options(GApplication *gapp, GVariantDict *options, gpointer user_data) {
    (void)gapp; (void)user_data;
    if (g_variant_dict_contains(options, "version")) {
        printf("montecristo %s\n", app_get_build_string());
        return 0;
    }
    CliOptions parsed;
    cli_options_init(&parsed);
    GError *err = NULL;
    if (!cli_options_from_dict(options, &parsed, &err)) {
        fprintf(stderr, "montecristo: %s\n", err ? err->message : "invalid option");
        g_clear_error(&err);
        return 1;
    }
    cli_options_clear(&parsed);
    return -1;
}
#endif

int pdfviewer_run(int argc, char **argv, struct App *app,
                 pdfviewer_activate_cb activate_cb,
                 pdfviewer_open_cb open_cb,
                 pdfviewer_command_line_cb command_line_cb,
                 pdfviewer_shutdown_cb shutdown_cb,
                 gboolean new_instance) {

#ifdef PDFVIEWER_WITH_CLI_OPTIONS
    GApplicationFlags flags = (GApplicationFlags)(G_APPLICATION_HANDLES_OPEN | G_APPLICATION_HANDLES_COMMAND_LINE);
#else

    (void)command_line_cb;
    GApplicationFlags flags = G_APPLICATION_HANDLES_OPEN;
#endif
    if (new_instance) flags = (GApplicationFlags)(flags | G_APPLICATION_NON_UNIQUE);

    GtkApplication *gtk_app = gtk_application_new(PDFVIEWER_APP_ID, flags);
    if (!gtk_app) {
        return 1;
    }

    if (activate_cb) {
        g_signal_connect(gtk_app, "activate", G_CALLBACK(activate_cb), app);
    }
    if (open_cb) {
        g_signal_connect(gtk_app, "open", G_CALLBACK(open_cb), app);
    }
    if (shutdown_cb) {
        g_signal_connect(gtk_app, "shutdown", G_CALLBACK(shutdown_cb), app);
    }
#ifdef PDFVIEWER_WITH_CLI_OPTIONS
    if (command_line_cb) {
        g_signal_connect(gtk_app, "command-line", G_CALLBACK(command_line_cb), app);
    }
    g_signal_connect(gtk_app, "handle-local-options", G_CALLBACK(on_handle_local_options), NULL);
#endif

#ifdef PDFVIEWER_WITH_CLI_OPTIONS
    static const GOptionEntry cli_option_entries[] = {
        { "version", 'v', 0, G_OPTION_ARG_NONE, NULL,
          N_("Print the version and exit"), NULL },
        { "new-instance", 'n', 0, G_OPTION_ARG_NONE, NULL,
          N_("Open a separate window instead of using the running one"), NULL },
        { "page", 'p', 0, G_OPTION_ARG_STRING, NULL,
          N_("Go to page N (1 is the first); only for the first file"), "N" },
        { "goto-dest", 0, 0, G_OPTION_ARG_STRING, NULL,
          N_("Go to a destination given as a URI fragment, with or without the leading # (e.g. nameddest=Chapter2 or page=12); only for the first file"), "FRAGMENT" },
        { "zoom", 'z', 0, G_OPTION_ARG_STRING, NULL,
          N_("Zoom: a percentage (150 or 150%), actual, fit-width or fit-page"), "VALUE" },
        { "layout", 0, 0, G_OPTION_ARG_STRING, NULL,
          N_("Page layout: continuous (scrolling) or paged (one row at a time)"), "MODE" },
        { "columns", 0, 0, G_OPTION_ARG_STRING, NULL,
          N_("Pages side by side: 1 or 2 (dual)"), "1|2" },
        { "rotate", 'r', 0, G_OPTION_ARG_STRING, NULL,
          N_("Rotate the view clockwise by 0, 90, 180 or 270 degrees"), "DEGREES" },
        { "search", 's', 0, G_OPTION_ARG_STRING, NULL,
          N_("Open the search bar and search for TEXT, jumping to the first result"), "TEXT" },
        { "search-case", 0, 0, G_OPTION_ARG_NONE, NULL,
          N_("With --search: match upper and lower case"), NULL },
        { "search-word", 0, 0, G_OPTION_ARG_NONE, NULL,
          N_("With --search: whole words only"), NULL },
        { "search-regex", 0, 0, G_OPTION_ARG_NONE, NULL,
          N_("With --search: TEXT is a regular expression"), NULL },
        { "toc", 0, 0, G_OPTION_ARG_NONE, NULL,
          N_("Open the table of contents panel"), NULL },
        { "undercover", 0, 0, G_OPTION_ARG_NONE, NULL,
          N_("Open the documents covered (Undercover mode)"), NULL },
        { "fullscreen", 'f', 0, G_OPTION_ARG_NONE, NULL,
          N_("Show the window fullscreen"), NULL },

        { "optimize", 0, 0, G_OPTION_ARG_NONE, NULL,
          N_("Optimize a PDF without opening a window; options in montecristo --optimize --help"), NULL },
        { "detached-tab", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_NONE, NULL, NULL, NULL },
        { NULL, 0, 0, G_OPTION_ARG_NONE, NULL, NULL, NULL },
    };
    g_application_add_main_option_entries(G_APPLICATION(gtk_app), cli_option_entries);
    g_application_set_option_context_parameter_string(G_APPLICATION(gtk_app), "[FILE...]");
    g_application_set_option_context_summary(G_APPLICATION(gtk_app),
        _("Zoom, layout, rotation, search, table of contents and undercover apply to every "
          "file on the command line; --page and --goto-dest only to the first. With no file, "
          "they apply to the active document of the running window."));
#else

    static const GOptionEntry cli_option_entries[] = {
        { "new-instance", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_NONE, NULL, NULL, NULL },
        { "detached-tab", 0, G_OPTION_FLAG_HIDDEN, G_OPTION_ARG_NONE, NULL, NULL, NULL },
        { NULL, 0, 0, G_OPTION_ARG_NONE, NULL, NULL, NULL },
    };
    g_application_add_main_option_entries(G_APPLICATION(gtk_app), cli_option_entries);
    g_application_set_option_context_parameter_string(G_APPLICATION(gtk_app), "[FILE...]");
    g_application_set_option_context_summary(G_APPLICATION(gtk_app),
        _("Opens the documents given on the command line. This build has no other "
          "command-line options."));
#endif

    int status = g_application_run(G_APPLICATION(gtk_app), argc, argv);
    g_object_unref(gtk_app);
    return status;
}
