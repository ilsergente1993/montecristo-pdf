#include "protect_bar.h"

#include <glib/gi18n.h>

#include <cstring>
#include <ctime>

#include <zxcvbn.h>

#include "../app/app_state.h"
#include "../app/app_bridge.h"
#include "../app/app_persistence.h"
#include "../core/tab_full.h"
#include "../core/job.h"
#include "../core/document_format.h"
#include "../core/sig_display.h"
#include "../core/sig_rewrite_warning.h"
#include "../worker/eu_trust_list.h"
#include "../model/tab_layout.h"
#include "../model/save_target_policy.h"
#include "../ui/icon_assets.h"
#include "../ui/menu_widgets.h"
#include "../ui/toolbar_bars.h"
#include "../ui/theme.h"
#include "../view/undercover_bin.h"

#ifdef ENABLE_HARDENING
#define LOG_UI(...) ((void)0)
#else
#define LOG_UI(...) app_log("UI", __VA_ARGS__)
#endif

#define PASSWORD_BITS_MAX 128.0

static const char *sig_short_text(SigDisplay d) {
    switch (d) {
        case SIG_DISPLAY_TRUSTED:       return _("Signed, trusted");
        case SIG_DISPLAY_UNTRUSTED:     return _("Signed, not trusted");
        case SIG_DISPLAY_UNVERIFIABLE:  return _("Signature not verifiable");
        case SIG_DISPLAY_CHANGED_AFTER: return _("Signed, changed afterwards");
        case SIG_DISPLAY_ALTERED:       return _("Signature altered");
    }
    return "";
}

static const char *sig_long_text(SigDisplay d) {
    switch (d) {
        case SIG_DISPLAY_TRUSTED:       return _("Intact, signed by a trusted signer");
        case SIG_DISPLAY_UNTRUSTED:     return _("Intact, but the signer is not trusted");
        case SIG_DISPLAY_UNVERIFIABLE:  return _("Could not be verified");
        case SIG_DISPLAY_CHANGED_AFTER: return _("Intact, but the document was changed after signing");
        case SIG_DISPLAY_ALTERED:       return _("The signed content was altered");
    }
    return "";
}

static const char *sig_trust_reason(SigTrust t, int64_t proven_time) {
    if (t == SIG_TRUST_REVOKED && proven_time > 0)
        return _("The certificate was revoked before the date the signature is proven to exist.");
    switch (t) {
        case SIG_TRUST_TRUSTED:         return NULL;
        case SIG_TRUST_SELF_SIGNED:     return _("Self-signed certificate.");
        case SIG_TRUST_UNKNOWN_ISSUER:  return _("The certificate's issuer is not among the trusted certificates.");
        case SIG_TRUST_OUT_OF_VALIDITY: return _("The certificate has expired, and no valid timestamp proves the signature was made before.");
        case SIG_TRUST_NO_CERTIFICATE:  return _("The signature contains no certificate.");
        case SIG_TRUST_ERROR:           return _("The certificate could not be checked.");
        case SIG_TRUST_REVOKED:         return _("The certificate was revoked, and no timestamp proves the signature was made before.");
        case SIG_TRUST_NOT_FOR_SIGNING: return _("The certificate is not meant for signing.");
    }
    return NULL;
}

struct ProtectBar {
    App *app;
    GtkWidget *bar;
    GtkWidget *set_password_btn;
    GtkWidget *change_password_btn;
    GtkWidget *remove_password_btn;
    GtkWidget *undercover_btn;
    bool syncing_undercover = false;
    GtkWidget *status_label;

    GtkWidget *sig_menu_btn;
    GtkWidget *sig_sep;
    GtkWidget *sig_summary_icon;
    GtkWidget *sig_summary_label;
    GtkWidget *sig_list;
#ifdef PDFVIEWER_WITH_NETWORK

    GtkWidget *sig_online_btn;
#endif

    Tab *sig_built_tab = nullptr;
    const SigInfo *sig_built_sigs = nullptr;
    int sig_built_count = 0;
#ifdef PDFVIEWER_WITH_NETWORK
    bool sig_built_online = false;
#endif

    explicit ProtectBar(App *app_);

    void toggleVisible() {
        toolbar_bars_toggle(app, TOOLBAR_BAR_PROTECT);
    }

    void sync() {
        Tab *tab = app_active_tab(app);
        gboolean can_protect = tab && tab_can_protect(tab);
        gboolean encrypted = can_protect && tab_is_encrypted(tab);

        gtk_widget_set_visible(set_password_btn, !encrypted);
        gtk_widget_set_visible(change_password_btn, encrypted);
        gtk_widget_set_visible(remove_password_btn, encrypted);
        gtk_widget_set_sensitive(set_password_btn, can_protect && !encrypted);
        gtk_widget_set_sensitive(change_password_btn, can_protect && encrypted);
        gtk_widget_set_sensitive(remove_password_btn, can_protect && encrypted);

        syncing_undercover = true;
        gtk_widget_set_sensitive(undercover_btn, tab && tab->doc_loaded);
        gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(undercover_btn), tab && tab->cover.active);
        syncing_undercover = false;

        gtk_label_set_text(GTK_LABEL(status_label),
            encrypted ? _("Document protected by password") : "");
        gtk_widget_set_visible(status_label, encrypted);

