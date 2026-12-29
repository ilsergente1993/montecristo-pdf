#ifndef PDFVIEWER_APP_STATE_H
#define PDFVIEWER_APP_STATE_H

#include <gtk/gtk.h>
#include <glib.h>
#include <cairo.h>

#include "../core/types.h"

typedef struct AnnotBar AnnotBar;
typedef struct ProtectBar ProtectBar;
#include "../core/job.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Tab;

#ifdef __cplusplus
}
#endif

typedef struct App App;

enum { THEME_MODE_SYSTEM = 0, THEME_MODE_LIGHT = 1, THEME_MODE_DARK = 2 };
enum { OPEN_ZOOM_FIT_WIDTH = 0, OPEN_ZOOM_FIT_PAGE = 1, OPEN_ZOOM_ACTUAL = 2 };

enum { CANVAS_BG_THEME = 0, CANVAS_BG_COLOR = 1, CANVAS_BG_IMAGE = 2 };
enum { CANVAS_BG_FIT_FILL = 0, CANVAS_BG_FIT_TILE = 1, CANVAS_BG_FIT_CENTER = 2 };

typedef struct OverlaySlide {
    double p, from, to;
    gint64 start_us;
} OverlaySlide;

typedef struct App {

    App();
    void shutdown();

    void pushJob(Job *job);
    void pushJobUrgent(Job *job);

    void dropSupersededRender(int doc_id, int page_no, guint generation);

    GArray *cancelStaleRenderJobs(int doc_id, int keep_lo, int keep_hi);
    void showError(const char *msg);
    void hideError();

    void syncSaveButton(gboolean dirty);
    void armSaveFeedback(int doc_id);
    void saveFinished(int doc_id, gboolean ok);
    Tab *activeTab();
    Tab *tabByDocId(int doc_id);

    Tab *findTabForPath(const char *path);
    int tabIndex(Tab *tab);

    GtkWidget *window;
    GtkWidget *header;
    GtkWidget *notebook;
    GtkWidget *tab_bar;
    GtkWidget *new_tab_button;
    double tab_drop_arrow_x;
    GtkWidget *tab_drop_arrow;

    GtkWidget *save_button;

    gboolean save_feedback_armed;
    int save_feedback_doc_id;

    gboolean move_after_save_pending;
    int move_after_save_doc_id;

    gboolean print_after_save_pending;
    int print_after_save_doc_id;
    guint save_feedback_source;
    guint render_watchdog_id;
    GtkWidget *page_entry;
    GtkWidget *page_total_label;
    GtkWidget *zoom_label;

    GtkWidget *nav_prev_btn;
    GtkWidget *nav_next_btn;
    GtkWidget *zoom_out_btn;
    GtkWidget *zoom_in_btn;
    GtkWidget *fit_width_btn;
    GtkWidget *fit_page_btn;
    GtkWidget *toolbar_box;

    GtkWidget *status_bar;
    GtkWidget *root_box;

    GtkWidget *content_overlay;
    GtkWidget *top_bars_box;
    guint status_bar_hide_source;
    int fs_bottom_inset;

    OverlaySlide top_slide, bottom_slide;
    guint slide_tick_id;

    GtkWidget *loading_label;

    GtkWidget *repair_label;

    gboolean sel_progress_on;
    int loading_doc_id;
    int open_batch_total;
    int open_batch_completed;
    GArray *open_batch_doc_ids;

    GPtrArray *deferred_open_paths;

    GPtrArray *deferred_open_opts;
    int deferred_open_lead_doc;
    guint deferred_open_idle;
    guint deferred_open_timer;

    gboolean open_keep_current;

    GtkWidget *wave_label;
    guint wave_timer_id;
    double wave_phase;

    int wave_anim_index;

    gboolean mountain_animated;
    GtkWidget *wave_gallery_box;
    GBytes *wave_image_bytes;
    const guint8 *wave_image_pixels;
    int wave_image_w, wave_image_h;
    gboolean wave_image_load_attempted;
    GdkRGBA sel_color;
    double sel_corner_radius;

    int page_gap_h;
    int page_gap_v;

    int theme_mode;

    int canvas_bg_mode;
    GdkRGBA canvas_bg_color;
    char *canvas_bg_image;
    int canvas_bg_fit;
    gboolean canvas_bg_parallax;

    cairo_surface_t *canvas_bg_surface;
    char *canvas_bg_surface_path;

    guint canvas_bg_generation;

    char language[8];

    char running_language[8];

    char **restart_paths;

    int open_zoom_mode;
    gboolean open_continuous;

    gboolean remember_documents;
    gboolean protected_mode_default;

    gboolean undercover_default;

    gboolean js_forms_enabled;

    gboolean verify_signatures_on_open;
#ifdef PDFVIEWER_WITH_NETWORK

    gboolean sig_online_enabled;
    gboolean sig_online_auto;

    gboolean update_check_enabled;
    gboolean update_available;
    gboolean update_badge_dismissed;
    GtkWidget *update_badge;
    GtkWidget *update_item;
#endif
#ifdef PDFVIEWER_WITH_3D

    int modules_3d_license_version;
    char *modules_3d_license_accepted_at;
#endif

    gboolean link_allow_internal;
    gboolean link_allow_remote_goto;
    gboolean link_allow_launch;
    gboolean link_allow_system_handler;
    gboolean link_allow_new_window;
    gboolean link_allow_uri;
    gboolean link_confirm_always;

    gboolean close_when_empty;

    gboolean close_confirmed;

    gboolean safe_rewrite_on_save_failure;

    gboolean low_memory_mode;

    GtkWidget *error_banner;
    GtkWidget *error_label;
    GtkWidget *search_bar;
    GtkWidget *search_toggle_btn;
    GtkWidget *search_entry;
    GtkWidget *search_case_btn;
    GtkWidget *search_regex_btn;
    GtkWidget *search_word_btn;
    GtkWidget *search_accents_btn;
    GtkWidget *search_notes_btn;
    GtkWidget *search_forms_btn;
    GtkWidget *search_label;
    gboolean syncing_tabs;
    gboolean syncing_search_ui;

    GtkWidget *continuous_check;
    GtkWidget *dual_check;

    GtkWidget *close_tab_item;
    GtkWidget *close_all_tabs_item;
    GtkWidget *print_item;
    GtkWidget *move_to_window_item;
    GtkWidget *open_folder_item;
    GtkWidget *save_as_item;
    GtkWidget *optimize_item;

    GtkWidget *open_source_item;
    GtkWidget *rotate_left_item;
    GtkWidget *rotate_right_item;
    GtkWidget *doc_properties_item;

    AnnotBar *annot_bar_ctrl;
    GtkWidget *annot_toggle_btn;
    GtkWidget *annot_bar;

    gboolean ui_torn_down;

    ProtectBar *protect_bar_ctrl;
    GtkWidget *protect_toggle_btn;
    GtkWidget *protect_bar;

    struct OrganizeBar *organize_bar_ctrl;
    GtkWidget *organize_toggle_btn;
    GtkWidget *organize_bar;

    GtkWidget *toc_panel;
    GtkWidget *toc_toggle_btn;
    GtkWidget *toc_content_box;
    GtkWidget *toc_empty_label;
    GPtrArray *toc_count_labels;

    GThread *worker;
    GAsyncQueue *jobs;
    GThread *u3d_worker;

    GPtrArray *tabs;
    int next_doc_id;
    int viewport_width_hint;

    GPtrArray *source_windows;

    gboolean print_wait_ready;
    char *print_wait_error;
    unsigned char *print_wait_pixels;
    int print_wait_width, print_wait_height, print_wait_stride;

    AnnotCopyItem *clipboard_items;
    int clipboard_n;
} App;

#endif
