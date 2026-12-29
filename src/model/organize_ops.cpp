#include "organize.h"

#include <math.h>
#include <string.h>

#include <glib/gi18n.h>

#include "../app/app_state.h"
#include "../app/organize_jobs.h"
#include "../app/tab_lifecycle.h"
#include "../core/app_log.h"
#include "../core/tab_full.h"
#include "../ui/icon_assets.h"
#include "../ui/theme.h"
#include "organize_anim.h"
#include "page_export.h"
#include "tab_annotations.h"

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

#define ORGANIZE_UNDO_MAX 100

static void plan_ptr_free(gpointer p) {
    PagePlan *plan = (PagePlan *)p;
    page_plan_free(plan);
    g_free(plan);
}

static PagePlan *plan_dup(const PagePlan *src) {
    PagePlan *c = g_new0(PagePlan, 1);
    if (!page_plan_copy(c, src)) {
        g_free(c);
        return NULL;
    }
    return c;
}

gboolean organize_sel_reserve(OrganizeState *st, int n) {
    if (!st) return FALSE;
    if (n < 1) n = 1;
    if (n <= st->sel_cap) return TRUE;
    int cap = st->sel_cap > 0 ? st->sel_cap : 16;
    while (cap < n) cap *= 2;
    unsigned char *ns = (unsigned char *)g_try_realloc(st->sel.sel, (size_t)cap);
    if (!ns) return FALSE;
    memset(ns + st->sel_cap, 0, (size_t)(cap - st->sel_cap));
    st->sel.sel = ns;
    st->sel_cap = cap;
    return TRUE;
}

static void sel_clear_to_plan(OrganizeState *st) {
    organize_sel_reserve(st, st->plan.n);
    if (st->sel_cap > 0) memset(st->sel.sel, 0, (size_t)st->sel_cap);
    st->sel.n = st->plan.n;
    st->sel.anchor = -1;
    st->sel.highlight = -1;
    st->seen_valid = page_plan_copy(&st->seen, &st->plan);
}

static gboolean plan_stale(const OrganizeState *st, const Tab *tab) {
    for (int i = 0; i < st->plan.n; i++) {
        const PagePlanEntry *e = &st->plan.e[i];
        if (e->src_doc_id == tab->doc_id && (e->src_page < 0 || e->src_page >= tab->page_count)) return TRUE;
    }
    return FALSE;
}

OrganizeState *organize_state_ensure(Tab *tab) {
    if (!tab) return NULL;
    OrganizeState *st = tab->organize;
    if (!st) {
        st = g_new0(OrganizeState, 1);
        st->undo = g_ptr_array_new_with_free_func(plan_ptr_free);
        st->redo = g_ptr_array_new_with_free_func(plan_ptr_free);
        st->sel.anchor = -1;
        st->sel.highlight = -1;
        st->op_only = -1;
        tab->organize = st;
        page_plan_init_identity(&st->plan, tab->doc_id, tab->page_count);
        sel_clear_to_plan(st);
        LOG_UI("organize: state created, doc=%d pages=%d", tab->doc_id, tab->page_count);
    } else if (plan_stale(st, tab)) {
        LOG_UI("organize: stale plan for doc=%d (pages now %d), back to identity", tab->doc_id, tab->page_count);
        organize_state_reset(tab);
    }
    return st;
}

static void sources_gc(App *app);

void organize_state_reset(Tab *tab) {
    if (!tab) return;
    if (!tab->organize) {
        organize_state_ensure(tab);
        return;
    }
    OrganizeState *st = tab->organize;
    organize_view_anim_stop(tab);
    page_plan_init_identity(&st->plan, tab->doc_id, tab->page_count);
    g_ptr_array_set_size(st->undo, 0);
    g_ptr_array_set_size(st->redo, 0);
    st->sig_warned = FALSE;
    sel_clear_to_plan(st);
    organize_changed(tab);

    sources_gc(tab->app);
}

void organize_state_free(OrganizeState *st) {
    if (!st) return;
    organize_view_free(st);
    page_plan_free(&st->plan);
    page_plan_free(&st->seen);
    g_free(st->sel.sel);
    g_ptr_array_free(st->undo, TRUE);
    g_ptr_array_free(st->redo, TRUE);
    g_free(st);
}

gboolean organize_has_changes(Tab *tab) {
    if (!tab || !tab->organize) return FALSE;
    return !page_plan_is_identity(&tab->organize->plan, tab->doc_id, tab->page_count);
}

gboolean organize_can_undo(Tab *tab) {
    return tab && tab->organize && tab->organize->undo->len > 0;
}

gboolean organize_can_redo(Tab *tab) {
    return tab && tab->organize && tab->organize->redo->len > 0;
}

static gboolean plan_same(const PagePlan *a, const PagePlan *b) {
    return a->n == b->n && (a->n == 0 || memcmp(a->e, b->e, (size_t)a->n * sizeof(PagePlanEntry)) == 0);
}

static void follow_plan_change(Tab *tab, OrganizeState *st) {
    int old_n = st->seen.n, new_n = st->plan.n;
    int *o2n = g_new(int, old_n + 1), *n2o = g_new(int, new_n + 1);
    unsigned char *old_sel = (unsigned char *)g_malloc0((size_t)old_n + 1);
    if (st->sel.sel && old_n > 0) memcpy(old_sel, st->sel.sel, (size_t)MIN(old_n, st->sel_cap));
    org_anim_uid_map(st->seen.e, old_n, st->plan.e, new_n, o2n, n2o);
    if (organize_sel_reserve(st, new_n)) {
        page_select_remap(&st->sel, old_sel, old_n, o2n, new_n);
    } else {
        st->sel.n = MIN(new_n, st->sel_cap);
    }
    organize_view_animate(tab, &st->seen, o2n, n2o);
    g_free(old_sel);
    g_free(o2n);
    g_free(n2o);
}

void organize_changed(Tab *tab) {
    if (!tab || !tab->organize) return;
    OrganizeState *st = tab->organize;
    if (st->seen_valid && !plan_same(&st->seen, &st->plan)) follow_plan_change(tab, st);
    if (!plan_same(&st->seen, &st->plan)) st->seen_valid = page_plan_copy(&st->seen, &st->plan);
    organize_sel_reserve(st, st->plan.n);
    st->sel.n = st->plan.n;
    if (st->sel.anchor >= st->plan.n) st->sel.anchor = -1;
    if (st->sel.highlight >= st->plan.n) st->sel.highlight = st->plan.n - 1;
    update_tab_dirty_marker(tab);
    organize_view_refresh(tab);
    if (tab->app && tab->app->activeTab() == tab) organize_bar_refresh(tab->app);
}

void organize_push_undo(Tab *tab) {
    OrganizeState *st = organize_state_ensure(tab);
    if (!st) return;
    PagePlan *c = plan_dup(&st->plan);
    if (!c) return;
    g_ptr_array_add(st->undo, c);
    if (st->undo->len > ORGANIZE_UNDO_MAX) g_ptr_array_remove_index(st->undo, 0);
    g_ptr_array_set_size(st->redo, 0);

}

static gboolean organize_swap(Tab *tab, GPtrArray *from, GPtrArray *to, [[maybe_unused]] const char *what) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st || from->len == 0) return FALSE;
    PagePlan *cur = plan_dup(&st->plan);
    if (!cur) return FALSE;
    g_ptr_array_add(to, cur);
    PagePlan *prev = (PagePlan *)g_ptr_array_steal_index(from, from->len - 1);
    page_plan_free(&st->plan);
    st->plan = *prev;
    g_free(prev);
    LOG_UI("organize: %s, doc=%d pages=%d", what, tab->doc_id, st->plan.n);
    organize_changed(tab);
    return TRUE;
}

gboolean organize_undo(Tab *tab) {
    if (!tab || !tab->organize) return FALSE;
    return organize_swap(tab, tab->organize->undo, tab->organize->redo, "undo");
}