        syncSignatures(tab);
    }

    void syncSignatures(Tab *tab) {
        bool has = tab && tab->sigs.list && tab->sigs.count > 0;
        gtk_widget_set_visible(sig_menu_btn, has);
        gtk_widget_set_visible(sig_sep, has);
#ifdef PDFVIEWER_WITH_NETWORK
        syncOnlineButton(tab, has);
#endif
        if (!has) {
            sig_built_tab = NULL; sig_built_sigs = NULL; sig_built_count = 0;
            return;
        }
        bool same = sig_built_tab == tab && sig_built_sigs == tab->sigs.list && sig_built_count == tab->sigs.count;
#ifdef PDFVIEWER_WITH_NETWORK
        same = same && sig_built_online == (bool)app->sig_online_enabled;
#endif
        if (same)
            return;

        SigDisplay worst = sig_display_worst(tab->sigs.list, tab->sigs.count);

        char icon_name[64];
        snprintf(icon_name, sizeof(icon_name), "%s-symbolic", sig_display_icon(worst));
        gtk_image_set_from_icon_name(GTK_IMAGE(sig_summary_icon), icon_name);
        const SigDisplay all[] = { SIG_DISPLAY_TRUSTED, SIG_DISPLAY_UNTRUSTED, SIG_DISPLAY_UNVERIFIABLE,
                                   SIG_DISPLAY_CHANGED_AFTER, SIG_DISPLAY_ALTERED };
        for (SigDisplay d : all) gtk_widget_remove_css_class(sig_summary_icon, sig_display_css_class(d));
        gtk_widget_add_css_class(sig_summary_icon, sig_display_css_class(worst));

        char text[200];
        if (tab->sigs.count == 1)
            g_strlcpy(text, sig_short_text(worst), sizeof(text));
        else
            snprintf(text, sizeof(text), _("%d signatures - %s"), tab->sigs.count, sig_short_text(worst));
        gtk_label_set_text(GTK_LABEL(sig_summary_label), text);

        buildSigList(tab);
        sig_built_tab = tab;
        sig_built_sigs = tab->sigs.list;
        sig_built_count = tab->sigs.count;
#ifdef PDFVIEWER_WITH_NETWORK
        sig_built_online = app->sig_online_enabled;
#endif
    }

#ifdef PDFVIEWER_WITH_NETWORK

    static bool sigNeedsOnline(const SigInfo *s) {
        return s->trust == SIG_TRUST_TRUSTED && s->revocation == SIG_REVOCATION_UNKNOWN &&
               (!s->online_checked || s->online_failed);
    }

    void syncOnlineButton(Tab *tab, bool has) {
        bool needs = false;
        for (int i = 0; has && i < tab->sigs.count && !needs; i++)
            needs = sigNeedsOnline(&tab->sigs.list[i]);
        bool show = has && needs && app->sig_online_enabled;
        gtk_widget_set_visible(sig_online_btn, show);
        if (!show) return;
        gtk_widget_set_sensitive(sig_online_btn, !tab->sigs.online_pending);
        gtk_button_set_label(GTK_BUTTON(sig_online_btn),
                             tab->sigs.online_pending ? _("Checking online...") : _("Check online"));
    }

    void onCheckOnlineClicked() {
        Tab *tab = app_active_tab(app);
        if (!tab || !tab->doc_loaded || !app->sig_online_enabled || tab->sigs.online_pending) return;
        LOG_UI("user interaction: check signatures online, doc=%d", tab->doc_id);
        tab->sigs.online_pending = TRUE;
        Job *job = g_new0(Job, 1);
        job->type = JOB_VERIFY_SIGNATURES;
        job->doc_id = tab->doc_id;
        job->trust_dir = app_trusted_roots_dir();
        job->sig_online = TRUE;
        app->pushJob(job);
        syncOnlineButton(tab, true);
    }
    static void sOnCheckOnlineClicked(GtkButton *, gpointer user_data) {
        static_cast<ProtectBar *>(user_data)->onCheckOnlineClicked();
    }
#endif

    void buildSigList(Tab *tab) {

        for (GtkWidget *c = gtk_widget_get_first_child(sig_list); c; c = gtk_widget_get_first_child(sig_list))
            gtk_box_remove(GTK_BOX(sig_list), c);

        for (int i = 0; i < tab->sigs.count; i++) {
            if (i > 0) gtk_box_append(GTK_BOX(sig_list), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));
            gtk_box_append(GTK_BOX(sig_list), buildSigRow(tab, i));
        }

        gtk_box_append(GTK_BOX(sig_list), gtk_separator_new(GTK_ORIENTATION_HORIZONTAL));

#ifdef PDFVIEWER_WITH_NETWORK
        const char *note_text = app->sig_online_enabled
            ? _("Revocation is checked with the evidence the document carries and, where it is missing, online "
                "with the certificate authority. Without a timestamp, signing dates are declared by the signer.")
            : _("Online checking is off in Settings: revocation is checked only with the evidence the document "
                "carries. Without a timestamp, signing dates are declared by the signer.");
#else
        const char *note_text = _("The app never goes online: revocation is checked only with the evidence "
                                  "the document carries. Without a timestamp, signing dates are declared "
                                  "by the signer.");
