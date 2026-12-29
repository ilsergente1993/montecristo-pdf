#include "win32_integration.h"

#ifdef G_OS_WIN32

#include <windows.h>
#include <dwmapi.h>
#include <shobjidl.h>
#include <wchar.h>

#include <gdk/win32/gdkwin32.h>

#include "theme.h"
#include "../app/app_persistence.h"
#include "../core/build_variant.h"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#define DWMWA_USE_IMMERSIVE_DARK_MODE_PRE_20H1 19

static HWND window_hwnd(GtkWindow *window) {
    if (!gtk_widget_get_realized(GTK_WIDGET(window))) return NULL;
    GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
    if (!surface || !GDK_IS_WIN32_SURFACE(surface)) return NULL;
    return (HWND)gdk_win32_surface_get_handle(surface);
}

static gboolean g_dark = FALSE;
static gboolean g_theme_refresh_queued = FALSE;

static int g_scheme_override = 0;

static gboolean read_system_dark(void) {
    DWORD light = 1;
    DWORD size = sizeof(light);
    LSTATUS rc = RegGetValueW(HKEY_CURRENT_USER,
                              L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                              L"AppsUseLightTheme", RRF_RT_REG_DWORD, NULL, &light, &size);
    return rc == ERROR_SUCCESS && light == 0;
}

static void apply_titlebar_theme(GtkWindow *window, gboolean repaint) {
    HWND hwnd = window_hwnd(window);
    if (!hwnd) return;
    BOOL dark = g_dark;
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark))))
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE_PRE_20H1, &dark, sizeof(dark));

    if (repaint) RedrawWindow(hwnd, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
}

static void apply_gtk_theme(void) {
    g_object_set(gtk_settings_get_default(), "gtk-interface-color-scheme",
                 g_dark ? GTK_INTERFACE_COLOR_SCHEME_DARK : GTK_INTERFACE_COLOR_SCHEME_LIGHT,
                 NULL);
}

static gboolean wanted_dark(void) {
    if (g_scheme_override == 1) return FALSE;
    if (g_scheme_override == 2) return TRUE;
    return read_system_dark();
}

static void set_dark(gboolean dark) {
    if (dark == g_dark) return;
    g_dark = dark;
    apply_gtk_theme();
    GListModel *toplevels = gtk_window_get_toplevels();
    for (guint i = 0; i < g_list_model_get_n_items(toplevels); i++) {
        GtkWindow *w = GTK_WINDOW(g_list_model_get_item(toplevels, i));
        apply_titlebar_theme(w, TRUE);
        g_object_unref(w);
    }
}

static gboolean refresh_theme_idle(gpointer) {
    g_theme_refresh_queued = FALSE;
    set_dark(wanted_dark());
    return G_SOURCE_REMOVE;
}

static void on_toplevel_realize(GtkWidget *widget, gpointer) {
    apply_titlebar_theme(GTK_WINDOW(widget), FALSE);
}

static void on_toplevels_changed(GListModel *model, guint position, guint removed, guint added, gpointer) {
    (void)removed;
    for (guint i = position; i < position + added; i++) {
        GObject *w = G_OBJECT(g_list_model_get_item(model, i));
        if (!g_object_get_data(w, "pdfviewer-win32-hooked")) {
            g_object_set_data(w, "pdfviewer-win32-hooked", GINT_TO_POINTER(1));
            g_signal_connect_after(w, "realize", G_CALLBACK(on_toplevel_realize), NULL);
            apply_titlebar_theme(GTK_WINDOW(w), FALSE);
        }
        g_object_unref(w);
    }
}

static struct {
    GtkWindow *window;
    HWND hwnd;
    int x, y;
} g_pending_pos;

static char *window_state_path(void) {
    char *dir = app_config_dir();

    char *path = g_build_filename(dir, "window.ini", NULL);
    g_free(dir);
    return path;
}