gboolean organize_redo(Tab *tab) {
    if (!tab || !tab->organize) return FALSE;
    return organize_swap(tab, tab->organize->redo, tab->organize->undo, "redo");
}

static int g_clip_doc = -1;
static int g_clip_pages = 0;
static gboolean g_clip_ready = FALSE;
static int g_clip_from_doc = -1;
static GArray *g_sources = NULL;

struct MergePending {
    int src_id;
    int tab_doc_id;
    int gap;
    char *path;
};
static GSList *g_merges = NULL;

struct ExportPending {
    int tab_doc_id;
    gboolean images;
    char *dest;
};
static GQueue g_exports = G_QUEUE_INIT;

static gboolean plan_uses(const PagePlan *p, int doc) {
    for (int i = 0; i < p->n; i++)
        if (p->e[i].src_doc_id == doc) return TRUE;
    return FALSE;
}

static gboolean source_in_use(App *app, int doc) {
    if (doc == g_clip_doc) return TRUE;
    for (GSList *l = g_merges; l; l = l->next)
        if (((MergePending *)l->data)->src_id == doc) return TRUE;
    for (guint t = 0; app->tabs && t < app->tabs->len; t++) {
        Tab *tab = (Tab *)g_ptr_array_index(app->tabs, t);
        OrganizeState *st = tab ? tab->organize : NULL;
        if (!st) continue;
        if (plan_uses(&st->plan, doc)) return TRUE;
        for (guint k = 0; k < st->undo->len; k++)
            if (plan_uses((PagePlan *)g_ptr_array_index(st->undo, k), doc)) return TRUE;
        for (guint k = 0; k < st->redo->len; k++)
            if (plan_uses((PagePlan *)g_ptr_array_index(st->redo, k), doc)) return TRUE;
    }
    return FALSE;
}

static GHashTable *g_source_paths = NULL;

static void sources_add(int doc, const char *path) {
    if (!g_sources) g_sources = g_array_new(FALSE, FALSE, sizeof(int));
    g_array_append_val(g_sources, doc);
    if (path) {
        if (!g_source_paths) g_source_paths = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, g_free);
        g_hash_table_insert(g_source_paths, GINT_TO_POINTER(doc), g_strdup(path));
    }
}

static void sources_gc(App *app) {
    if (!app || !g_sources) return;
    for (int i = (int)g_sources->len - 1; i >= 0; i--) {
        int doc = g_array_index(g_sources, int, i);
        if (source_in_use(app, doc)) continue;
        organize_jobs_release_source(app, doc);
        g_array_remove_index(g_sources, (guint)i);
        if (g_source_paths) g_hash_table_remove(g_source_paths, GINT_TO_POINTER(doc));
    }
}

gboolean organize_ops_path_is_open_source(const char *path) {
    if (!path || !g_source_paths) return FALSE;
    GFile *f = g_file_new_for_path(path);
    gboolean found = FALSE;
    GHashTableIter it;
    gpointer key, val;
    g_hash_table_iter_init(&it, g_source_paths);
    while (!found && g_hash_table_iter_next(&it, &key, &val)) {
        GFile *s = g_file_new_for_path((const char *)val);
        found = g_file_equal(f, s);
        g_object_unref(s);
    }

    for (GSList *l = g_merges; l && !found; l = l->next) {
        const char *mp = ((MergePending *)l->data)->path;
        if (!mp) continue;
        GFile *s = g_file_new_for_path(mp);
        found = g_file_equal(f, s);
        g_object_unref(s);
    }
    g_object_unref(f);
    return found;
}

static guint g_gc_idle = 0;

static gboolean sources_gc_idle(gpointer data) {
    App *app = (App *)data;
    g_gc_idle = 0;
    if (!app->ui_torn_down) sources_gc(app);
    return G_SOURCE_REMOVE;
}

void organize_ops_tab_closed(App *app) {
    if (!app || app->ui_torn_down || !g_sources || g_sources->len == 0 || g_gc_idle) return;
    g_gc_idle = g_idle_add(sources_gc_idle, app);
}

#define ORGANIZE_NOTICE_SECONDS 5

static gboolean notice_expired(gpointer data) {
    GtkWidget *label = GTK_WIDGET(data);
    g_object_set_data(G_OBJECT(label), "notice-timer", NULL);
    gtk_widget_set_visible(label, FALSE);
    return G_SOURCE_REMOVE;
}

static void organize_notice(Tab *tab, const char *text) {
    LOG_UI("organize: notice \"%s\", doc=%d", text, tab ? tab->doc_id : -1);
    GtkWidget *overlay = (tab && tab->ui.scrolled) ? gtk_widget_get_parent(tab->ui.scrolled) : NULL;
    if (!overlay || !GTK_IS_OVERLAY(overlay)) return;
    GtkWidget *label = GTK_WIDGET(g_object_get_data(G_OBJECT(overlay), "organize-notice"));
    if (!label) {
        label = gtk_label_new("");
        gtk_widget_add_css_class(label, "osd");
        gtk_widget_add_css_class(label, "gl3d-zoom-osd");
        gtk_widget_set_halign(label, GTK_ALIGN_CENTER);
        gtk_widget_set_valign(label, GTK_ALIGN_END);
        gtk_widget_set_margin_bottom(label, 24);
        gtk_widget_set_can_target(label, FALSE);
        gtk_label_set_wrap(GTK_LABEL(label), TRUE);
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay), label);
        g_object_set_data(G_OBJECT(overlay), "organize-notice", label);
    } else {

        gtk_widget_insert_before(label, overlay, NULL);
    }
    gtk_label_set_text(GTK_LABEL(label), text);
    gtk_widget_set_visible(label, TRUE);
    guint old = GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(label), "notice-timer"));
    if (old) g_source_remove(old);

    guint id = g_timeout_add_seconds_full(G_PRIORITY_DEFAULT, ORGANIZE_NOTICE_SECONDS, notice_expired,
                                          g_object_ref(label), g_object_unref);
    g_object_set_data(G_OBJECT(label), "notice-timer", GUINT_TO_POINTER(id));
}

static void warn_signatures(Tab *tab) {
    OrganizeState *st = tab->organize;
    if (!st || st->sig_warned || tab->sigs.count <= 0) return;
    st->sig_warned = TRUE;
    LOG_UI("organize: signed document (%d signatures), warning shown, doc=%d", tab->sigs.count, tab->doc_id);
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("This document is digitally signed"));
    gtk_alert_dialog_set_detail(dialog,
        _("Saving the page changes rewrites the file: the signatures will no longer be valid. "
          "Until you save, you can undo the changes or discard them."));
    gtk_alert_dialog_set_modal(dialog, FALSE);
    gtk_alert_dialog_show(dialog, GTK_WINDOW(tab->app->window));
    g_object_unref(dialog);
}

static void begin_op(Tab *tab) {
    warn_signatures(tab);
    organize_push_undo(tab);
}

struct RevealLater {
    App *app;
    int doc_id;
    int index;
};

static gboolean reveal_idle(gpointer data) {
    RevealLater *r = (RevealLater *)data;
    if (!r->app->ui_torn_down) {
        Tab *tab = r->app->tabByDocId(r->doc_id);
        if (tab) organize_view_reveal(tab, r->index);
    }
    g_free(r);
    return G_SOURCE_REMOVE;
}

static void reveal_later(Tab *tab, int index) {
    RevealLater *r = g_new0(RevealLater, 1);
    r->app = tab->app;
    r->doc_id = tab->doc_id;
    r->index = index;
    g_idle_add_full(G_PRIORITY_LOW, reveal_idle, r, NULL);
}

static int first_flagged(const unsigned char *flags, int n) {
    for (int i = 0; i < n; i++)
        if (flags[i]) return i;
    return -1;
}

