#ifndef PDFVIEWER_APP_PERSISTENCE_H
#define PDFVIEWER_APP_PERSISTENCE_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

struct App;

char *app_config_dir(void);

char *app_trusted_roots_dir(void);

#ifdef __cplusplus
}
#endif

#endif