static void save_window_state(GtkWindow *window) {
    HWND hwnd = window_hwnd(window);
    if (!hwnd) return;

    WINDOWPLACEMENT wp = {};
    wp.length = sizeof(wp);
    if (!GetWindowPlacement(hwnd, &wp)) return;

    gboolean minimized = IsIconic(hwnd);
    gboolean maximized = minimized ? (wp.flags & WPF_RESTORETOMAXIMIZED) != 0 : IsZoomed(hwnd);
    int x, y;
    if (minimized || maximized) {

        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        HMONITOR mon = MonitorFromRect(&wp.rcNormalPosition, MONITOR_DEFAULTTONEAREST);
        GetMonitorInfoW(mon, &mi);
        x = wp.rcNormalPosition.left + (mi.rcWork.left - mi.rcMonitor.left);
        y = wp.rcNormalPosition.top + (mi.rcWork.top - mi.rcMonitor.top);
    } else {

        RECT r;
        GetWindowRect(hwnd, &r);
        x = r.left;
        y = r.top;
    }

    int w = 0, h = 0;
    gtk_window_get_default_size(window, &w, &h);
    if (w <= 0 || h <= 0) return;

    GKeyFile *kf = g_key_file_new();
    g_key_file_set_integer(kf, "Window", "x", x);
    g_key_file_set_integer(kf, "Window", "y", y);
    g_key_file_set_integer(kf, "Window", "width", w);
    g_key_file_set_integer(kf, "Window", "height", h);
    g_key_file_set_boolean(kf, "Window", "maximized", maximized);
    char *path = window_state_path();
    g_key_file_save_to_file(kf, path, NULL);
    g_free(path);
    g_key_file_free(kf);
}

static gboolean on_main_close_request(GtkWindow *window, gpointer) {
    save_window_state(window);
    return FALSE;
}

static void on_main_realize(GtkWidget *widget, gpointer) {
    if (g_pending_pos.window == GTK_WINDOW(widget))
        g_pending_pos.hwnd = window_hwnd(GTK_WINDOW(widget));
}

static void on_main_map(GtkWidget *widget, gpointer) {
    if (g_pending_pos.window == GTK_WINDOW(widget)) g_pending_pos = {};
}

static gboolean maximize_idle(gpointer data) {
    GtkWindow *window = GTK_WINDOW(data);
    HWND hwnd = gtk_widget_get_mapped(GTK_WIDGET(window)) ? window_hwnd(window) : NULL;
    if (hwnd) ShowWindow(hwnd, SW_MAXIMIZE);
    g_object_unref(window);
    return G_SOURCE_REMOVE;
}

static void on_main_map_maximize(GtkWidget *widget, gpointer) {
    g_signal_handlers_disconnect_by_func(widget, (gpointer)on_main_map_maximize, NULL);
    g_idle_add_full(G_PRIORITY_LOW, maximize_idle, g_object_ref(widget), NULL);
}

static GdkWin32MessageFilterReturn message_filter(GdkWin32Display *display, MSG *msg,
                                                  int *ret_valp, gpointer) {
    (void)display;
    (void)ret_valp;

    if (msg->message == WM_WINDOWPOSCHANGING && IsZoomed(msg->hwnd)) {
        WINDOWPOS *pos = (WINDOWPOS *)msg->lParam;
        const UINT gdk_resize = SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE;
        if ((pos->flags & (gdk_resize | SWP_NOSIZE | SWP_FRAMECHANGED)) == gdk_resize) pos->flags |= SWP_NOSIZE;
    }
    switch (msg->message) {
    case WM_SETTINGCHANGE:

        if (msg->lParam && wcscmp((const wchar_t *)msg->lParam, L"ImmersiveColorSet") == 0 &&
            !g_theme_refresh_queued) {
            g_theme_refresh_queued = TRUE;
            g_idle_add(refresh_theme_idle, NULL);
        }
        break;
    case WM_WINDOWPOSCHANGING:
        if (g_pending_pos.hwnd && msg->hwnd == g_pending_pos.hwnd && !IsWindowVisible(msg->hwnd)) {
            WINDOWPOS *pos = (WINDOWPOS *)msg->lParam;
            if (!(pos->flags & SWP_NOMOVE)) {
                pos->x = g_pending_pos.x;
                pos->y = g_pending_pos.y;
            }
        }
        break;
    }
    return GDK_WIN32_MESSAGE_FILTER_CONTINUE;
}

void win32_integration_early_init(void) {

    if (ui_use_native_titlebar()) g_setenv("GTK_CSD", "0", TRUE);

    {
        wchar_t *app_id_w = (wchar_t *)g_utf8_to_utf16(PDFVIEWER_APP_ID, -1, NULL, NULL, NULL);
        if (app_id_w) {
            SetCurrentProcessExplicitAppUserModelID(app_id_w);
            g_free(app_id_w);
        }
    }

    AllowSetForegroundWindow(ASFW_ANY);
}

