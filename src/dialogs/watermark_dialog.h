#ifndef PDFVIEWER_WATERMARK_DIALOG_H
#define PDFVIEWER_WATERMARK_DIALOG_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

struct App;
struct Tab;

void show_watermark_dialog(struct App *app, struct Tab *tab);

#ifdef __cplusplus
}
#endif

#endif