static unsigned char *targets_alloc(OrganizeState *st, int extra, int *count) {
    unsigned char *t = (unsigned char *)g_malloc0((size_t)st->plan.n + (size_t)(extra > 0 ? extra : 0) + 1);
    if (st->op_only >= 0 && st->op_only < st->plan.n) {
        t[st->op_only] = 1;
        *count = 1;
    } else {
        *count = page_select_targets(&st->sel, t);
    }
    return t;
}

static int target_count(OrganizeState *st) {
    if (!st) return 0;
    if (st->op_only >= 0 && st->op_only < st->plan.n) return 1;
    return page_select_target_count(&st->sel);
}

int organize_target_count(Tab *tab) {
    return target_count(tab ? tab->organize : NULL);
}

static PagePlanEntry *selected_entries(OrganizeState *st, gboolean all_if_none, int *out_n) {
    int c = 0;
    unsigned char *t = targets_alloc(st, 0, &c);
    gboolean all = c == 0 && all_if_none;
    if (all) c = st->plan.n;
    *out_n = c;
    if (c == 0) {
        g_free(t);
        return NULL;
    }
    PagePlanEntry *e = g_new(PagePlanEntry, c);
    int k = 0;
    for (int i = 0; i < st->plan.n; i++)
        if (all || t[i]) e[k++] = st->plan.e[i];
    g_free(t);
    return e;
}

void organize_op_rotate(Tab *tab, int quarters) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st || quarters == 0) return;
    int c = 0;
    unsigned char *t = targets_alloc(st, 0, &c);
    if (c > 0) {
        LOG_UI("user interaction: organize rotate %+d, %d pages, doc=%d", quarters, c, tab->doc_id);
        begin_op(tab);
        page_plan_rotate(&st->plan, t, quarters);
        organize_changed(tab);
    }
    g_free(t);
}

void organize_op_reverse(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st || st->plan.n < 2) return;
    unsigned char *t = (unsigned char *)g_malloc0((size_t)st->plan.n + 1);
    int ticked = page_select_count(&st->sel);
    if (ticked >= 2) memcpy(t, st->sel.sel, (size_t)st->plan.n);
    else memset(t, 1, (size_t)st->plan.n);
    LOG_UI("user interaction: organize reverse, %d pages, doc=%d", ticked >= 2 ? ticked : st->plan.n, tab->doc_id);
    begin_op(tab);
    page_plan_reverse(&st->plan, t);
    g_free(t);
    organize_changed(tab);
}

void organize_op_duplicate(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    int c = target_count(st);
    if (c == 0) return;
    unsigned char *t = targets_alloc(st, c, &c);
    LOG_UI("user interaction: organize duplicate, %d pages, doc=%d", c, tab->doc_id);
    begin_op(tab);

    int first = -1;
    if (!page_plan_duplicate(&st->plan, t)) {
        LOG_UI("organize: duplicate failed (out of memory), doc=%d", tab->doc_id);
        tab->app->showError(_("Not enough memory to duplicate the pages."));
    } else {
        first = first_flagged(t, st->plan.n);
    }
    g_free(t);
    organize_changed(tab);
    if (first >= 0) reveal_later(tab, first);
}

void organize_op_delete(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    int c = target_count(st);
    if (c == 0) return;
    if (c >= st->plan.n) {

        organize_notice(tab, _("At least one page must remain: deselect a page to keep."));
        return;
    }
    unsigned char *t = targets_alloc(st, 0, &c);
    LOG_UI("user interaction: organize delete, %d of %d pages, doc=%d", c, st->plan.n, tab->doc_id);
    begin_op(tab);
    page_plan_delete(&st->plan, t);
    g_free(t);

    organize_changed(tab);
}

void organize_op_copy(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    int c = 0;
    PagePlanEntry *e = st ? selected_entries(st, FALSE, &c) : NULL;
    if (!e) return;
    App *app = tab->app;
    int id = organize_jobs_copy(app, e, c);
    g_free(e);
    if (id < 0) return;
    LOG_UI("user interaction: organize copy, %d pages -> clipboard doc=%d (previous %d)", c, id, g_clip_doc);

    g_clip_doc = id;
    g_clip_pages = c;
    g_clip_ready = FALSE;
    g_clip_from_doc = tab->doc_id;
    sources_gc(app);
    organize_changed(tab);
}

gboolean organize_clipboard_has_pages(void) {
    return g_clip_doc >= 0 && g_clip_ready && g_clip_pages > 0;
}

static gboolean clipboard_pending(void) {
    return g_clip_doc >= 0 && !g_clip_ready;
}

void organize_op_paste(Tab *tab, int gap) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    if (!organize_clipboard_has_pages()) {
        if (clipboard_pending()) organize_notice(tab, _("The copied pages are not ready yet."));
        return;
    }
    if (gap < 0) gap = 0;
    if (gap > st->plan.n) gap = st->plan.n;
    int c = g_clip_pages;
    PagePlanEntry *e = g_new0(PagePlanEntry, c);
    for (int k = 0; k < c; k++) {
        e[k].src_doc_id = g_clip_doc;
        e[k].src_page = k;
        e[k].rot = 0;
    }
    LOG_UI("user interaction: organize paste %d pages from clipboard doc=%d at gap %d, doc=%d", c, g_clip_doc, gap,
           tab->doc_id);
    begin_op(tab);

    unsigned char *t = (unsigned char *)g_malloc0((size_t)st->plan.n + (size_t)c + 1);
    if (!page_plan_insert(&st->plan, t, gap, e, c)) {
        LOG_UI("organize: paste failed (out of memory), doc=%d", tab->doc_id);
        tab->app->showError(_("Not enough memory to paste the pages."));
    }
    g_free(t);
    g_free(e);
    organize_changed(tab);
    reveal_later(tab, gap);
}

void organize_ops_clipboard_ready(App *app, int doc_id, int pages, const char *error) {
    if (doc_id != g_clip_doc) {

        if (!error) organize_jobs_release_source(app, doc_id);
        return;
    }
    Tab *from = app->tabByDocId(g_clip_from_doc);
    if (error) {
        g_clip_doc = -1;
        g_clip_pages = 0;
        g_clip_ready = FALSE;
        char msg[512];
        snprintf(msg, sizeof(msg), _("Copy failed: %s"), error);
        app->showError(msg);
    } else {
        sources_add(doc_id, NULL);
        g_clip_pages = pages;
        g_clip_ready = TRUE;
        if (from) {
            char msg[128];
            snprintf(msg, sizeof(msg), ngettext("%d page copied", "%d pages copied", pages), pages);
            organize_notice(from, msg);
        }
    }
    Tab *active = app->activeTab();
    if (active && active->organize) organize_changed(active);
}

static MergePending *merge_find(int src_id) {
    for (GSList *l = g_merges; l; l = l->next)
        if (((MergePending *)l->data)->src_id == src_id) return (MergePending *)l->data;
    return NULL;
}

static void merge_drop(MergePending *m) {
    g_merges = g_slist_remove(g_merges, m);
    g_free(m->path);
    g_free(m);
}

static void merge_start(App *app, int tab_doc_id, const char *path, int gap) {
    MergePending *m = g_new0(MergePending, 1);
    m->tab_doc_id = tab_doc_id;
    m->gap = gap;
    m->path = g_strdup(path);
    m->src_id = organize_jobs_open_source(app, path, NULL);
    g_merges = g_slist_append(g_merges, m);
    LOG_UI("organize: merge %s -> source doc=%d at gap %d, doc=%d", path, m->src_id, gap, tab_doc_id);
}

struct MergeRequest {
    App *app;
    int tab_doc_id;
    gboolean at_end;
};

static void on_merge_file_chosen(GObject *source, GAsyncResult *res, gpointer user_data) {
    MergeRequest *req = (MergeRequest *)user_data;
    GError *error = NULL;
    GFile *file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, &error);
    App *app = req->app;
    if (!file) {
        LOG_UI("user interaction: organize merge cancelled (%s)", error ? error->message : "no file");
        g_clear_error(&error);
        delete req;
        return;
    }
    char *path = g_file_get_path(file);
    g_object_unref(file);
    if (!path || !app->tabByDocId(req->tab_doc_id)) {
        g_free(path);
        delete req;
        return;
    }
    LOG_UI("user interaction: organize merge %s %s, doc=%d", req->at_end ? "at end" : "at start", path,
           req->tab_doc_id);
    merge_start(app, req->tab_doc_id, path, req->at_end ? -1 : 0);
    g_free(path);
    delete req;
}