void win32_bring_to_front(GtkWindow *window) {
    if (!window) return;
    GdkSurface *surface = gtk_native_get_surface(GTK_NATIVE(window));
    if (!surface || !GDK_IS_WIN32_SURFACE(surface)) return;
    HWND hwnd = (HWND)gdk_win32_surface_get_handle(surface);
    if (!hwnd) return;
    if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
}

void win32_integration_init(GdkDisplay *display) {
    static gboolean done = FALSE;
    if (done || !GDK_IS_WIN32_DISPLAY(display)) return;
    done = TRUE;

    g_dark = wanted_dark();
    apply_gtk_theme();

    GListModel *toplevels = gtk_window_get_toplevels();
    g_signal_connect(toplevels, "items-changed", G_CALLBACK(on_toplevels_changed), NULL);
    on_toplevels_changed(toplevels, 0, 0, g_list_model_get_n_items(toplevels), NULL);

    gdk_win32_display_add_filter(GDK_WIN32_DISPLAY(display), message_filter, NULL);
}

void win32_integration_set_color_scheme(int mode) {
    g_scheme_override = mode;
    if (gtk_settings_get_default()) set_dark(wanted_dark());
}

void win32_window_state_attach(GtkWindow *window) {
    g_signal_connect(window, "close-request", G_CALLBACK(on_main_close_request), NULL);

    char *path = window_state_path();
    GKeyFile *kf = g_key_file_new();
    gboolean ok = g_key_file_load_from_file(kf, path, G_KEY_FILE_NONE, NULL);
    g_free(path);
    if (!ok) {
        g_key_file_free(kf);
        return;
    }
    GError *err = NULL;
    int x = g_key_file_get_integer(kf, "Window", "x", &err);
    int y = err ? 0 : g_key_file_get_integer(kf, "Window", "y", &err);
    int w = err ? 0 : g_key_file_get_integer(kf, "Window", "width", &err);
    int h = err ? 0 : g_key_file_get_integer(kf, "Window", "height", &err);
    gboolean maximized = err ? FALSE : g_key_file_get_boolean(kf, "Window", "maximized", NULL);
    g_key_file_free(kf);
    if (err) {
        g_error_free(err);
        return;
    }

    POINT title = {x + 60, y + 15};
    HMONITOR mon = MonitorFromPoint(title, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {};
    mi.cbSize = sizeof(mi);
    if (w > 0 && h > 0 && mon && GetMonitorInfoW(mon, &mi)) {
        HDC screen = GetDC(NULL);
        int dpi = screen ? GetDeviceCaps(screen, LOGPIXELSX) : USER_DEFAULT_SCREEN_DPI;
        if (screen) ReleaseDC(NULL, screen);
        int scale = dpi / USER_DEFAULT_SCREEN_DPI > 1 ? dpi / USER_DEFAULT_SCREEN_DPI : 1;
        RECT frame = {0, 0, 0, 0};
        AdjustWindowRectEx(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0);
        int frame_w = frame.right - frame.left, frame_h = frame.bottom - frame.top;
        const RECT &work = mi.rcWork;
        int max_w = (work.right - work.left - frame_w) / scale;
        int max_h = (work.bottom - work.top - frame_h) / scale;
        if (w > max_w) w = max_w;
        if (h > max_h) h = max_h;

        int outer_w = w * scale + frame_w, outer_h = h * scale + frame_h;
        if (x + outer_w > work.right) x = work.right - outer_w;
        if (y + outer_h > work.bottom) y = work.bottom - outer_h;
        if (x < work.left) x = work.left;
        if (y < work.top) y = work.top;
    }

    if (w > 0 && h > 0) gtk_window_set_default_size(window, w, h);
    if (maximized) g_signal_connect_after(window, "map", G_CALLBACK(on_main_map_maximize), NULL);

    title = {x + 60, y + 15};
    if (MonitorFromPoint(title, MONITOR_DEFAULTTONULL)) {
        g_pending_pos.window = window;
        g_pending_pos.x = x;
        g_pending_pos.y = y;
        g_signal_connect_after(window, "realize", G_CALLBACK(on_main_realize), NULL);
        g_signal_connect_after(window, "map", G_CALLBACK(on_main_map), NULL);
    }
}

#else

void win32_integration_early_init(void) {}
void win32_bring_to_front(GtkWindow *window) { (void)window; }
void win32_integration_init(GdkDisplay *display) { (void)display; }
void win32_window_state_attach(GtkWindow *window) { (void)window; }
void win32_integration_set_color_scheme(int mode) { (void)mode; }

#endif
