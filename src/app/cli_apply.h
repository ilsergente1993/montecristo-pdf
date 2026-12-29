#ifndef PDFVIEWER_CLI_APPLY_H
#define PDFVIEWER_CLI_APPLY_H

#include "../core/cli_options.h"

struct App;
struct Tab;

void cli_apply_to_tab(struct App *app, struct Tab *tab, const CliOptions *opts);

void cli_apply_pending(struct App *app, struct Tab *tab);

void cli_apply_to_window(struct App *app, const CliOptions *opts, gboolean had_files);

#endif