void organize_op_merge_file(Tab *tab, const char *path, int gap) {
    if (!tab || !tab->organize || !path) return;
    LOG_UI("user interaction: organize merge dropped %s at gap %d, doc=%d", path, gap, tab->doc_id);
    merge_start(tab->app, tab->doc_id, path, gap);
}

void organize_op_insert_blank(Tab *tab, int gap) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    if (gap < 0 || gap > st->plan.n) gap = st->plan.n;

    double w = 595.0, h = 842.0;
    int ref = gap > 0 ? gap - 1 : 0;
    if (ref < st->plan.n) {
        const PagePlanEntry *pe = &st->plan.e[ref];
        if (pe->src_doc_id == tab->doc_id && tab->pages && pe->src_page >= 0 && pe->src_page < tab->page_count
            && tab->pages[pe->src_page].w_pt > 0 && tab->pages[pe->src_page].h_pt > 0) {
            w = tab->pages[pe->src_page].w_pt;
            h = tab->pages[pe->src_page].h_pt;
            if (pe->rot & 1) { double t = w; w = h; h = t; }
        }
    }
    LOG_UI("user interaction: organize insert blank page %gx%g at gap %d, doc=%d", w, h, gap, tab->doc_id);
    MergePending *m = g_new0(MergePending, 1);
    m->tab_doc_id = tab->doc_id;
    m->gap = gap;
    m->src_id = organize_jobs_blank_source(tab->app, w, h);
    g_merges = g_slist_append(g_merges, m);
}

void organize_op_merge(Tab *tab, gboolean at_end) {
    if (!tab || !tab->organize) return;
    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, at_end ? _("Add a PDF at the end") : _("Add a PDF at the beginning"));
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, _("PDF documents"));
    gtk_file_filter_add_mime_type(filter, "application/pdf");
    gtk_file_filter_add_suffix(filter, "pdf");
    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filter);
    gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
    gtk_file_dialog_set_default_filter(dialog, filter);
    g_object_unref(filter);
    g_object_unref(filters);
    if (tab->path) {
        GFile *cur = g_file_new_for_path(tab->path);
        GFile *dir = g_file_get_parent(cur);
        if (dir) gtk_file_dialog_set_initial_folder(dialog, dir);
        g_clear_object(&dir);
        g_object_unref(cur);
    }
    MergeRequest *req = new MergeRequest{ tab->app, tab->doc_id, at_end };
    gtk_file_dialog_open(dialog, GTK_WINDOW(tab->app->window), NULL, on_merge_file_chosen, req);
    g_object_unref(dialog);
}

static void on_merge_password(App *app, const char *password, gpointer user_data) {
    MergePending *m = merge_find(GPOINTER_TO_INT(user_data));
    if (!m) return;
    if (!password) {
        LOG_UI("user interaction: organize merge, password prompt cancelled, source doc=%d", m->src_id);
        merge_drop(m);
        return;
    }
    organize_jobs_open_source_as(app, m->src_id, m->path, password);
}

void organize_ops_source_opened(App *app, int doc_id, int pages, gboolean needs_password,
                                gboolean password_wrong, const char *error) {
    MergePending *m = merge_find(doc_id);
    if (!m) {
        if (!error && !needs_password) organize_jobs_release_source(app, doc_id);
        return;
    }
    if (error) {
        char msg[1024];
        if (m->path) {
            char *base = g_path_get_basename(m->path);
            snprintf(msg, sizeof(msg), _("Unable to add \"%s\": %s"), base, error);
            g_free(base);
        } else {
            snprintf(msg, sizeof(msg), "%s", error);
        }
        app->showError(msg);
        merge_drop(m);
        return;
    }
    if (needs_password) {
        prompt_for_password_cb(app, m->path, password_wrong, on_merge_password, GINT_TO_POINTER(doc_id));
        return;
    }
    sources_add(doc_id, m->path);
    Tab *tab = app->tabByDocId(m->tab_doc_id);
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st || !tab->doc_loaded || pages <= 0) {
        LOG_UI("organize: merge source doc=%d arrived but tab doc=%d is gone", doc_id, m->tab_doc_id);
        merge_drop(m);
        sources_gc(app);
        return;
    }
    int gap = (m->gap < 0 || m->gap > st->plan.n) ? st->plan.n : m->gap;
    char *base = m->path ? g_path_get_basename(m->path) : NULL;

    for (GSList *l = g_merges; l; l = l->next) {
        MergePending *o = (MergePending *)l->data;
        if (o != m && o->tab_doc_id == m->tab_doc_id && o->gap >= gap) o->gap += pages;
    }
    merge_drop(m);
    PagePlanEntry *e = g_new0(PagePlanEntry, pages);
    for (int k = 0; k < pages; k++) {
        e[k].src_doc_id = doc_id;
        e[k].src_page = k;
        e[k].rot = 0;
    }
    begin_op(tab);
    unsigned char *t = (unsigned char *)g_malloc0((size_t)st->plan.n + (size_t)pages + 1);
    gboolean ok = page_plan_insert(&st->plan, t, gap, e, pages);
    g_free(t);
    if (!ok) {
        app->showError(_("Not enough memory to add the pages."));
    } else if (base) {
        char msg[512];
        snprintf(msg, sizeof(msg), ngettext("%d page added from %s", "%d pages added from %s", pages), pages, base);
        organize_notice(tab, msg);
    } else {
        organize_notice(tab, _("Blank page added"));
    }
    LOG_UI("organize: merged %d pages from source doc=%d at gap %d, doc=%d", pages, doc_id, gap, tab->doc_id);
    g_free(e);
    g_free(base);
    organize_changed(tab);
    reveal_later(tab, gap);
}

static void export_push(App *app, Tab *tab, gboolean images, const char *dest) {
    (void)app;
    ExportPending *x = g_new0(ExportPending, 1);
    x->tab_doc_id = tab->doc_id;
    x->images = images;
    x->dest = g_strdup(dest);
    g_queue_push_tail(&g_exports, x);
}

void organize_ops_export_done(App *app, int tab_doc_id, int written, const char *error) {
    ExportPending *x = (ExportPending *)g_queue_pop_head(&g_exports);
    if (error) {
        char msg[1024];
        snprintf(msg, sizeof(msg), _("Export failed: %s"), error);
        app->showError(msg);
    } else {
        Tab *tab = app->tabByDocId(tab_doc_id);
        char *base = x ? g_path_get_basename(x->dest) : g_strdup("?");
        char msg[1024];
        if (x && x->images)
            snprintf(msg, sizeof(msg), ngettext("%d image saved in %s", "%d images saved in %s", written), written, base);
        else
            snprintf(msg, sizeof(msg), _("Pages exported to %s"), base);
        g_free(base);
        if (tab) organize_notice(tab, msg);
    }
    if (x) {
        g_free(x->dest);
        g_free(x);
    }
}

struct ExportPdfRequest {
    App *app;
    int tab_doc_id;
    PagePlanEntry *entries;
    int n;
};

static void export_pdf_request_free(ExportPdfRequest *req) {
    g_free(req->entries);
    delete req;
}

static gboolean has_pdf_extension(const char *path) {
    size_t len = strlen(path);
    return len >= 4 && g_ascii_strcasecmp(path + len - 4, ".pdf") == 0;
}

