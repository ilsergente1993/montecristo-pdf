#ifndef PDFVIEWER_UPDATE_CHECK_H
#define PDFVIEWER_UPDATE_CHECK_H

#include <gtk/gtk.h>

struct App;

void update_check_start(App *app);

void update_check_sync_ui(App *app);

enum UpdateCheckResult {
    UPDATE_CHECK_UP_TO_DATE,
    UPDATE_CHECK_NEWER,
    UPDATE_CHECK_FAILED
};

typedef void (*UpdateCheckDone)(UpdateCheckResult result, gpointer user_data);
void update_check_manual(App *app, UpdateCheckDone done, gpointer user_data);

void update_check_open_site(App *app);

#endif
