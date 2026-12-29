#include "i18n.h"

#include <glib/gi18n.h>
#include <locale.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "platform.h"

#define GETTEXT_PACKAGE "pdfviewer"

void i18n_init(const char *lang) {

    if (lang && lang[0] != '\0') {
        platform_setenv("LANGUAGE", lang, 1);
    }

    setlocale(LC_ALL, "");

    char *locale_dir = NULL;
    char *exe_dir = platform_exe_dir();
    if (exe_dir) {
        char *candidate = g_build_filename(exe_dir, "locale", NULL);
        if (g_file_test(candidate, G_FILE_TEST_IS_DIR)) locale_dir = candidate;
        else g_free(candidate);
        free(exe_dir);
    }

#ifdef PDFVIEWER_BUILD_LOCALE_DIR

    if (!locale_dir) locale_dir = g_strdup(PDFVIEWER_BUILD_LOCALE_DIR);
#endif

    if (locale_dir) {
#ifdef G_OS_WIN32

        char *native = g_win32_locale_filename_from_utf8(locale_dir);
        bindtextdomain(GETTEXT_PACKAGE, native ? native : locale_dir);
        g_free(native);
#else
        bindtextdomain(GETTEXT_PACKAGE, locale_dir);
#endif
        g_free(locale_dir);
    }
    bind_textdomain_codeset(GETTEXT_PACKAGE, "UTF-8");
    textdomain(GETTEXT_PACKAGE);
}
