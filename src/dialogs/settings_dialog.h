#ifndef PDFVIEWER_SETTINGS_DIALOG_H
#define PDFVIEWER_SETTINGS_DIALOG_H

#include <gtk/gtk.h>

#include "../app/app_state.h"

#ifdef __cplusplus
extern "C" {
#endif

struct App;

#include <stddef.h>

void settings_set_defaults(struct App *app);

void settings_read_language(char *out, size_t out_size);
void save_settings_to_disk(struct App *app);
void load_settings_from_disk(struct App *app);
void show_settings_dialog(struct App *app);

#ifdef __cplusplus
}
#endif

#endif
