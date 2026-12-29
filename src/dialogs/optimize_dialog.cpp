#include "optimize_dialog.h"

#include <gtk/gtk.h>
#include <glib/gi18n.h>
#include <glib/gstdio.h>
#include <string.h>

#include "../core/tab_full.h"
#include "../core/job.h"
#include "../core/app_log.h"
#include "../core/sig_rewrite_warning.h"
#include "../app/app_state.h"
#include "../model/optimize_options.h"
#include "../model/save_target_policy.h"
#ifdef PDFVIEWER_WITH_ORGANIZE
#include "../model/organize.h"
#endif
#include "../ui/theme.h"
#include "accordion.h"
#include "check_group.h"

namespace {

OptimizeOptions g_last = optimize_options_default();

enum { SEC_CLEAN, SEC_IMAGES, SEC_FONTS, SEC_REMOVE, SEC_ACTIVE, SEC_RASTER, SEC_N };
int g_open_section = SEC_IMAGES;

const int DIALOG_DEFAULT_HEIGHT = 600;
const int SECTIONS_MIN_HEIGHT = 160;

enum { GROUP_ATTACHMENTS, GROUP_SCRIPTS, GROUP_ACTIONS, GROUP_N };

struct OptimizeDialog {
    App *app;
    int doc_id;
    GtkWidget *win;
    GtkWidget *remove_unused, *compress_streams, *object_streams, *clean_content;
    GtkWidget *images, *image_preset;
    GtkWidget *subset_fonts;
    GtkWidget *drop_metadata, *drop_image_metadata, *drop_thumbnails, *drop_structure, *drop_attachments, *drop_javascript;
    GtkWidget *drop_attachment_annots, *drop_associated_files, *drop_xfa, *drop_multimedia, *reencode_images;
    GtkWidget *drop_uri_actions, *drop_launch_actions, *drop_submit_actions, *drop_remote_gotos, *drop_embedded_gotos;
    CheckGroup groups[GROUP_N];
    GtkWidget *drop_info, *drop_comment_authors, *drop_private_data;
    Accordion sections;
    GtkWidget *preset[OPTIMIZE_PRESET_N];
    GtkWidget *preset_note;
    gboolean writing;

