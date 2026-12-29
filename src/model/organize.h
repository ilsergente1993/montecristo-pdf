#ifndef PDFVIEWER_ORGANIZE_H
#define PDFVIEWER_ORGANIZE_H

#include <gtk/gtk.h>

#include "../core/types.h"
#include "page_plan.h"
#include "page_select.h"

struct OrganizeState {
    PagePlan plan;
    PageSelection sel;
    int sel_cap;

    PagePlan seen;
    gboolean seen_valid;

    int op_only;
    GPtrArray *undo;
    GPtrArray *redo;
    int thumb_px;
    gboolean sig_warned;
    struct OrganizeView *view;
};

OrganizeState *organize_state_ensure(Tab *tab);
void organize_state_free(OrganizeState *st);

gboolean organize_has_changes(Tab *tab);

void organize_push_undo(Tab *tab);
gboolean organize_undo(Tab *tab);
gboolean organize_redo(Tab *tab);

void organize_state_reset(Tab *tab);

gboolean organize_sel_reserve(OrganizeState *st, int n);

void organize_changed(Tab *tab);

gboolean organize_can_undo(Tab *tab);
gboolean organize_can_redo(Tab *tab);

void organize_op_rotate(Tab *tab, int quarters);
void organize_op_duplicate(Tab *tab);

void organize_op_reverse(Tab *tab);
void organize_op_crop(Tab *tab);
void organize_op_delete(Tab *tab);
void organize_op_merge(Tab *tab, gboolean at_end);

void organize_op_merge_file(Tab *tab, const char *path, int gap);

void organize_op_insert_blank(Tab *tab, int gap);
void organize_op_export_pdf(Tab *tab);
void organize_op_export_images(Tab *tab);
void organize_op_copy(Tab *tab);
void organize_op_paste(Tab *tab, int gap);

gboolean organize_clipboard_has_pages(void);

int organize_target_count(Tab *tab);

void organize_show_context_menu(Tab *tab, int index, double x, double y);

void organize_ops_clipboard_ready(App *app, int doc_id, int pages, const char *error);

gboolean organize_ops_path_is_open_source(const char *path);

void organize_ops_tab_closed(App *app);
void organize_ops_source_opened(App *app, int doc_id, int pages, gboolean needs_password,
                                gboolean password_wrong, const char *error);
void organize_ops_export_done(App *app, int tab_doc_id, int written, const char *error);

void organize_ops_pages_saved(App *app, Tab *tab);

void organize_view_refresh(Tab *tab);

void organize_view_animate(Tab *tab, const PagePlan *old, const int *old_to_new, const int *new_to_old);

void organize_view_anim_stop(Tab *tab);

void organize_view_sync_chrome(App *app);

void organize_view_enter(Tab *tab);
void organize_view_leave(Tab *tab);

gboolean organize_view_active(Tab *tab);

void organize_view_free(OrganizeState *st);

struct Result;
void organize_view_deliver_thumb(Tab *tab, struct Result *r);

void organize_view_forget_doc(Tab *tab, int doc_id);

typedef enum {
    ORGANIZE_ZOOM_IN,
    ORGANIZE_ZOOM_OUT,
    ORGANIZE_ZOOM_FIT_WIDTH,
    ORGANIZE_ZOOM_FIT_PAGE,
} OrganizeZoom;
gboolean organize_view_zoom(Tab *tab, OrganizeZoom how);

gboolean organize_view_step(Tab *tab, int dir);

gboolean organize_view_goto(Tab *tab, int index);

void organize_view_reveal(Tab *tab, int index);

gboolean organize_view_update_status(App *app, Tab *tab);

gboolean organize_view_handle_key(Tab *tab, guint keyval, GdkModifierType state);

void organize_view_select_all(Tab *tab);
void organize_view_select_none(Tab *tab);

void organize_view_select_parity(Tab *tab, gboolean odd);

int organize_view_insert_gap(Tab *tab);

GtkWidget *organize_view_canvas(Tab *tab);
GtkWidget *organize_view_scrolled(Tab *tab);
int organize_view_index_at(Tab *tab, double x, double y);
int organize_view_check_at(Tab *tab, double x, double y);
int organize_view_gap_at(Tab *tab, double x, double y);

void organize_view_set_drop_gap(Tab *tab, int gap);

cairo_surface_t *organize_view_thumb_surface(Tab *tab, int index);

void organize_dnd_attach(Tab *tab, GtkWidget *area);

void organize_bar_refresh(App *app);

#endif