static void on_export_pdf_chosen(GObject *source, GAsyncResult *res, gpointer user_data) {
    ExportPdfRequest *req = (ExportPdfRequest *)user_data;
    GtkFileDialog *dialog = GTK_FILE_DIALOG(source);
    GError *error = NULL;
    GFile *file = gtk_file_dialog_save_finish(dialog, res, &error);
    App *app = req->app;
    Tab *tab = app->tabByDocId(req->tab_doc_id);
    if (!file || !tab) {
        LOG_UI("user interaction: organize export PDF cancelled (%s)", error ? error->message : "no file");
        g_clear_error(&error);
        if (file) g_object_unref(file);
        export_pdf_request_free(req);
        return;
    }
    char *chosen = g_file_get_path(file);
    g_object_unref(file);
    if (!chosen) {
        export_pdf_request_free(req);
        return;
    }

    if (!has_pdf_extension(chosen)) {
        char *with_ext = g_strconcat(chosen, ".pdf", NULL);
        g_free(chosen);
        chosen = with_ext;
        if (g_file_test(chosen, G_FILE_TEST_EXISTS)) {
            GFile *f = g_file_new_for_path(chosen);
            char *name = g_path_get_basename(chosen);
            gtk_file_dialog_set_initial_name(dialog, name);
            g_free(name);
            GFile *parent = g_file_get_parent(f);
            if (parent) gtk_file_dialog_set_initial_folder(dialog, parent);
            g_clear_object(&parent);
            g_object_unref(f);
            g_free(chosen);
            gtk_file_dialog_save(dialog, GTK_WINDOW(app->window), NULL, on_export_pdf_chosen, req);
            return;
        }
    }

    Tab *open_tab = app->findTabForPath(chosen);
    GFile *a = g_file_new_for_path(chosen);
    GFile *b = g_file_new_for_path(tab->path);
    gboolean same = g_file_equal(a, b);
    g_object_unref(a);
    g_object_unref(b);
    if (same || open_tab || organize_ops_path_is_open_source(chosen)) {
        char *msg = g_strdup_printf(_("Export failed: the file is open in %s. Choose another name."), "Montecristo");
        app->showError(msg);
        g_free(msg);
        g_free(chosen);
        export_pdf_request_free(req);
        return;
    }
    LOG_UI("user interaction: organize export %d pages to PDF %s, doc=%d", req->n, chosen, tab->doc_id);
    export_push(app, tab, FALSE, chosen);
    organize_jobs_export_pdf(app, tab->doc_id, req->entries, req->n, chosen);
    g_free(chosen);
    export_pdf_request_free(req);
}

void organize_op_export_pdf(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    int n = 0;
    PagePlanEntry *e = selected_entries(st, TRUE, &n);
    if (!e) return;
    char *base = g_path_get_basename(tab->path ? tab->path : "document.pdf");
    char stem[512];
    page_export_stem(stem, sizeof(stem), base);
    g_free(base);
    char name[600];
    snprintf(name, sizeof(name), _("%s-pages.pdf"), stem);

    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Export pages to PDF"));
    gtk_file_dialog_set_initial_name(dialog, name);
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_set_name(filter, _("PDF documents"));
    gtk_file_filter_add_suffix(filter, "pdf");
    GListStore *filters = g_list_store_new(GTK_TYPE_FILE_FILTER);
    g_list_store_append(filters, filter);
    gtk_file_dialog_set_filters(dialog, G_LIST_MODEL(filters));
    g_object_unref(filter);
    g_object_unref(filters);
    if (tab->path) {
        GFile *cur = g_file_new_for_path(tab->path);
        GFile *dir = g_file_get_parent(cur);
        if (dir) gtk_file_dialog_set_initial_folder(dialog, dir);
        g_clear_object(&dir);
        g_object_unref(cur);
    }
    ExportPdfRequest *req = new ExportPdfRequest{ tab->app, tab->doc_id, e, n };
    gtk_file_dialog_save(dialog, GTK_WINDOW(tab->app->window), NULL, on_export_pdf_chosen, req);
    g_object_unref(dialog);
}

static int g_img_format = PAGE_EXPORT_PNG;
static int g_img_quality = 90;
static int g_img_dpi_choice = 1;
static int g_img_dpi_custom = 200;

static const int IMG_DPI[] = { 72, 150, 300, 600 };
#define IMG_DPI_N (int)(sizeof(IMG_DPI) / sizeof(IMG_DPI[0]))

struct ExportImagesDialog {
    App *app;
    int tab_doc_id;
    PagePlanEntry *entries;
    int n;
    GtkWidget *win;
    GtkWidget *format_dd;
    GtkWidget *quality_row;
    GtkWidget *quality_spin;
    GtkWidget *dpi_dd;
    GtkWidget *dpi_spin;
    char *folder;
    char *prefix;
};

static void export_images_dialog_free(gpointer p) {
    ExportImagesDialog *d = (ExportImagesDialog *)p;
    g_free(d->entries);
    g_free(d->folder);
    g_free(d->prefix);
    delete d;
}

static void on_img_format_changed(GObject *, GParamSpec *, gpointer data) {
    ExportImagesDialog *d = (ExportImagesDialog *)data;
    guint f = gtk_drop_down_get_selected(GTK_DROP_DOWN(d->format_dd));
    gtk_widget_set_visible(d->quality_row, f == PAGE_EXPORT_JPEG);
}

static void on_img_dpi_changed(GObject *, GParamSpec *, gpointer data) {
    ExportImagesDialog *d = (ExportImagesDialog *)data;
    guint i = gtk_drop_down_get_selected(GTK_DROP_DOWN(d->dpi_dd));
    gtk_widget_set_visible(d->dpi_spin, (int)i == IMG_DPI_N);
}

static void export_images_go(ExportImagesDialog *d) {
    int format = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(d->format_dd));
    int quality = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d->quality_spin));
    int dpi_i = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(d->dpi_dd));
    int dpi = dpi_i < IMG_DPI_N ? IMG_DPI[dpi_i] : gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(d->dpi_spin));
    const char *prefix = d->prefix;
    g_img_format = format;
    g_img_quality = quality;
    g_img_dpi_choice = dpi_i;
    if (dpi_i == IMG_DPI_N) g_img_dpi_custom = dpi;
    Tab *tab = d->app->tabByDocId(d->tab_doc_id);
    if (tab) {
        LOG_UI("user interaction: organize export %d pages as .%s, %d dpi, quality %d -> %s/%s, doc=%d", d->n,
               page_export_extension(format), dpi, quality, d->folder, prefix, tab->doc_id);
        export_push(d->app, tab, TRUE, d->folder);
        organize_jobs_export_images(d->app, tab->doc_id, d->entries, d->n, d->folder, prefix, format, quality, dpi);
    }
    gtk_window_destroy(GTK_WINDOW(d->win));
}

static void on_img_overwrite_answered(GObject *source, GAsyncResult *res, gpointer data) {
    GtkWidget *win = GTK_WIDGET(data);
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    ExportImagesDialog *d = (ExportImagesDialog *)g_object_get_data(G_OBJECT(win), "export-images");
    if (d && choice == 1) export_images_go(d);
    g_object_unref(win);
}

static void export_images_check(ExportImagesDialog *d) {
    int format = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(d->format_dd));
    const char *prefix = d->prefix;

    int existing = 0;
    char first[1024] = "";
    for (int i = 0; i < d->n; i++) {
        char name[1024];
        page_export_file_name(name, sizeof(name), prefix, i, d->n, format);
        char *path = g_build_filename(d->folder, name, NULL);
        if (g_file_test(path, G_FILE_TEST_EXISTS)) {
            if (existing++ == 0) snprintf(first, sizeof(first), "%s", name);
        }
        g_free(path);
    }
    if (existing == 0) {
        export_images_go(d);
        return;
    }
    char msg[256];
    snprintf(msg, sizeof(msg), ngettext("%d file already exists in the folder", "%d files already exist in the folder",
                                        existing), existing);
    char detail[1200];
    snprintf(detail, sizeof(detail), _("For example \"%s\". Exporting replaces them."), first);
    GtkAlertDialog *alert = gtk_alert_dialog_new("%s", msg);
    gtk_alert_dialog_set_detail(alert, detail);
    const char *buttons[] = { _("Cancel"), _("Replace"), NULL };
    gtk_alert_dialog_set_buttons(alert, buttons);
    gtk_alert_dialog_set_cancel_button(alert, 0);
    gtk_alert_dialog_set_default_button(alert, 0);
    gtk_alert_dialog_choose(alert, GTK_WINDOW(d->win), NULL, on_img_overwrite_answered, g_object_ref(d->win));
    g_object_unref(alert);
}