#endif
        GtkWidget *note = gtk_label_new(note_text);
        gtk_label_set_wrap(GTK_LABEL(note), TRUE);
        gtk_label_set_xalign(GTK_LABEL(note), 0.0f);
        gtk_label_set_max_width_chars(GTK_LABEL(note), 52);
        gtk_widget_add_css_class(note, "dim-label");
        gtk_box_append(GTK_BOX(sig_list), note);

        EuTrustListInfo eu;
        if (eu_trust_list_info(&eu)) {
            GDateTime *gdt = g_date_time_new_from_unix_local(eu.generated);
            char *when = gdt ? g_date_time_format(gdt, "%x") : g_strdup("?");
            if (gdt) g_date_time_unref(gdt);
            char text[600];
            snprintf(text, sizeof(text), _("EU trusted list built into this version: %s."), when);
            g_free(when);
            int age = eu_trust_list_age_days((int64_t)time(NULL));
            if (age >= EU_TRUST_LIST_STALE_DAYS) {
                size_t used = strlen(text);
                snprintf(text + used, sizeof(text) - used, " %s",
                         _("It is more than six months old, so recent changes to the national lists are not "
                           "reflected. Install a newer version of the app."));
            }
            GtkWidget *eu_note = gtk_label_new(text);
            gtk_label_set_wrap(GTK_LABEL(eu_note), TRUE);
            gtk_label_set_xalign(GTK_LABEL(eu_note), 0.0f);
            gtk_label_set_max_width_chars(GTK_LABEL(eu_note), 52);
            gtk_widget_add_css_class(eu_note, "dim-label");
            gtk_box_append(GTK_BOX(sig_list), eu_note);
        }

        GtkWidget *roots_btn = gtk_button_new_with_label(_("Open the trusted certificates folder"));
        gtk_widget_set_halign(roots_btn, GTK_ALIGN_START);
        gtk_widget_set_tooltip_text(roots_btn,
            _("Certificates in this folder (.pem, .crt, .cer) are trusted in addition to the built-in EU list"));
        g_signal_connect(roots_btn, "clicked", G_CALLBACK(sOnOpenRootsFolderClicked), this);
        gtk_box_append(GTK_BOX(sig_list), roots_btn);
    }

    GtkWidget *buildSigRow(Tab *tab, int index) {
        const SigInfo *s = &tab->sigs.list[index];
        SigDisplay d = sig_display_of(s);

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
        GtkWidget *icon = icon_asset_image_sized(sig_display_icon(d), 24);
        gtk_widget_add_css_class(icon, sig_display_css_class(d));
        gtk_widget_set_valign(icon, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(row), icon);

        GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
        gtk_widget_set_hexpand(col, TRUE);

        const char *who = s->signer_cn[0] ? s->signer_cn : (s->field_name[0] ? s->field_name : _("Unknown signer"));
        GtkWidget *title = gtk_label_new(who);
        gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(title), TRUE);
        gtk_widget_add_css_class(title, "heading");
        gtk_box_append(GTK_BOX(col), title);

        if (s->signer_org[0] || s->signer_country[0]) {
            char org[600];
            snprintf(org, sizeof(org), "%s%s%s", s->signer_org,
                     (s->signer_org[0] && s->signer_country[0]) ? " - " : "", s->signer_country);
            appendSigLine(col, org, TRUE);
        }

        appendSigLine(col, sig_long_text(d), FALSE);

        const char *reason = (d == SIG_DISPLAY_UNTRUSTED || d == SIG_DISPLAY_CHANGED_AFTER) ? sig_trust_reason(s->trust, s->proven_time) : NULL;
        if (reason) appendSigLine(col, reason, TRUE);

        if (s->trust == SIG_TRUST_TRUSTED && s->anchor_origin == SIG_ANCHOR_EU_LIST)
            appendSigLine(col, _("The certificate authority is on the EU trusted list built into this app."), TRUE);

        appendChangesLines(col, s, d);

        if (s->proven_time > 0) {
            char *when = format_local_time(s->proven_time);
            char line[400];
            if (s->tsa_name[0])
                snprintf(line, sizeof(line), _("Signed no later than %s (proven by a timestamp from %s)"), when, s->tsa_name);
            else
                snprintf(line, sizeof(line), _("Signed no later than %s (proven by a document timestamp)"), when);
            appendSigLine(col, line, TRUE);
            g_free(when);
            if (s->trusted_at_proven_time)
                appendSigLine(col, _("The certificate has expired since, but was valid at that date."), TRUE);
        } else if (s->signing_time > 0) {
            char *when = format_local_time(s->signing_time);
            char line[300];
            snprintf(line, sizeof(line), _("Signed on %s (date declared by the signer, not proven)"), when);
            appendSigLine(col, line, TRUE);
            g_free(when);
        }

        if (s->revocation == SIG_REVOCATION_GOOD && s->revocation_source == SIG_REVSRC_ONLINE) {
            char line[300];
            snprintf(line, sizeof(line), _("Not revoked, according to the certificate authority (%s), checked online."),
                     s->revocation_responder);
            appendSigLine(col, line, TRUE);
        } else if (s->revocation == SIG_REVOCATION_GOOD) {
            appendSigLine(col, _("Not revoked, according to the evidence included in the document."), TRUE);
        } else if (s->revocation == SIG_REVOCATION_REVOKED_AFTER_PROOF) {
            char *when = format_local_time(s->revoked_at);
            char line[300];
            snprintf(line, sizeof(line), _("The certificate was revoked on %s, after the proven signing date."), when);
            appendSigLine(col, line, TRUE);
            g_free(when);
        } else if (s->revocation == SIG_REVOCATION_REVOKED) {
            char *when = format_local_time(s->revoked_at);
            char line[300];
            snprintf(line, sizeof(line), _("The certificate was revoked on %s."), when);
            appendSigLine(col, line, TRUE);
            g_free(when);
        } else if (s->trust == SIG_TRUST_TRUSTED && s->online_failed) {
            appendSigLine(col, _("Revocation not checked: the document carries no revocation evidence, and the "
                                 "certificate authority gave no usable answer online."), TRUE);
        } else if (s->trust == SIG_TRUST_TRUSTED) {
            appendSigLine(col, _("Revocation not checked: the document carries no revocation evidence."), TRUE);
        }
        if ((s->revocation == SIG_REVOCATION_REVOKED || s->revocation == SIG_REVOCATION_REVOKED_AFTER_PROOF) &&
            s->revocation_source == SIG_REVSRC_ONLINE) {
            char line[300];
            snprintf(line, sizeof(line), _("Revocation checked online with the certificate authority (%s)."),
                     s->revocation_responder);
            appendSigLine(col, line, TRUE);
        }

        gtk_box_append(GTK_BOX(row), col);

        if (s->page_no >= 0 && s->visible) {
            GtkWidget *show = gtk_button_new_with_label(_("Show on page"));
            gtk_widget_set_valign(show, GTK_ALIGN_START);
            ShowReq *req = g_new0(ShowReq, 1);
            req->bar = this;
            req->index = index;
            g_signal_connect_data(show, "clicked", G_CALLBACK(sOnShowOnPageClicked), req,
                                  (GClosureNotify)g_free_closure, (GConnectFlags)0);
            gtk_box_append(GTK_BOX(row), show);
        } else if (s->page_no >= 0) {
            appendSigLine(col, _("Invisible signature"), TRUE);
        }
        return row;
    }

    static void g_free_closure(gpointer data, GClosure *) { g_free(data); }

    static char *format_local_time(int64_t unix_time) {
        GDateTime *dt = g_date_time_new_from_unix_local(unix_time);
        char *s = dt ? g_date_time_format(dt, "%x %H:%M") : NULL;
        if (dt) g_date_time_unref(dt);
        return s ? s : g_strdup("?");
    }

    static void appendChangesLines(GtkWidget *col, const SigInfo *s, SigDisplay d) {
        if (d == SIG_DISPLAY_ALTERED || d == SIG_DISPLAY_UNVERIFIABLE) return;
        if (s->changes_forbidden) {
            char line[400];
            snprintf(line, sizeof(line), _("Changed after signing in a way the signature does not allow: %s."),
                     s->change_detail);
            appendSigLine(col, line, TRUE);
            return;
        }
        if (s->changed_after && !s->changes_analyzed) {
            appendSigLine(col, _("Content was added after this signature, and the app could not tell what it is."), TRUE);
            return;
        }
        if (s->annotations_after > 0)
            appendSigLine(col, _("Annotations were added or changed after signing. They are allowed, but they can "
                                 "cover the signed text: check them."), TRUE);
        if (s->changes_count > s->annotations_after)
            appendSigLine(col, _("Other allowed additions after signing (another signature, a filled-in form, "
                                 "revocation evidence)."), TRUE);
        if (s->changes_count == 0 && s->trailing_data)
            appendSigLine(col, _("Data was appended to the file after signing, with no effect on the content."), TRUE);
    }

    static void appendSigLine(GtkWidget *col, const char *text, gboolean dim) {
        GtkWidget *l = gtk_label_new(text);
        gtk_label_set_xalign(GTK_LABEL(l), 0.0f);
        gtk_label_set_wrap(GTK_LABEL(l), TRUE);
        gtk_label_set_max_width_chars(GTK_LABEL(l), 46);
        if (dim) gtk_widget_add_css_class(l, "dim-label");
        gtk_box_append(GTK_BOX(col), l);
    }

    void onShowOnPage(int index) {
        Tab *tab = app_active_tab(app);
        if (!tab || !tab->sigs.list || index < 0 || index >= tab->sigs.count) return;
        const SigInfo *s = &tab->sigs.list[index];
        tab->sigs.focus = index;

        double rx0, ry0, rx1, ry1;
        const PageInfo *pg = &tab->pages[s->page_no];
        rotate_page_rect(tab->rotation, pg->w_pt, pg->h_pt, s->x0, s->y0, s->x1, s->y1, &rx0, &ry0, &rx1, &ry1);
        tab->gotoPageY(s->page_no, ry0 > 60.0 ? ry0 - 60.0 : 0.0);
        gtk_widget_queue_draw(tab->ui.drawing_area);
        gtk_popover_popdown(GTK_POPOVER(gtk_menu_button_get_popover(GTK_MENU_BUTTON(sig_menu_btn))));
    }

    void onOpenRootsFolderClicked() {
        char *dir = app_trusted_roots_dir();
        g_mkdir_with_parents(dir, 0700);
        GFile *f = g_file_new_for_path(dir);
        char *uri = g_file_get_uri(f);
        LOG_UI("user interaction: open trusted certificates folder %s", dir);
        GtkUriLauncher *launcher = gtk_uri_launcher_new(uri);
        gtk_uri_launcher_launch(launcher, GTK_WINDOW(app_main_window(app)), NULL, NULL, NULL);
        g_object_unref(launcher);
        g_free(uri);
        g_object_unref(f);
        g_free(dir);
    }

    struct ShowReq { ProtectBar *bar; int index; };
    static void sOnShowOnPageClicked(GtkButton *, gpointer user_data) {
        ShowReq *r = static_cast<ShowReq *>(user_data);
        r->bar->onShowOnPage(r->index);
    }
    static void sOnOpenRootsFolderClicked(GtkButton *, gpointer user_data) {
        static_cast<ProtectBar *>(user_data)->onOpenRootsFolderClicked();
    }

    gboolean hasUnsavedChanges(Tab *tab) {
        return tab->annots.dirty || tab->forms.dirty;
    }

    void warnUnsavedChanges() {
        GtkAlertDialog *dialog = gtk_alert_dialog_new(
            _("There are unsaved annotations or form fields."));
        gtk_alert_dialog_set_detail(dialog,
            _("Save your changes (the \"Save\" button or Ctrl+S) before changing the document's protection - "
            "otherwise the protected file won't contain them."));
        gtk_alert_dialog_show(dialog, GTK_WINDOW(app_main_window(app)));
        g_object_unref(dialog);
    }

    void startPasswordFlow(gboolean is_change) {
        Tab *tab = app_active_tab(app);
        if (!tab || !tab_can_protect(tab)) return;
        if (hasUnsavedChanges(tab)) { warnUnsavedChanges(); return; }

        GtkWidget *win = gtk_window_new();
        gtk_window_set_title(GTK_WINDOW(win), is_change ? _("Change password") : _("Set password"));
        gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(app_main_window(app)));
        gtk_window_set_modal(GTK_WINDOW(win), TRUE);
        gtk_window_set_resizable(GTK_WINDOW(win), FALSE);
        ui_dialog_window_setup(GTK_WINDOW(win), FALSE);
        g_object_set_data(G_OBJECT(win), "pb-app", app);
        g_object_set_data(G_OBJECT(win), "pb-doc-id", GINT_TO_POINTER(tab_doc_id(tab)));
        g_object_set_data(G_OBJECT(win), "pb-is-change", GINT_TO_POINTER(is_change));

        g_object_set_data_full(G_OBJECT(win), "pb-user-dict", buildUserDict(tab->path),
                               (GDestroyNotify)g_strfreev);

        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
        gtk_widget_set_margin_start(box, 16);
        gtk_widget_set_margin_end(box, 16);
        gtk_widget_set_margin_top(box, 16);
        gtk_widget_set_margin_bottom(box, 16);
        gtk_widget_set_size_request(box, 300, -1);

        GtkWidget *label = gtk_label_new(is_change
            ? _("New password:")
            : _("Document password:"));
        gtk_label_set_xalign(GTK_LABEL(label), 0.0f);
        gtk_box_append(GTK_BOX(box), label);

        GtkWidget *entry = gtk_password_entry_new();
        gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(entry), TRUE);
        gtk_box_append(GTK_BOX(box), entry);
        g_object_set_data(G_OBJECT(win), "pb-entry", entry);

        GtkWidget *strength_bar = gtk_level_bar_new_for_interval(0.0, PASSWORD_BITS_MAX);
        gtk_level_bar_set_mode(GTK_LEVEL_BAR(strength_bar), GTK_LEVEL_BAR_MODE_CONTINUOUS);

        gtk_level_bar_add_offset_value(GTK_LEVEL_BAR(strength_bar), GTK_LEVEL_BAR_OFFSET_LOW, 35.999);
        gtk_level_bar_add_offset_value(GTK_LEVEL_BAR(strength_bar), GTK_LEVEL_BAR_OFFSET_HIGH, 59.999);
        gtk_level_bar_add_offset_value(GTK_LEVEL_BAR(strength_bar), GTK_LEVEL_BAR_OFFSET_FULL, PASSWORD_BITS_MAX);
        gtk_box_append(GTK_BOX(box), strength_bar);
        g_object_set_data(G_OBJECT(win), "pb-strength-bar", strength_bar);

        GtkWidget *strength_label = gtk_label_new("");
        gtk_label_set_xalign(GTK_LABEL(strength_label), 0.0f);
        gtk_widget_add_css_class(strength_label, "dim-label");
        gtk_box_append(GTK_BOX(box), strength_label);
        g_object_set_data(G_OBJECT(win), "pb-strength-label", strength_label);

        g_signal_connect(entry, "changed", G_CALLBACK(sOnPasswordChanged), win);

        sOnPasswordChanged(GTK_EDITABLE(entry), win);

        GtkWidget *confirm_label = gtk_label_new(_("Confirm password:"));
        gtk_label_set_xalign(GTK_LABEL(confirm_label), 0.0f);
        gtk_box_append(GTK_BOX(box), confirm_label);

        GtkWidget *confirm_entry = gtk_password_entry_new();
        gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(confirm_entry), TRUE);
        gtk_box_append(GTK_BOX(box), confirm_entry);
        g_object_set_data(G_OBJECT(win), "pb-confirm-entry", confirm_entry);

        GtkWidget *err_label = gtk_label_new("");
        gtk_label_set_xalign(GTK_LABEL(err_label), 0.0f);
        gtk_widget_add_css_class(err_label, "error-text");
        gtk_box_append(GTK_BOX(box), err_label);
        g_object_set_data(G_OBJECT(win), "pb-err-label", err_label);

        GtkWidget *btn_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_set_halign(btn_box, GTK_ALIGN_END);
        GtkWidget *cancel_btn = gtk_button_new_with_label(_("Cancel"));
        GtkWidget *ok_btn = gtk_button_new_with_label(_("Continue"));
        gtk_widget_add_css_class(ok_btn, "suggested-action");
        gtk_box_append(GTK_BOX(btn_box), cancel_btn);
        gtk_box_append(GTK_BOX(btn_box), ok_btn);
        gtk_box_append(GTK_BOX(box), btn_box);

        gtk_window_set_child(GTK_WINDOW(win), box);

        g_signal_connect(cancel_btn, "clicked", G_CALLBACK(sOnPasswordDialogCancel), win);
        g_signal_connect(ok_btn, "clicked", G_CALLBACK(sOnPasswordDialogSubmit), win);
        g_signal_connect(confirm_entry, "activate", G_CALLBACK(sOnPasswordDialogSubmit), win);

        gtk_window_present(GTK_WINDOW(win));
        gtk_widget_grab_focus(entry);
    }

    static double passwordEntropyBits(const char *pwd, const char **user_dict) {
        if (!pwd || !pwd[0]) return 0.0;
        return ZxcvbnMatch(pwd, user_dict, NULL);
    }

    static char **buildUserDict(const char *path) {
        GPtrArray *words = g_ptr_array_new();
        if (path) {
            char *base = g_path_get_basename(path);
            char *dot = strrchr(base, '.');
            if (dot && dot != base) *dot = '\0';
            char **parts = g_strsplit_set(base, " -_.,()[]", -1);
            for (char **p = parts; *p; p++) {
                if (g_utf8_strlen(*p, -1) >= 3) g_ptr_array_add(words, g_strdup(*p));
            }
            g_strfreev(parts);
            g_free(base);
        }
        g_ptr_array_add(words, NULL);
        return (char **)g_ptr_array_free(words, FALSE);
    }

    static const char *passwordStrengthLabel(double bits) {
        if (bits < 28.0) return _("very weak");
        if (bits < 36.0) return _("weak");
        if (bits < 60.0) return _("fair");
        if (bits < 128.0) return _("strong");
        return _("very strong");
    }

    static void sOnPasswordChanged(GtkEditable *editable, gpointer user_data) {
        GObject *win = G_OBJECT(user_data);
        GtkWidget *strength_bar = GTK_WIDGET(g_object_get_data(win, "pb-strength-bar"));
        GtkWidget *strength_label = GTK_WIDGET(g_object_get_data(win, "pb-strength-label"));

        const char **user_dict = (const char **)g_object_get_data(win, "pb-user-dict");

        double bits = passwordEntropyBits(gtk_editable_get_text(editable), user_dict);

        gtk_level_bar_set_value(GTK_LEVEL_BAR(strength_bar), MIN(bits, PASSWORD_BITS_MAX));

        char text[96];
        if (bits <= 0.0) {
            snprintf(text, sizeof(text), "%s", _("Strength: 0 bits"));
        } else {
            snprintf(text, sizeof(text), _("Strength: %.0f bits (%s)"), bits, passwordStrengthLabel(bits));
        }
        gtk_label_set_text(GTK_LABEL(strength_label), text);
    }

    static void sOnPasswordDialogCancel(GtkButton *, gpointer user_data) {
        gtk_window_destroy(GTK_WINDOW(user_data));
    }

    static void sOnPasswordDialogSubmit(GtkWidget *, gpointer user_data) {
        GtkWindow *win = GTK_WINDOW(user_data);
        App *app = (App *)g_object_get_data(G_OBJECT(win), "pb-app");
        int doc_id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(win), "pb-doc-id"));
        GtkWidget *entry = GTK_WIDGET(g_object_get_data(G_OBJECT(win), "pb-entry"));
        GtkWidget *confirm_entry = GTK_WIDGET(g_object_get_data(G_OBJECT(win), "pb-confirm-entry"));
        GtkWidget *err_label = GTK_WIDGET(g_object_get_data(G_OBJECT(win), "pb-err-label"));

        const char *pwd = gtk_editable_get_text(GTK_EDITABLE(entry));
        const char *confirm = gtk_editable_get_text(GTK_EDITABLE(confirm_entry));

        if (!pwd || !pwd[0]) {
            gtk_label_set_text(GTK_LABEL(err_label), _("The password can't be empty."));
            return;
        }
        if (strcmp(pwd, confirm) != 0) {
            gtk_label_set_text(GTK_LABEL(err_label), _("The two passwords don't match."));
            return;
        }

        Tab *tab = app_tab_by_doc_id(app, doc_id);
        if (!tab) { gtk_window_destroy(win); return; }

        gboolean is_change = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(win), "pb-is-change"));
        char *pwd_copy = g_strdup(pwd);
        gtk_window_destroy(win);

        if (is_change) submitInPlace(app, tab, pwd_copy);
        else promptDestinationAndSubmit(app, tab, pwd_copy);
        g_free(pwd_copy);
    }

    static void submitInPlace(App *app, Tab *tab, const char *new_password) {
        if (!tab->path) return;
        LOG_UI("user interaction: Protect document in place, doc=%d (%s)", tab_doc_id(tab),
               (new_password && new_password[0]) ? "change" : "remove");
        Job *job = g_new0(Job, 1);
        job->type = JOB_SET_PASSWORD;
        job->doc_id = tab_doc_id(tab);
        job->path = g_strdup(tab->path);
        job->protect_in_place = TRUE;
        job->new_password = g_strdup(new_password ? new_password : "");
        app->pushJob(job);
    }

    static void sOnRemoveConfirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
        App *app = (App *)user_data;
        int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
        if (choice != 1) return;
        Tab *tab = app_active_tab(app);

        if (!tab || !tab_can_protect(tab) || !tab_is_encrypted(tab)) return;
        if (tab->annots.dirty || tab->forms.dirty) return;
        submitInPlace(app, tab, "");
    }

    static int signaturesInFile(Tab *tab) {
        return tab ? sig_rewrite_count(tab->signed_count, tab->sigs.count) : 0;
    }

    static void sOnChangeSignedConfirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
        ProtectBar *self = static_cast<ProtectBar *>(user_data);
        int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
        if (choice == 1) self->startPasswordFlow(TRUE);
    }

    void onChangePasswordClicked() {
        Tab *tab = app_active_tab(app);
        if (!tab || !tab_can_protect(tab) || !tab_is_encrypted(tab)) return;
        if (hasUnsavedChanges(tab)) { warnUnsavedChanges(); return; }
        char *sig_text = sig_rewrite_warning_text(signaturesInFile(tab));
        if (!sig_text) { startPasswordFlow(TRUE); return; }

        GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Change the password of a signed document?"));
        gtk_alert_dialog_set_detail(dialog, sig_text);
        g_free(sig_text);
        const char *buttons[] = { _("Cancel"), _("Change password"), NULL };
        gtk_alert_dialog_set_buttons(dialog, buttons);
        gtk_alert_dialog_set_cancel_button(dialog, 0);
        gtk_alert_dialog_set_default_button(dialog, 0);
        gtk_alert_dialog_choose(dialog, GTK_WINDOW(app_main_window(app)), NULL, sOnChangeSignedConfirmed, this);
        g_object_unref(dialog);
    }

    void onRemovePasswordClicked() {
        Tab *tab = app_active_tab(app);
        if (!tab || !tab_can_protect(tab) || !tab_is_encrypted(tab)) return;
        if (hasUnsavedChanges(tab)) { warnUnsavedChanges(); return; }

        GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", _("Remove the password from the document?"));
        char *sig_text = sig_rewrite_warning_text(signaturesInFile(tab));
        char *detail = g_strconcat(_("The file will be saved without a password: anyone who has it will be able to open it. "
                                     "This cannot be undone."),
                                   sig_text ? "\n\n" : "", sig_text ? sig_text : "", NULL);
        gtk_alert_dialog_set_detail(dialog, detail);
        g_free(detail);
        g_free(sig_text);
        const char *buttons[] = { _("Cancel"), _("Remove password"), NULL };
        gtk_alert_dialog_set_buttons(dialog, buttons);
        gtk_alert_dialog_set_cancel_button(dialog, 0);
        gtk_alert_dialog_set_default_button(dialog, 0);
        gtk_alert_dialog_choose(dialog, GTK_WINDOW(app_main_window(app)), NULL, sOnRemoveConfirmed, app);
        g_object_unref(dialog);
    }

    static void promptDestinationAndSubmit(App *app, Tab *tab, const char *new_password) {
        gboolean is_removal = !new_password || !new_password[0];
        const char *suffix = is_removal ? _("-unprotected") : _("-protected");
        const char *dialog_title = is_removal ? _("Save unprotected copy as") : _("Save protected copy as");

        char *base = g_path_get_basename(tab->path);
        char *dot = strrchr(base, '.');
        char default_name[512];
        if (dot) {
            char *ext = g_strdup(dot);
            *dot = '\0';
            snprintf(default_name, sizeof(default_name), "%s%s%s", base, suffix, ext);
            g_free(ext);
        } else {
            snprintf(default_name, sizeof(default_name), "%s%s", base, suffix);
        }
        g_free(base);

        GtkFileDialog *dialog = gtk_file_dialog_new();
        gtk_file_dialog_set_title(dialog, dialog_title);
        gtk_file_dialog_set_initial_name(dialog, default_name);
        GFile *current_file = g_file_new_for_path(tab->path);
        GFile *parent_dir = g_file_get_parent(current_file);
        if (parent_dir) gtk_file_dialog_set_initial_folder(dialog, parent_dir);
        g_clear_object(&parent_dir);
        g_object_unref(current_file);

        ProtectSubmitRequest *req = g_new0(ProtectSubmitRequest, 1);
        req->app = app;
        req->doc_id = tab_doc_id(tab);
        req->new_password = g_strdup(new_password);
        gtk_file_dialog_save(dialog, GTK_WINDOW(app_main_window(app)), NULL, sOnDestinationChosen, req);
    }

    struct ProtectSubmitRequest {
        App *app;
        int doc_id;
        char *new_password;
    };

    static void sOnDestinationChosen(GObject *source, GAsyncResult *res, gpointer user_data) {
        ProtectSubmitRequest *req = (ProtectSubmitRequest *)user_data;
        GtkFileDialog *dialog = GTK_FILE_DIALOG(source);
        GFile *file = gtk_file_dialog_save_finish(dialog, res, NULL);
        if (!file) {
            LOG_UI("user interaction: Protect, destination dialog cancelled, doc=%d", req->doc_id);
            g_free(req->new_password);
            g_free(req);
            return;
        }
        char *dest_path = g_file_get_path(file);
        g_object_unref(file);

        Tab *src_tab = req->app->tabByDocId(req->doc_id);
        GPtrArray *others = g_ptr_array_new();
        for (guint i = 0; i < req->app->tabs->len; i++) {
            Tab *t = (Tab *)g_ptr_array_index(req->app->tabs, i);
            if (t != src_tab && t->path) g_ptr_array_add(others, t->path);
        }
        SaveTargetVerdict verdict = save_target_check(dest_path, src_tab ? src_tab->path : NULL,
                                                      (const char *const *)others->pdata, (int)others->len);
        g_ptr_array_free(others, TRUE);
        if (verdict != SAVE_TARGET_OK) {
            req->app->showError(verdict == SAVE_TARGET_NOT_LOCAL
                                    ? _("Protection failed: the destination must be a local file.")
                                    : _("Protection failed: the file is open in Montecristo. Choose another name."));
            g_free(dest_path);
            g_free(req->new_password);
            g_free(req);
            return;
        }

        LOG_UI("user interaction: Protect document, doc=%d -> %s (%s)", req->doc_id, dest_path,
               (req->new_password && req->new_password[0]) ? "set/change" : "remove");
        Job *job = g_new0(Job, 1);
        job->type = JOB_SET_PASSWORD;
        job->doc_id = req->doc_id;
        job->protect_dest_path = g_strdup(dest_path);
        job->new_password = req->new_password;
        req->app->pushJob(job);

        g_free(dest_path);
        g_free(req);
    }

    void onCloseClicked() {
        toolbar_bars_close(app, TOOLBAR_BAR_PROTECT);
    }

    void onUndercoverToggled() {
        if (syncing_undercover) return;
        Tab *tab = app_active_tab(app);
        if (!tab) return;
        protect_bar_set_undercover(app, tab,
            gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(undercover_btn)));
    }

    static void sOnUndercoverToggled(GtkToggleButton *, gpointer user_data) {
        static_cast<ProtectBar *>(user_data)->onUndercoverToggled();
    }
    static void sOnSetPasswordClicked(GtkButton *, gpointer user_data) {
        static_cast<ProtectBar *>(user_data)->startPasswordFlow(FALSE);
    }
    static void sOnChangePasswordClicked(GtkButton *, gpointer user_data) {
        static_cast<ProtectBar *>(user_data)->onChangePasswordClicked();
    }
    static void sOnRemovePasswordClicked(GtkButton *, gpointer user_data) {
        static_cast<ProtectBar *>(user_data)->onRemovePasswordClicked();
    }
    static void sOnCloseClicked(GtkButton *, gpointer user_data) {
        static_cast<ProtectBar *>(user_data)->onCloseClicked();
    }
};