    GtkWidget *rasterize, *raster_preset, *raster_estimate, *raster_warning;
    double area_pt2;
    int pages;
};

GtkWidget *section(OptimizeDialog *d, GtkWidget *parent, const char *title) {
    GtkWidget *lbl = gtk_label_new(NULL);
    char *markup = g_markup_printf_escaped("<b>%s</b>", title);
    gtk_label_set_markup(GTK_LABEL(lbl), markup);
    g_free(markup);

    GtkWidget *exp = gtk_expander_new(NULL);
    gtk_expander_set_label_widget(GTK_EXPANDER(exp), lbl);
    gtk_widget_set_margin_top(exp, 6);
    accordion_add(&d->sections, exp);
    GtkWidget *inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_start(inner, 18);
    gtk_widget_set_margin_top(inner, 4);
    gtk_expander_set_child(GTK_EXPANDER(exp), inner);
    gtk_box_append(GTK_BOX(parent), exp);
    return inner;
}

GtkWidget *check(GtkWidget *box, const char *label, int active) {
    GtkWidget *c = gtk_check_button_new_with_label(label);
    gtk_check_button_set_active(GTK_CHECK_BUTTON(c), active);
    gtk_box_append(GTK_BOX(box), c);
    return c;
}

GtkWidget *note(GtkWidget *box, const char *text) {
    GtkWidget *lbl = gtk_label_new(text);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_label_set_wrap(GTK_LABEL(lbl), TRUE);
    gtk_label_set_max_width_chars(GTK_LABEL(lbl), 52);
    gtk_widget_add_css_class(lbl, "dim-label");
    gtk_box_append(GTK_BOX(box), lbl);
    return lbl;
}

int active(GtkWidget *c) {
    return gtk_check_button_get_active(GTK_CHECK_BUTTON(c)) ? 1 : 0;
}

void group_start(GtkWidget *box, CheckGroup *g, const char *label) {
    check_group_start(g, check(box, label, 0));
}

GtkWidget *group_item(GtkWidget *box, CheckGroup *g, const char *label, int on) {
    GtkWidget *c = check(box, label, on);
    gtk_widget_set_margin_start(c, 24);
    check_group_add(g, c);
    return c;
}

void on_images_toggled(GtkCheckButton *c, gpointer user_data) {
    gtk_widget_set_sensitive(GTK_WIDGET(user_data), gtk_check_button_get_active(c));
}

void sync_raster(OptimizeDialog *d) {
    gboolean on = active(d->rasterize);
    gtk_widget_set_sensitive(d->raster_preset, on);
    gtk_widget_set_visible(d->raster_estimate, on);
    gtk_widget_set_visible(d->raster_warning, on);
    gtk_widget_set_sensitive(d->remove_unused, !on);
    gtk_widget_set_sensitive(d->images, !on);
    gtk_widget_set_sensitive(d->image_preset, !on && active(d->images));
    gtk_widget_set_sensitive(d->subset_fonts, !on);
    gtk_widget_set_sensitive(d->reencode_images, !on);
    if (on) {
        double lo = 0, hi = 0;
        double mid = optimize_raster_estimate_bytes(d->area_pt2, d->pages,
                                             (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(d->raster_preset)), &lo, &hi);
        char *s_mid = g_format_size((guint64)mid), *s_lo = g_format_size((guint64)lo), *s_hi = g_format_size((guint64)hi);
        char *text = g_strdup_printf(_("Estimated size: about %s (between %s and %s, depending on what the pages contain)."),
                                     s_mid, s_lo, s_hi);
        gtk_label_set_text(GTK_LABEL(d->raster_estimate), text);
        g_free(text);
        g_free(s_hi);
        g_free(s_lo);
        g_free(s_mid);
    }
}

OptimizeOptions read_options(OptimizeDialog *d);
void sync_presets(OptimizeDialog *d);

void on_any_toggled(GtkCheckButton *, gpointer user_data) {
    OptimizeDialog *d = (OptimizeDialog *)user_data;
    if (d->writing) return;
    sync_raster(d);
    sync_presets(d);
}

void on_raster_preset_changed(GObject *, GParamSpec *, gpointer user_data) {
    sync_raster((OptimizeDialog *)user_data);
}

void on_cancel_clicked(GtkButton *, gpointer user_data) {
    gtk_window_destroy(GTK_WINDOW(((OptimizeDialog *)user_data)->win));
}

OptimizeOptions read_options(OptimizeDialog *d) {
    OptimizeOptions o = optimize_options_default();
    o.drop_info = active(d->drop_info);
    o.drop_comment_authors = active(d->drop_comment_authors);
    o.drop_private_data = active(d->drop_private_data);
    o.drop_attachment_annots = active(d->drop_attachment_annots);
    o.drop_associated_files = active(d->drop_associated_files);
    o.drop_uri_actions = active(d->drop_uri_actions);
    o.drop_launch_actions = active(d->drop_launch_actions);
    o.drop_submit_actions = active(d->drop_submit_actions);
    o.drop_remote_gotos = active(d->drop_remote_gotos);
    o.drop_embedded_gotos = active(d->drop_embedded_gotos);
    o.drop_multimedia = active(d->drop_multimedia);
    o.drop_xfa = active(d->drop_xfa);
    o.reencode_images = active(d->reencode_images);
    o.remove_unused = active(d->remove_unused);
    o.compress_streams = active(d->compress_streams);
    o.object_streams = active(d->object_streams);
    o.clean_content = active(d->clean_content);
    o.images = active(d->images);
    o.image_preset = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(d->image_preset));
    o.subset_fonts = active(d->subset_fonts);
    o.drop_metadata = active(d->drop_metadata);
    o.drop_image_metadata = active(d->drop_image_metadata);
    o.drop_thumbnails = active(d->drop_thumbnails);
    o.drop_structure = active(d->drop_structure);
    o.drop_attachments = active(d->drop_attachments);
    o.drop_javascript = active(d->drop_javascript);
    o.rasterize = active(d->rasterize);
    o.raster_preset = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(d->raster_preset));
    return o;
}