static void on_img_save_chosen(GObject *source, GAsyncResult *res, gpointer data) {
    GtkWidget *win = GTK_WIDGET(data);
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(source), res, NULL);
    ExportImagesDialog *d = (ExportImagesDialog *)g_object_get_data(G_OBJECT(win), "export-images");
    char *path = file ? g_file_get_path(file) : NULL;
    if (path && d) {
        g_free(d->folder);
        d->folder = g_path_get_dirname(path);
        char *name = g_path_get_basename(path);
        char *dot = strrchr(name, '.');
        if (dot && dot != name) *dot = '\0';
        size_t len = strlen(name);
        if (len > 4 && name[len - 4] == '-' && g_ascii_isdigit(name[len - 3]) && g_ascii_isdigit(name[len - 2])
            && g_ascii_isdigit(name[len - 1]))
            name[len - 4] = '\0';
        g_free(d->prefix);
        d->prefix = name;
        export_images_check(d);
    }
    g_free(path);
    g_clear_object(&file);
    g_object_unref(win);
}

static void on_img_export_clicked(GtkButton *, gpointer data) {
    ExportImagesDialog *d = (ExportImagesDialog *)data;
    int format = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(d->format_dd));
    GtkFileDialog *dialog = gtk_file_dialog_new();
    gtk_file_dialog_set_title(dialog, _("Export as images"));
    if (d->folder) {
        GFile *f = g_file_new_for_path(d->folder);
        gtk_file_dialog_set_initial_folder(dialog, f);
        g_object_unref(f);
    }
    char name[600];
    snprintf(name, sizeof(name), "%s.%s", d->prefix ? d->prefix : "page", page_export_extension(format));
    gtk_file_dialog_set_initial_name(dialog, name);

    gtk_file_dialog_save(dialog, GTK_WINDOW(d->win), NULL, on_img_save_chosen, g_object_ref(d->win));
    g_object_unref(dialog);
}

static void on_img_cancel_clicked(GtkButton *, gpointer data) {
    gtk_window_destroy(GTK_WINDOW(((ExportImagesDialog *)data)->win));
}

static GtkWidget *img_row(const char *label, GtkWidget *control, GtkWidget *extra) {
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *l = gtk_label_new(label);
    gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
    gtk_widget_set_size_request(l, 120, -1);
    gtk_box_append(GTK_BOX(row), l);
    gtk_widget_set_hexpand(control, TRUE);
    gtk_box_append(GTK_BOX(row), control);
    if (extra) gtk_box_append(GTK_BOX(row), extra);
    return row;
}

void organize_op_export_images(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    int n = 0;
    PagePlanEntry *e = selected_entries(st, TRUE, &n);
    if (!e) return;
    App *app = tab->app;
    LOG_UI("user interaction: organize export images dialog, %d pages, doc=%d", n, tab->doc_id);

    ExportImagesDialog *d = new ExportImagesDialog();
    d->app = app;
    d->tab_doc_id = tab->doc_id;
    d->entries = e;
    d->n = n;
    d->folder = tab->path ? g_path_get_dirname(tab->path) : g_strdup(g_get_home_dir());

    GtkWidget *win = gtk_window_new();
    d->win = win;
    char title[128];
    snprintf(title, sizeof(title), ngettext("Export %d page as images", "Export %d pages as images", n), n);
    gtk_window_set_title(GTK_WINDOW(win), title);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    gtk_window_set_default_size(GTK_WINDOW(win), 420, -1);
    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);
    g_object_set_data_full(G_OBJECT(win), "export-images", d, export_images_dialog_free);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(content, 16);
    gtk_widget_set_margin_end(content, 16);
    gtk_widget_set_margin_top(content, 16);
    gtk_widget_set_margin_bottom(content, 16);
    gtk_window_set_child(GTK_WINDOW(win), content);

    const char *formats[] = { "PNG", "JPEG", _("PPM (uncompressed)"), NULL };
    d->format_dd = gtk_drop_down_new_from_strings(formats);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(d->format_dd), (guint)g_img_format);
    gtk_box_append(GTK_BOX(content), img_row(_("Format"), d->format_dd, NULL));

    d->quality_spin = gtk_spin_button_new_with_range(1.0, 100.0, 1.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->quality_spin), g_img_quality);
    d->quality_row = img_row(_("JPEG quality"), d->quality_spin, NULL);
    gtk_widget_set_visible(d->quality_row, g_img_format == PAGE_EXPORT_JPEG);
    gtk_box_append(GTK_BOX(content), d->quality_row);

    const char *dpis[] = { "72 DPI", "150 DPI", "300 DPI", "600 DPI", _("Custom"), NULL };
    d->dpi_dd = gtk_drop_down_new_from_strings(dpis);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(d->dpi_dd), (guint)g_img_dpi_choice);
    d->dpi_spin = gtk_spin_button_new_with_range(10.0, 1200.0, 10.0);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->dpi_spin), g_img_dpi_custom);
    gtk_widget_set_visible(d->dpi_spin, g_img_dpi_choice == IMG_DPI_N);
    gtk_box_append(GTK_BOX(content), img_row(_("Resolution"), d->dpi_dd, d->dpi_spin));

    char *base = g_path_get_basename(tab->path ? tab->path : "page");
    char stem[512];
    page_export_stem(stem, sizeof(stem), base);
    g_free(base);
    d->prefix = g_strdup(stem);
    GtkWidget *hint_label = gtk_label_new(n > 1 ? _("One file per page, numbered: name-001, name-002...") : NULL);
    gtk_widget_set_visible(hint_label, n > 1);
    gtk_label_set_xalign(GTK_LABEL(hint_label), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(hint_label), TRUE);
    gtk_widget_add_css_class(hint_label, "dim-label");
    gtk_box_append(GTK_BOX(content), hint_label);

    gtk_box_append(GTK_BOX(content), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *button_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(button_row, GTK_ALIGN_END);
    GtkWidget *cancel_btn = gtk_button_new_with_label(_("Cancel"));
    GtkWidget *export_btn = gtk_button_new_with_label(_("Export..."));
    gtk_widget_add_css_class(export_btn, "suggested-action");
    gtk_box_append(GTK_BOX(button_row), cancel_btn);
    gtk_box_append(GTK_BOX(button_row), export_btn);
    gtk_box_append(GTK_BOX(content), button_row);

    g_signal_connect(d->format_dd, "notify::selected", G_CALLBACK(on_img_format_changed), d);
    g_signal_connect(d->dpi_dd, "notify::selected", G_CALLBACK(on_img_dpi_changed), d);
    g_signal_connect(cancel_btn, "clicked", G_CALLBACK(on_img_cancel_clicked), d);
    g_signal_connect(export_btn, "clicked", G_CALLBACK(on_img_export_clicked), d);

    gtk_window_set_default_widget(GTK_WINDOW(win), export_btn);
    gtk_window_present(GTK_WINDOW(win));
}

static const double MM_PER_PT = 25.4 / 72.0;

struct CropDialog {
    App *app;
    int tab_doc_id;
    unsigned *uids;
    int n;
    GtkWidget *win;
    GtkWidget *mode_dd;
    GtkWidget *spin[4];
    GtkWidget *same;
    GtkWidget *remove;
    gboolean syncing;
};

static void on_crop_mode_changed(GObject *, GParamSpec *, gpointer data) {
    CropDialog *d = (CropDialog *)data;
    gtk_widget_set_sensitive(d->remove, gtk_drop_down_get_selected(GTK_DROP_DOWN(d->mode_dd)) == 0);
}

