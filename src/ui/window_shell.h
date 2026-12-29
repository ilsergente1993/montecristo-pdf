#ifndef PDFVIEWER_WINDOW_SHELL_H
#define PDFVIEWER_WINDOW_SHELL_H

#include <gtk/gtk.h>

struct App;

void sync_wave_background(App *app);

void wave_background_setting_changed(App *app);

void fullscreen_strip_chrome(App *app);

void overlay_bars_sync(App *app);

class WindowShell {
public:
    explicit WindowShell(App *app);
    ~WindowShell() = default;

    void build(GtkApplication *gtk_app);
    void refresh();

    GtkWidget *widget() const;

private:
    App *app_;
};

#endif