ProtectBar::ProtectBar(App *app_) : app(app_) {
    bar = gtk_action_bar_new();
    gtk_widget_add_css_class(bar, "toolbar-bar");

    set_password_btn = icon_asset_toolbar_bar_button("protect-set-password",
        _("Set password (saves an encrypted copy)"));
    g_signal_connect(set_password_btn, "clicked", G_CALLBACK(sOnSetPasswordClicked), this);

    change_password_btn = icon_asset_toolbar_bar_button("protect-change-password",
        _("Change password"));
    g_signal_connect(change_password_btn, "clicked", G_CALLBACK(sOnChangePasswordClicked), this);

    remove_password_btn = icon_asset_toolbar_bar_button("protect-remove-password",
        _("Remove password"));
    g_signal_connect(remove_password_btn, "clicked", G_CALLBACK(sOnRemovePasswordClicked), this);

    undercover_btn = icon_asset_toolbar_bar_toggle_button("protect-undercover",
        _("Undercover: hides the document except around the pointer (Ctrl+Shift+N)"));

    gtk_widget_set_focus_on_click(undercover_btn, FALSE);
    g_signal_connect(undercover_btn, "toggled", G_CALLBACK(sOnUndercoverToggled), this);

    status_label = gtk_label_new("");
    gtk_widget_add_css_class(status_label, "dim-label");

    GtkWidget *actions_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_append(GTK_BOX(actions_row), set_password_btn);
    gtk_box_append(GTK_BOX(actions_row), change_password_btn);
    gtk_box_append(GTK_BOX(actions_row), remove_password_btn);

    gtk_widget_set_margin_start(status_label, 6);
    gtk_widget_set_margin_end(status_label, 6);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), actions_row);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), status_label);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), undercover_btn);

    sig_sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
    gtk_widget_set_visible(sig_sep, FALSE);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), sig_sep);

    sig_summary_icon = icon_asset_image(sig_display_icon(SIG_DISPLAY_UNVERIFIABLE));
    sig_summary_label = gtk_label_new("");
    GtkWidget *summary = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_append(GTK_BOX(summary), sig_summary_icon);
    gtk_box_append(GTK_BOX(summary), sig_summary_label);
    sig_menu_btn = gtk_menu_button_new();
    gtk_menu_button_set_child(GTK_MENU_BUTTON(sig_menu_btn), summary);
    ui_menu_button_set_flat(sig_menu_btn);
    gtk_widget_set_tooltip_text(sig_menu_btn, _("Digital signatures of this document"));
    gtk_widget_set_visible(sig_menu_btn, FALSE);

    sig_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_top(sig_list, 10);
    gtk_widget_set_margin_bottom(sig_list, 10);
    gtk_widget_set_margin_start(sig_list, 12);
    gtk_widget_set_margin_end(sig_list, 12);
    GtkWidget *sig_popover = gtk_popover_new();
    gtk_popover_set_child(GTK_POPOVER(sig_popover), sig_list);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(sig_menu_btn), sig_popover);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), sig_menu_btn);

