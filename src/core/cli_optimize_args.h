#ifndef PDFVIEWER_CLI_OPTIMIZE_ARGS_H
#define PDFVIEWER_CLI_OPTIMIZE_ARGS_H

#include <glib.h>

#include "../model/optimize_options.h"

#ifdef __cplusplus
extern "C" {
#endif

enum {
    CLI_OPTIMIZE_EXIT_OK = 0,
    CLI_OPTIMIZE_EXIT_USAGE = 1,
    CLI_OPTIMIZE_EXIT_OPEN = 3,
    CLI_OPTIMIZE_EXIT_PASSWORD = 4,
    CLI_OPTIMIZE_EXIT_SIGNED = 5,
    CLI_OPTIMIZE_EXIT_FAILED = 6,
};

typedef struct {
    OptimizeOptions options;
    char *input;
    char *output;
    gboolean replace;
    gboolean force;
    gboolean dry_run;
    gboolean quiet;
    gboolean password_stdin;
    gboolean allow_break_signatures;
    gboolean help;
} CliOptimizeRequest;

#define CLI_OPTIMIZE_ERROR (cli_optimize_error_quark())
GQuark cli_optimize_error_quark(void);

gboolean cli_optimize_requested(int argc, char **argv);

gboolean cli_optimize_parse(int argc, char **argv, CliOptimizeRequest *out, GError **error);

void cli_optimize_request_clear(CliOptimizeRequest *req);

char *cli_optimize_help_text(void);

char *cli_optimize_describe(const OptimizeOptions *o);

#ifdef __cplusplus
}
#endif

#endif