void write_options(OptimizeDialog *d, const OptimizeOptions *o) {
    const struct { GtkWidget *box; int on; } checks[] = {
        { d->remove_unused, o->remove_unused }, { d->compress_streams, o->compress_streams },
        { d->object_streams, o->object_streams }, { d->clean_content, o->clean_content },
        { d->images, o->images }, { d->subset_fonts, o->subset_fonts },
        { d->reencode_images, o->reencode_images },
        { d->drop_info, o->drop_info }, { d->drop_metadata, o->drop_metadata },
        { d->drop_image_metadata, o->drop_image_metadata },
        { d->drop_comment_authors, o->drop_comment_authors }, { d->drop_private_data, o->drop_private_data },
        { d->drop_thumbnails, o->drop_thumbnails }, { d->drop_structure, o->drop_structure },
        { d->drop_attachments, o->drop_attachments }, { d->drop_attachment_annots, o->drop_attachment_annots },
        { d->drop_associated_files, o->drop_associated_files }, { d->drop_javascript, o->drop_javascript },
        { d->drop_xfa, o->drop_xfa }, { d->drop_uri_actions, o->drop_uri_actions },
        { d->drop_launch_actions, o->drop_launch_actions }, { d->drop_submit_actions, o->drop_submit_actions },
        { d->drop_remote_gotos, o->drop_remote_gotos }, { d->drop_embedded_gotos, o->drop_embedded_gotos },
        { d->drop_multimedia, o->drop_multimedia }, { d->rasterize, o->rasterize },
    };
    d->writing = TRUE;
    for (const auto &c : checks) gtk_check_button_set_active(GTK_CHECK_BUTTON(c.box), c.on);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(d->image_preset), (guint)o->image_preset);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(d->raster_preset), (guint)o->raster_preset);
    d->writing = FALSE;
    sync_raster(d);
    sync_presets(d);
}

void on_preset_toggled(GtkToggleButton *button, gpointer user_data) {
    OptimizeDialog *d = (OptimizeDialog *)user_data;
    if (d->writing) return;
    int preset = 0;
    while (preset < OPTIMIZE_PRESET_N - 1 && d->preset[preset] != GTK_WIDGET(button)) preset++;
    OptimizeOptions o = read_options(d);
    gboolean on = gtk_toggle_button_get_active(button);
    if (on) optimize_options_add_preset(&o, preset);
    else optimize_options_remove_preset(&o, preset);
    write_options(d, &o);

    const int opens[OPTIMIZE_PRESET_N] = { SEC_ACTIVE, SEC_REMOVE, SEC_IMAGES, SEC_RASTER };
    if (on) accordion_open(&d->sections, opens[preset]);
}

void sync_presets(OptimizeDialog *d) {
    if (!d->preset_note) return;
    const char *texts[OPTIMIZE_PRESET_N] = {
        _("Make safe: all attachments and active content, and the JBIG2 and JPEG 2000 conversion (under Images). It "
          "does not certify that the file is harmless."),
        _("Anonymize: properties, metadata, comment authors, thumbnails and all attached files. Text and images on "
          "the pages are not changed."),
        _("Reduce size: cleanup, reduced fonts, medium quality images, no thumbnails or private program data."),
        _("Lock content: pages become images, without scripts or attached files. Text, links and form fields are "
          "lost."),
    };
    OptimizeOptions o = read_options(d);
    GString *text = g_string_new(NULL);
    d->writing = TRUE;
    for (int i = 0; i < OPTIMIZE_PRESET_N; i++) {
        gboolean on = optimize_options_has_preset(&o, i);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(d->preset[i]), on);
        if (on) g_string_append_printf(text, "%s%s", text->len ? "\n" : "", texts[i]);
    }
    d->writing = FALSE;
    gtk_label_set_text(GTK_LABEL(d->preset_note), text->str);
    gtk_widget_set_visible(d->preset_note, text->len > 0);
    g_string_free(text, TRUE);
}