#ifdef PDFVIEWER_WITH_NETWORK
    sig_online_btn = gtk_button_new_with_label(_("Check online"));
    gtk_widget_add_css_class(sig_online_btn, "flat");
    gtk_widget_set_tooltip_text(sig_online_btn,
        _("Asks the certificate authorities whether the signers' certificates have been revoked. "
          "They receive your IP address and which certificate is being checked."));
    g_signal_connect(sig_online_btn, "clicked", G_CALLBACK(sOnCheckOnlineClicked), this);
    gtk_widget_set_visible(sig_online_btn, FALSE);
    gtk_action_bar_pack_start(GTK_ACTION_BAR(bar), sig_online_btn);
#endif

    GtkWidget *close_btn = icon_asset_close_button(_("Close the Protect bar"));
    g_signal_connect(close_btn, "clicked", G_CALLBACK(sOnCloseClicked), this);
    gtk_action_bar_pack_end(GTK_ACTION_BAR(bar), close_btn);
}

static void on_window_active_changed(GObject *, GParamSpec *, gpointer user_data) {
    Tab *tab = app_active_tab((App *)user_data);
    if (tab && tab->cover.active) undercover_refresh(tab);
}

GtkWidget *protect_bar_build(App *app) {
    ProtectBar *ctrl = new ProtectBar(app);
    app_set_protect_bar_ctrl(app, ctrl);
    g_signal_connect(app_main_window(app), "notify::is-active", G_CALLBACK(on_window_active_changed), app);
    gtk_widget_set_visible(ctrl->bar, FALSE);
    return ctrl->bar;
}

