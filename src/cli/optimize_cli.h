#ifndef PDFVIEWER_OPTIMIZE_CLI_H
#define PDFVIEWER_OPTIMIZE_CLI_H

#include <stdio.h>

#include "../core/cli_optimize_args.h"

int cli_optimize_main(int argc, char **argv);

int cli_optimize_run(const CliOptimizeRequest *req, const char *password, FILE *out, FILE *err);

#endif