void submit(OptimizeDialog *d, const char *dest) {
    Tab *tab = d->app->tabByDocId(d->doc_id);
    if (tab && tab->path) {
        OptimizeOptions o = read_options(d);
        g_last = o;
        LOG_UI("user interaction: Optimize PDF, doc=%d -> %s, images=%d preset=%d fonts=%d drop=%d%d%d%d%d%d active=%d%d%d%d%d%d%d%d%d reencode=%d identity=%d%d%d raster=%d/%d",
               d->doc_id, dest ? dest : "(replace)", o.images, o.image_preset, o.subset_fonts, o.drop_metadata,
               o.drop_image_metadata, o.drop_thumbnails, o.drop_structure, o.drop_attachments, o.drop_javascript,
               o.drop_attachment_annots, o.drop_associated_files, o.drop_uri_actions, o.drop_launch_actions,
               o.drop_submit_actions, o.drop_remote_gotos, o.drop_embedded_gotos, o.drop_multimedia, o.drop_xfa,
               o.reencode_images, o.drop_info, o.drop_comment_authors, o.drop_private_data,
               o.rasterize, o.raster_preset);
        Job *job = g_new0(Job, 1);
        job->type = JOB_OPTIMIZE;
        job->doc_id = d->doc_id;
        job->path = g_strdup(tab->path);
        job->optimize = o;
        job->optimize_dest_path = g_strdup(dest);
        d->app->pushJob(job);
    }
    gtk_window_destroy(GTK_WINDOW(d->win));
}

void on_replace_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    GtkWindow *win = GTK_WINDOW(user_data);
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    OptimizeDialog *d = (OptimizeDialog *)g_object_get_data(G_OBJECT(win), "optimize-dialog");
    if (choice == 1 && d && gtk_widget_get_visible(GTK_WIDGET(win))) submit(d, NULL);
    g_object_unref(win);
}

void on_replace_clicked(GtkButton *, gpointer user_data) {
    OptimizeDialog *d = (OptimizeDialog *)user_data;
    GtkAlertDialog *alert = gtk_alert_dialog_new("%s", _("Replace the original file?"));

    Tab *tab = d->app->tabByDocId(d->doc_id);
    char *sig_text = tab ? sig_rewrite_warning_text(sig_rewrite_count(tab->signed_count, tab->sigs.count)) : NULL;

    const char *raster_text = active(d->rasterize)
        ? _("The pages become images: text, links, form fields and annotations are lost for good.") : NULL;
    char *detail = g_strconcat(_("The optimization cannot be undone: removed content and downsampled "
                                 "images are lost for good. To keep the original, save a copy instead."),
                               raster_text ? "\n\n" : "", raster_text ? raster_text : "",
                               sig_text ? "\n\n" : "", sig_text ? sig_text : "", NULL);
    gtk_alert_dialog_set_detail(alert, detail);
    g_free(detail);
    g_free(sig_text);
    const char *buttons[] = { _("Cancel"), _("Replace"), NULL };
    gtk_alert_dialog_set_buttons(alert, buttons);
    gtk_alert_dialog_set_cancel_button(alert, 0);
    gtk_alert_dialog_set_default_button(alert, 0);
    gtk_alert_dialog_choose(alert, GTK_WINDOW(d->win), NULL, on_replace_confirmed, g_object_ref(d->win));
    g_object_unref(alert);
}

void on_copy_chosen(GObject *source, GAsyncResult *res, gpointer user_data) {
    GtkWindow *win = GTK_WINDOW(user_data);
    GFile *file = gtk_file_dialog_save_finish(GTK_FILE_DIALOG(source), res, NULL);
    OptimizeDialog *d = (OptimizeDialog *)g_object_get_data(G_OBJECT(win), "optimize-dialog");
    if (file && d && gtk_widget_get_visible(GTK_WIDGET(win))) {
        char *dest = g_file_get_path(file);

        Tab *tab = d->app->tabByDocId(d->doc_id);
        GPtrArray *others = g_ptr_array_new();
        for (guint i = 0; i < d->app->tabs->len; i++) {
            Tab *t = (Tab *)g_ptr_array_index(d->app->tabs, i);
            if (t != tab && t->path) g_ptr_array_add(others, t->path);
        }
        SaveTargetVerdict v = save_target_check(dest, tab ? tab->path : NULL,
                                                (const char *const *)others->pdata, (int)others->len);
        g_ptr_array_free(others, TRUE);
        if (v == SAVE_TARGET_OK) {
            submit(d, dest);
        } else {
            d->app->showError(v == SAVE_TARGET_NOT_LOCAL
                                  ? _("Optimization failed: the destination must be a local file.")
                                  : _("Optimization failed: the destination is a file open in Montecristo. Choose another name."));
        }
        g_free(dest);
    }
    if (file) g_object_unref(file);
    g_object_unref(win);
}