void protect_bar_close(App *app) {
    toolbar_bars_close(app, TOOLBAR_BAR_PROTECT);
}

void protect_bar_sync(App *app) {
    toolbar_bars_sync(app);
}

void protect_bar_toggle_visible(App *app) {
    toolbar_bars_toggle(app, TOOLBAR_BAR_PROTECT);
}

gboolean protect_bar_is_available(App *app, Tab *tab) {
    (void)app;
    return tab_can_protect(tab);
}

void protect_bar_sync_widgets(App *app) {
    ProtectBar *ctrl = app_get_protect_bar_ctrl(app);
    if (ctrl) ctrl->sync();
}

void protect_bar_on_opened(App *app) {
    Tab *tab = app_active_tab(app);
    if (tab && tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
}

void protect_bar_on_closed(App *app) {
    Tab *tab = app_active_tab(app);
    if (!tab) return;
    tab->sigs.focus = -1;
    if (tab->ui.drawing_area) gtk_widget_queue_draw(tab->ui.drawing_area);
}

void protect_bar_set_undercover(App *app, Tab *tab, gboolean on) {
    if (!tab || tab->cover.active == on) return;
    LOG_UI("user interaction: undercover %s", on ? "on" : "off");
    tab->cover.active = on;
    if (on) protect_bar_show_undercover_hint(tab);
    else if (tab->cover.hint) gtk_widget_set_visible(tab->cover.hint, FALSE);
    undercover_refresh(tab);
    toolbar_bars_sync(app);
}

static gboolean undercover_hint_expired(gpointer user_data) {
    Tab *tab = (Tab *)user_data;
    tab->cover.hint_timer = 0;
    if (tab->cover.hint) gtk_widget_set_visible(tab->cover.hint, FALSE);
    return G_SOURCE_REMOVE;
}

void protect_bar_show_undercover_hint(Tab *tab) {
    if (!tab || !tab->cover.hint) return;
    gtk_widget_set_visible(tab->cover.hint, TRUE);
    if (tab->cover.hint_timer) g_source_remove(tab->cover.hint_timer);
    tab->cover.hint_timer = g_timeout_add_seconds(6, undercover_hint_expired, tab);
}

void protect_bar_toggle_undercover_shape(Tab *tab) {
    if (!tab || !tab->cover.active) return;
    tab->cover.band = !tab->cover.band;
    undercover_refresh(tab);
}

void on_protect_bar_toggle_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    protect_bar_toggle_visible((App *)user_data);
}