static void on_crop_spin_changed(GtkSpinButton *spin, gpointer data) {
    CropDialog *d = (CropDialog *)data;
    if (d->syncing || !gtk_check_button_get_active(GTK_CHECK_BUTTON(d->same))) return;
    d->syncing = TRUE;
    double v = gtk_spin_button_get_value(spin);
    for (GtkWidget *s : d->spin)
        if (s != GTK_WIDGET(spin)) gtk_spin_button_set_value(GTK_SPIN_BUTTON(s), v);
    d->syncing = FALSE;
}

static void on_crop_same_toggled(GtkCheckButton *, gpointer data) {
    CropDialog *d = (CropDialog *)data;
    on_crop_spin_changed(GTK_SPIN_BUTTON(d->spin[PAGE_SIDE_TOP]), d);
}

static void crop_dialog_free(gpointer p) {
    CropDialog *d = (CropDialog *)p;
    g_free(d->uids);
    delete d;
}

static void crop_apply(CropDialog *d, gboolean reset) {
    Tab *tab = d->app->tabByDocId(d->tab_doc_id);
    OrganizeState *st = tab ? tab->organize : NULL;
    if (st) {
        unsigned char *t = (unsigned char *)g_malloc0((size_t)st->plan.n + 1);
        int found = 0;
        for (int i = 0; i < st->plan.n; i++)
            for (int k = 0; k < d->n; k++)
                if (st->plan.e[i].uid == d->uids[k]) { t[i] = 1; found++; break; }
        float shown[4] = { 0, 0, 0, 0 };
        int remove = !reset && gtk_drop_down_get_selected(GTK_DROP_DOWN(d->mode_dd)) == 0
                     && gtk_check_button_get_active(GTK_CHECK_BUTTON(d->remove));
        if (!reset) {
            double sign = gtk_drop_down_get_selected(GTK_DROP_DOWN(d->mode_dd)) == 0 ? -1.0 : 1.0;
            for (int side = 0; side < 4; side++)
                shown[side] = (float)(sign * gtk_spin_button_get_value(GTK_SPIN_BUTTON(d->spin[side])) / MM_PER_PT);
        }
        if (found > 0) {
            LOG_UI("user interaction: organize %s, %d pages, top %.1f right %.1f bottom %.1f left %.1f pt%s, doc=%d",
                   reset ? "reset crop/margin" : "crop/margin", found, shown[0], shown[1], shown[2], shown[3],
                   remove ? ", delete outside" : "", tab->doc_id);
            begin_op(tab);
            page_plan_set_box(&st->plan, t, shown, remove);
            organize_changed(tab);
        }
        g_free(t);
    }
    gtk_window_destroy(GTK_WINDOW(d->win));
}

static void on_crop_apply_clicked(GtkButton *, gpointer data) { crop_apply((CropDialog *)data, FALSE); }
static void on_crop_reset_clicked(GtkButton *, gpointer data) { crop_apply((CropDialog *)data, TRUE); }
static void on_crop_cancel_clicked(GtkButton *, gpointer data) {
    gtk_window_destroy(GTK_WINDOW(((CropDialog *)data)->win));
}

void organize_op_crop(Tab *tab) {
    OrganizeState *st = tab ? tab->organize : NULL;
    if (!st) return;
    int c = 0;
    unsigned char *t = targets_alloc(st, 0, &c);
    if (c <= 0) {
        g_free(t);
        return;
    }
    CropDialog *d = new CropDialog();
    d->app = tab->app;
    d->tab_doc_id = tab->doc_id;
    d->uids = g_new0(unsigned, c);
    int first = -1;
    for (int i = 0; i < st->plan.n; i++) {
        if (!t[i]) continue;
        if (first < 0) first = i;
        d->uids[d->n++] = st->plan.e[i].uid;
    }
    g_free(t);
    LOG_UI("user interaction: organize crop/margin dialog, %d pages, doc=%d", d->n, tab->doc_id);

    const PagePlanEntry *pe = &st->plan.e[first];
    float shown[4];
    for (int side = 0; side < 4; side++) shown[side] = pe->box[page_side_before_rotation(side, pe->rot)];
    gboolean margin = shown[0] > 0 || shown[1] > 0 || shown[2] > 0 || shown[3] > 0;

    GtkWidget *win = gtk_window_new();
    d->win = win;
    char title[128];
    snprintf(title, sizeof(title), ngettext("Crop or add margin to %d page", "Crop or add margin to %d pages", d->n), d->n);
    gtk_window_set_title(GTK_WINDOW(win), title);
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(tab->app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);
    gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);
    g_object_set_data_full(G_OBJECT(win), "crop-dialog", d, crop_dialog_free);

    GtkWidget *content = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_set_margin_start(content, 16);
    gtk_widget_set_margin_end(content, 16);
    gtk_widget_set_margin_top(content, 16);
    gtk_widget_set_margin_bottom(content, 16);
    gtk_window_set_child(GTK_WINDOW(win), content);

    const char *modes[] = { _("Crop"), _("Add margin"), NULL };
    d->mode_dd = gtk_drop_down_new_from_strings(modes);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(d->mode_dd), margin ? 1 : 0);
    gtk_box_append(GTK_BOX(content), img_row(_("Action"), d->mode_dd, NULL));

    const char *labels[4] = { _("Top (mm)"), _("Right (mm)"), _("Bottom (mm)"), _("Left (mm)") };
    const int order[4] = { PAGE_SIDE_TOP, PAGE_SIDE_BOTTOM, PAGE_SIDE_LEFT, PAGE_SIDE_RIGHT };
    for (int k = 0; k < 4; k++) {
        int side = order[k];
        d->spin[side] = gtk_spin_button_new_with_range(0.0, 500.0, 0.5);
        gtk_spin_button_set_digits(GTK_SPIN_BUTTON(d->spin[side]), 1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(d->spin[side]), fabs(shown[side]) * MM_PER_PT);
        gtk_box_append(GTK_BOX(content), img_row(labels[side], d->spin[side], NULL));
    }
    gboolean all_same = shown[0] == shown[1] && shown[1] == shown[2] && shown[2] == shown[3];
    d->same = gtk_check_button_new_with_label(_("Same on all sides"));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(d->same), all_same);
    gtk_box_append(GTK_BOX(content), d->same);
    for (GtkWidget *s : d->spin) g_signal_connect(s, "value-changed", G_CALLBACK(on_crop_spin_changed), d);
    g_signal_connect(d->same, "toggled", G_CALLBACK(on_crop_same_toggled), d);
    d->remove = gtk_check_button_new_with_label(_("Delete the content outside the crop (cannot be undone after saving)"));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(d->remove), pe->crop_remove);
    gtk_widget_set_sensitive(d->remove, !margin);
    gtk_box_append(GTK_BOX(content), d->remove);
    g_signal_connect(d->mode_dd, "notify::selected", G_CALLBACK(on_crop_mode_changed), d);
    GtkWidget *hint = gtk_label_new(_("Sides as the page appears in the grid. Without deleting, the content "
                                      "outside a crop stays in the file, only hidden."));
    gtk_label_set_xalign(GTK_LABEL(hint), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(hint), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(hint), 48);
    gtk_widget_add_css_class(hint, "dim-label");
    gtk_box_append(GTK_BOX(content), hint);

    gtk_box_append(GTK_BOX(content), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *reset_btn = gtk_button_new_with_label(_("Restore Page"));
    gtk_widget_set_sensitive(reset_btn, page_plan_entry_has_box(pe));
    GtkWidget *spacer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(spacer, TRUE);
    GtkWidget *cancel_btn = gtk_button_new_with_label(_("Cancel"));
    GtkWidget *apply_btn = gtk_button_new_with_label(_("Apply"));
    gtk_widget_add_css_class(apply_btn, "suggested-action");
    gtk_box_append(GTK_BOX(row), reset_btn);
    gtk_box_append(GTK_BOX(row), spacer);
    gtk_box_append(GTK_BOX(row), cancel_btn);
    gtk_box_append(GTK_BOX(row), apply_btn);
    gtk_box_append(GTK_BOX(content), row);
    g_signal_connect(reset_btn, "clicked", G_CALLBACK(on_crop_reset_clicked), d);
    g_signal_connect(cancel_btn, "clicked", G_CALLBACK(on_crop_cancel_clicked), d);
    g_signal_connect(apply_btn, "clicked", G_CALLBACK(on_crop_apply_clicked), d);
    gtk_window_set_default_widget(GTK_WINDOW(win), apply_btn);
    gtk_window_present(GTK_WINDOW(win));
}