void on_copy_clicked(GtkButton *, gpointer user_data) {
    OptimizeDialog *d = (OptimizeDialog *)user_data;
    Tab *tab = d->app->tabByDocId(d->doc_id);
    if (!tab || !tab->path) return;
    GtkFileDialog *fd = gtk_file_dialog_new();
    gtk_file_dialog_set_title(fd, _("Save optimized copy"));
    char *dir = g_path_get_dirname(tab->path);
    GFile *folder = g_file_new_for_path(dir);
    gtk_file_dialog_set_initial_folder(fd, folder);
    g_object_unref(folder);
    g_free(dir);
    char *base = g_path_get_basename(tab->path);
    char *dot = strrchr(base, '.');
    if (dot && g_ascii_strcasecmp(dot, ".pdf") == 0) *dot = '\0';
    char *name = g_strdup_printf(_("%s-optimized.pdf"), base);
    gtk_file_dialog_set_initial_name(fd, name);
    g_free(name);
    g_free(base);
    gtk_file_dialog_save(fd, GTK_WINDOW(d->win), NULL, on_copy_chosen, g_object_ref(d->win));
    g_object_unref(fd);
}

gboolean tab_has_unsaved_changes(Tab *tab) {
    gboolean dirty = tab->annots.dirty || tab->forms.dirty;
#ifdef PDFVIEWER_WITH_ORGANIZE
    dirty = dirty || organize_has_changes(tab);
#endif
    return dirty;
}

}