void protect_bar_notify_result(App *app, int doc_id, gboolean is_removal, gboolean in_place,
                                const char *dest_path, const char *error) {
    (void)doc_id;
    if (error) {
        char msg[512];
        snprintf(msg, sizeof(msg), _("Unable to protect the document: %s"), error);
        app->showError(msg);
        return;
    }
    if (in_place) {

        GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", is_removal ? _("Password removed") : _("Password changed"));
        gtk_alert_dialog_set_detail(dialog, is_removal
            ? _("The document no longer has a password.")
            : _("The document is now protected by the new password."));
        gtk_alert_dialog_show(dialog, GTK_WINDOW(app_main_window(app)));
        g_object_unref(dialog);
        return;
    }
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", is_removal ? _("Protection removed") : _("Password set"));
    char detail[600];
    snprintf(detail, sizeof(detail), _("Copy written to:\n%s"), dest_path ? dest_path : "?");
    gtk_alert_dialog_set_detail(dialog, detail);
    gtk_alert_dialog_show(dialog, GTK_WINDOW(app_main_window(app)));
    g_object_unref(dialog);
}

ProtectBar *app_get_protect_bar_ctrl(App *app) { return app->protect_bar_ctrl; }
void app_set_protect_bar_ctrl(App *app, ProtectBar *ctrl) { app->protect_bar_ctrl = ctrl; }
gboolean tab_can_protect(Tab *tab) {
    return tab && tab->doc_loaded && tab->format == DOC_FORMAT_PDF;
}
gboolean tab_is_encrypted(Tab *tab) { return tab && tab->is_encrypted; }