void organize_ops_pages_saved(App *app, Tab *tab) {

    (void)app;
    organize_view_forget_doc(tab, tab->doc_id);
    organize_state_reset(tab);
}

struct CtxItem {
    Tab *tab;
    int action;
    int gap;
    int only;
};

enum {
    CTX_COPY,
    CTX_PASTE,
    CTX_DUPLICATE,
    CTX_DELETE,
    CTX_ROTATE_LEFT,
    CTX_ROTATE_RIGHT,
    CTX_EXPORT_PDF,
    CTX_EXPORT_IMAGES,
    CTX_BLANK,
    CTX_REVERSE,
    CTX_CROP,
};

static void on_ctx_item_clicked(GtkButton *b, gpointer data) {
    CtxItem *it = (CtxItem *)data;

    GtkWidget *pop = gtk_widget_get_ancestor(GTK_WIDGET(b), GTK_TYPE_POPOVER);
    if (pop) gtk_popover_popdown(GTK_POPOVER(pop));
    Tab *tab = it->tab;
    OrganizeState *st = tab->organize;
    if (!st) return;
    LOG_UI("user interaction: organize context menu action %d (only %d), doc=%d", it->action, it->only, tab->doc_id);

    if (it->only >= st->plan.n) return;
    st->op_only = it->only;
    switch (it->action) {
        case CTX_COPY: organize_op_copy(tab); break;
        case CTX_PASTE: organize_op_paste(tab, it->gap); break;
        case CTX_DUPLICATE: organize_op_duplicate(tab); break;
        case CTX_DELETE: organize_op_delete(tab); break;
        case CTX_ROTATE_LEFT: organize_op_rotate(tab, -1); break;
        case CTX_ROTATE_RIGHT: organize_op_rotate(tab, +1); break;
        case CTX_EXPORT_PDF: organize_op_export_pdf(tab); break;
        case CTX_EXPORT_IMAGES: organize_op_export_images(tab); break;
        case CTX_BLANK: organize_op_insert_blank(tab, it->gap); break;
        case CTX_REVERSE: organize_op_reverse(tab); break;
        case CTX_CROP: organize_op_crop(tab); break;
        default: break;
    }

    if (tab->organize) tab->organize->op_only = -1;
}

static GtkWidget *ctx_add(GtkWidget *box, Tab *tab, const char *icon, const char *label, const char *shortcut,
                          int action, int gap, int only, gboolean sensitive) {
    GtkWidget *item = shortcut ? icon_asset_menu_item_with_shortcut(icon, label, shortcut)
                               : icon_asset_menu_item(icon, label);
    CtxItem *it = g_new0(CtxItem, 1);
    it->tab = tab;
    it->action = action;
    it->gap = gap;
    it->only = only;
    g_object_set_data_full(G_OBJECT(item), "ctx-item", it, g_free);
    g_signal_connect(item, "clicked", G_CALLBACK(on_ctx_item_clicked), it);
    gtk_widget_set_sensitive(item, sensitive);
    gtk_box_append(GTK_BOX(box), item);
    return item;
}

static void on_ctx_area_destroy(GtkWidget *area, gpointer pop) {
    g_object_set_data(G_OBJECT(area), "organize-context-menu", NULL);
    gtk_widget_unparent(GTK_WIDGET(pop));
}

void organize_show_context_menu(Tab *tab, int index, double x, double y) {
    OrganizeState *st = tab ? tab->organize : NULL;
    GtkWidget *area = organize_view_canvas(tab);
    if (!st || !area) return;
    gboolean can_paste = organize_clipboard_has_pages();
    gboolean show_paste = can_paste || clipboard_pending();

    GtkWidget *pop = GTK_WIDGET(g_object_get_data(G_OBJECT(area), "organize-context-menu"));
    if (!pop) {
        pop = gtk_popover_new();
        gtk_widget_set_parent(pop, area);
        gtk_popover_set_has_arrow(GTK_POPOVER(pop), FALSE);
        gtk_popover_set_position(GTK_POPOVER(pop), GTK_POS_BOTTOM);
        gtk_widget_set_halign(pop, GTK_ALIGN_START);

        g_object_set_data(G_OBJECT(area), "organize-context-menu", pop);
        g_signal_connect(area, "destroy", G_CALLBACK(on_ctx_area_destroy), pop);
    }
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(box, "menu-page");

    if (index < 0) {
        if (show_paste) ctx_add(box, tab, "menu-paste", _("Paste"), "Ctrl+V", CTX_PASTE, st->plan.n, -1, can_paste);
        ctx_add(box, tab, "organize-blank-page", _("Insert blank page"), NULL, CTX_BLANK, st->plan.n, -1, TRUE);
    } else {

        int only = st->sel.sel[index] ? -1 : index;
        int c = only >= 0 ? 1 : page_select_count(&st->sel);
        ctx_add(box, tab, "menu-copy", _("Copy"), "Ctrl+C", CTX_COPY, 0, only, c > 0);
        if (show_paste) {
            ctx_add(box, tab, "menu-paste", _("Paste before"), NULL, CTX_PASTE, index, -1, can_paste);
            ctx_add(box, tab, "menu-paste", _("Paste after"), NULL, CTX_PASTE, index + 1, -1, can_paste);
        }
        ctx_add(box, tab, "organize-blank-page", _("Insert blank page before"), NULL, CTX_BLANK, index, -1, TRUE);
        ctx_add(box, tab, "organize-blank-page", _("Insert blank page after"), NULL, CTX_BLANK, index + 1, -1, TRUE);
        ctx_add(box, tab, "organize-duplicate", _("Duplicate"), "Ctrl+D", CTX_DUPLICATE, 0, only, c > 0);
        ctx_add(box, tab, "annot-clear", _("Delete"), "Canc", CTX_DELETE, 0, only, c > 0 && c < st->plan.n);
        ctx_add(box, tab, "menu-rotate-left", _("Rotate left"), "Ctrl+Shift+R", CTX_ROTATE_LEFT, 0, only, c > 0);
        ctx_add(box, tab, "menu-rotate-right", _("Rotate right"), "Ctrl+R", CTX_ROTATE_RIGHT, 0, only, c > 0);
        if (only < 0 && c >= 2)
            ctx_add(box, tab, "organize-reverse", _("Reverse order"), NULL, CTX_REVERSE, 0, -1, TRUE);
        ctx_add(box, tab, "organize-crop", _("Crop or add margin..."), NULL, CTX_CROP, 0, only, c > 0);
        gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
        ctx_add(box, tab, "organize-export-pdf", _("Export to PDF..."), NULL, CTX_EXPORT_PDF, 0, only, c > 0);
        ctx_add(box, tab, "organize-export-image", _("Export as images..."), NULL, CTX_EXPORT_IMAGES, 0, only, c > 0);
    }
    gtk_popover_set_child(GTK_POPOVER(pop), box);
    GdkRectangle rect = { (int)x, (int)y, 1, 1 };
    gtk_popover_set_pointing_to(GTK_POPOVER(pop), &rect);
    gtk_popover_popup(GTK_POPOVER(pop));
    LOG_UI("user interaction: organize context menu on %d, doc=%d", index, tab->doc_id);
}