void show_optimize_dialog(App *app, Tab *tab) {
    if (!tab || !tab->doc_loaded || !tab->path) return;

    GtkWidget *win = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(win), _("Optimize PDF"));
    gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app->window));
    gtk_window_set_modal(GTK_WINDOW(win), TRUE);

    gtk_window_set_resizable(GTK_WINDOW(win), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(win), -1, DIALOG_DEFAULT_HEIGHT);
    ui_dialog_window_setup(GTK_WINDOW(win), FALSE);

    OptimizeDialog *d = g_new0(OptimizeDialog, 1);
    d->app = app;
    d->doc_id = tab->doc_id;
    d->win = win;
    g_object_set_data_full(G_OBJECT(win), "optimize-dialog", d, g_free);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_window_set_child(GTK_WINDOW(win), box);

    GStatBuf st;
    char *size = g_stat(tab->path, &st) == 0 ? g_format_size((guint64)st.st_size) : g_strdup("?");
    char *base = g_path_get_basename(tab->path);
    char *head = g_strdup_printf(_("%s — %s."), base, size);
    note(box, head);
    g_free(head);
    g_free(base);
    g_free(size);

    GtkWidget *presets_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_top(presets_row, 4);
    const char *shortcuts[OPTIMIZE_PRESET_N] = { _("Make safe"), _("Anonymize"), _("Reduce size"), _("Lock content") };
    for (int i = 0; i < OPTIMIZE_PRESET_N; i++) {
        d->preset[i] = gtk_toggle_button_new_with_label(shortcuts[i]);
        gtk_widget_set_hexpand(d->preset[i], TRUE);
        gtk_box_append(GTK_BOX(presets_row), d->preset[i]);
    }
    gtk_box_append(GTK_BOX(box), presets_row);
    GtkWidget *preset_note = note(box, "");
    gtk_widget_set_visible(preset_note, FALSE);

    const OptimizeOptions *o = &g_last;

    GtkWidget *sections = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_margin_end(sections, 8);
    GtkWidget *scroller = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroller), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroller), SECTIONS_MIN_HEIGHT);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroller), TRUE);
    gtk_widget_set_vexpand(scroller, TRUE);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroller), sections);
    gtk_box_append(GTK_BOX(box), scroller);
    if (o->rasterize) g_open_section = SEC_RASTER;
    d->sections.open = &g_open_section;

    GtkWidget *s = section(d, sections, _("Cleanup and compression"));
    d->remove_unused = check(s, _("Remove unused and duplicate objects"), o->remove_unused);
    d->compress_streams = check(s, _("Compress streams"), o->compress_streams);
    d->object_streams = check(s, _("Pack small objects into object streams"), o->object_streams);
    d->clean_content = check(s, _("Rewrite page contents in a clean form"), o->clean_content);

    s = section(d, sections, _("Images"));
    d->images = check(s, _("Downsample and recompress images (lossy)"), o->images);
    const char *presets[] = { _("High (300 dpi, JPEG 85)"), _("Medium (150 dpi, JPEG 75)"),
                              _("Low (96 dpi, JPEG 60)"), NULL };
    d->image_preset = gtk_drop_down_new_from_strings(presets);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(d->image_preset), (guint)o->image_preset);
    gtk_widget_set_halign(d->image_preset, GTK_ALIGN_START);
    gtk_widget_set_margin_start(d->image_preset, 24);
    gtk_widget_set_sensitive(d->image_preset, o->images);
    gtk_box_append(GTK_BOX(s), d->image_preset);
    g_signal_connect(d->images, "toggled", G_CALLBACK(on_images_toggled), d->image_preset);

    d->reencode_images = check(s, _("Convert JBIG2 and JPEG 2000 images to a simpler format (larger file)"),
                               o->reencode_images);

    s = section(d, sections, _("Fonts"));
    d->subset_fonts = check(s, _("Keep only the characters used in embedded fonts"), o->subset_fonts);

    s = section(d, sections, _("Remove from the document"));
    d->drop_info = check(s, _("Document properties (title, author, programs, dates)"), o->drop_info);
    d->drop_metadata = check(s, _("XMP metadata (removing them loses PDF/A conformance)"), o->drop_metadata);
    d->drop_image_metadata = check(s, _("Image metadata (EXIF, XMP)"), o->drop_image_metadata);
    d->drop_comment_authors = check(s, _("Authors and dates of comments"), o->drop_comment_authors);
    d->drop_private_data = check(s, _("Private program data and metadata of single objects"), o->drop_private_data);
    d->drop_thumbnails = check(s, _("Page thumbnails"), o->drop_thumbnails);
    d->drop_structure = check(s, _("Tag structure (accessibility)"), o->drop_structure);

    s = section(d, sections, _("Remove attachments and active content"));
    CheckGroup *g = &d->groups[GROUP_ATTACHMENTS];
    group_start(s, g, _("Attached files"));
    d->drop_attachments = group_item(s, g, _("Document attachment list"), o->drop_attachments);
    d->drop_attachment_annots = group_item(s, g, _("Attachments placed on pages"), o->drop_attachment_annots);
    d->drop_associated_files = group_item(s, g, _("Files associated with pages and objects"), o->drop_associated_files);
    g = &d->groups[GROUP_SCRIPTS];
    group_start(s, g, _("Scripts and dynamic forms"));
    d->drop_javascript = group_item(s, g, _("JavaScript (including form calculations)"), o->drop_javascript);
    d->drop_xfa = group_item(s, g, _("XFA data, even if the form becomes empty"), o->drop_xfa);
    g = &d->groups[GROUP_ACTIONS];
    group_start(s, g, _("Links and actions"));
    d->drop_uri_actions = group_item(s, g, _("Web and email addresses"), o->drop_uri_actions);
    d->drop_launch_actions = group_item(s, g, _("Opening programs and files"), o->drop_launch_actions);
    d->drop_submit_actions = group_item(s, g, _("Sending and importing form data"), o->drop_submit_actions);
    d->drop_remote_gotos = group_item(s, g, _("Links to other documents"), o->drop_remote_gotos);
    d->drop_embedded_gotos = group_item(s, g, _("Links to attached documents"), o->drop_embedded_gotos);
    d->drop_multimedia = check(s, _("Multimedia and RichMedia content"), o->drop_multimedia);

    s = section(d, sections, _("Convert pages to images"));
    d->rasterize = check(s, _("Convert pages to images"), o->rasterize);
    const char *raster_presets[] = { _("High (300 dpi, JPEG 85)"), _("Medium (150 dpi, JPEG 75)"),
                                     _("Low (96 dpi, JPEG 60)"), NULL };
    d->raster_preset = gtk_drop_down_new_from_strings(raster_presets);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(d->raster_preset), (guint)o->raster_preset);
    gtk_widget_set_halign(d->raster_preset, GTK_ALIGN_START);
    gtk_widget_set_margin_start(d->raster_preset, 24);
    gtk_box_append(GTK_BOX(s), d->raster_preset);
    d->raster_estimate = note(s, "");
    d->raster_warning = note(s, _("Each page becomes a single image with its annotations and form fields merged "
                                  "into it. Afterwards the text can no longer be selected, copied or searched, "
                                  "links and form fields stop working, and annotations can no longer be edited. "
                                  "Bookmarks are kept. Unused objects are always removed, so the old content "
                                  "does not stay in the file."));
    for (int i = 0; tab->pages && i < tab->page_count; i++) d->area_pt2 += tab->pages[i].w_pt * tab->pages[i].h_pt;
    d->pages = tab->page_count;

    GtkWidget *all[] = { d->remove_unused, d->compress_streams, d->object_streams, d->clean_content, d->images,
                         d->subset_fonts, d->reencode_images, d->drop_info, d->drop_metadata, d->drop_image_metadata,
                         d->drop_comment_authors, d->drop_private_data, d->drop_thumbnails, d->drop_structure,
                         d->drop_attachments, d->drop_attachment_annots, d->drop_associated_files, d->drop_javascript,
                         d->drop_xfa, d->drop_uri_actions, d->drop_launch_actions, d->drop_submit_actions,
                         d->drop_remote_gotos, d->drop_embedded_gotos, d->drop_multimedia, d->rasterize };
    for (GtkWidget *c : all) g_signal_connect(c, "toggled", G_CALLBACK(on_any_toggled), d);
    g_signal_connect(d->image_preset, "notify::selected", G_CALLBACK(on_raster_preset_changed), d);
    g_signal_connect(d->raster_preset, "notify::selected", G_CALLBACK(on_raster_preset_changed), d);
    sync_raster(d);

    d->preset_note = preset_note;
    for (GtkWidget *b : d->preset) g_signal_connect(b, "toggled", G_CALLBACK(on_preset_toggled), d);
    sync_presets(d);

    gboolean dirty = tab_has_unsaved_changes(tab);
    if (dirty) note(box, _("Save or discard the changes to this document first."));

    char *sig_text = sig_rewrite_warning_text(sig_rewrite_count(tab->signed_count, tab->sigs.count));
    if (sig_text) note(box, sig_text);
    g_free(sig_text);

    gtk_box_append(GTK_BOX(box), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_halign(buttons, GTK_ALIGN_END);
    gtk_widget_set_margin_top(buttons, 4);
    GtkWidget *cancel = gtk_button_new_with_label(_("Cancel"));
    g_signal_connect(cancel, "clicked", G_CALLBACK(on_cancel_clicked), d);

    GtkWidget *replace = gtk_button_new_with_label(_("Replace Original"));
    gtk_widget_set_sensitive(replace, !dirty);
    g_signal_connect(replace, "clicked", G_CALLBACK(on_replace_clicked), d);
    GtkWidget *copy = gtk_button_new_with_label(_("Save Copy..."));
    gtk_widget_add_css_class(copy, "suggested-action");
    gtk_widget_set_sensitive(copy, !dirty);
    g_signal_connect(copy, "clicked", G_CALLBACK(on_copy_clicked), d);
    gtk_box_append(GTK_BOX(buttons), cancel);
    gtk_box_append(GTK_BOX(buttons), replace);
    gtk_box_append(GTK_BOX(buttons), copy);
    gtk_box_append(GTK_BOX(box), buttons);

    gtk_window_present(GTK_WINDOW(win));
}
