#ifndef CORE_CLI_OPTIONS_H
#define CORE_CLI_OPTIONS_H

#include <glib.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    CLI_ZOOM_NONE = 0,
    CLI_ZOOM_PERCENT,
    CLI_ZOOM_FIT_WIDTH,
    CLI_ZOOM_FIT_PAGE
} CliZoomMode;

typedef struct CliOptions {
    CliZoomMode zoom_mode;
    double zoom_percent;
    int page;
    int rotation;
    int continuous;
    int dual;
    char *search;
    gboolean search_case;
    gboolean search_regex;
    gboolean search_word;
    gboolean toc;
    gboolean undercover;
    gboolean fullscreen;
    char *dest;
} CliOptions;

void cli_options_init(CliOptions *o);
void cli_options_clear(CliOptions *o);
CliOptions *cli_options_dup(const CliOptions *o);
void cli_options_free(CliOptions *o);

gboolean cli_options_has_document_effect(const CliOptions *o);

CliOptions *cli_options_dup_for_followers(const CliOptions *o);

const char *cli_options_rejected_arg(int argc, char **argv);

#ifdef PDFVIEWER_WITH_CLI_OPTIONS

gboolean cli_parse_zoom(const char *s, CliZoomMode *mode, double *percent, GError **err);
gboolean cli_parse_page(const char *s, int *page, GError **err);
gboolean cli_parse_rotation(const char *s, int *quarter_turns, GError **err);
gboolean cli_parse_layout(const char *s, int *continuous, GError **err);
gboolean cli_parse_columns(const char *s, int *dual, GError **err);

#define CLI_ZOOM_MIN_PERCENT 10.0
#define CLI_ZOOM_MAX_PERCENT 6400.0

gboolean cli_options_from_dict(GVariantDict *dict, CliOptions *out, GError **err);

#define CLI_ERROR cli_options_error_quark()
GQuark cli_options_error_quark(void);
#endif

#ifdef __cplusplus
}
#endif

#endif
