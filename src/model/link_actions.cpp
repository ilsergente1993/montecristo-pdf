#include "link_actions.h"

#include <glib/gi18n.h>
#include <gtk/gtk.h>
#include <string.h>

#include "../core/build_variant.h"
#include "../core/tab_full.h"
#include "../core/app_log.h"
#include "../core/job.h"
#include "../app/app_state.h"
#include "../app/document_open.h"
#include "tab_hover.h"
#include "link_policy.h"

extern "C" {

const char *link_action_label(LinkActionKind kind) {
    switch (kind) {
        case LINK_ACTION_GOTO:   return _("a jump within this document");
        case LINK_ACTION_NAMED:  return _("a page move");
        case LINK_ACTION_GOTOR:  return _("opening another document");
        case LINK_ACTION_LAUNCH: return _("opening a file");
        case LINK_ACTION_URI:    return _("opening an address");
        case LINK_ACTION_GOTOE:  return _("opening a file embedded in the document");
        case LINK_ACTION_RESETFORM:  return _("clearing the form");
        case LINK_ACTION_SUBMITFORM: return _("sending the form's data over the network");
        case LINK_ACTION_OTHER:  return _("an action this viewer doesn't perform");
        case LINK_ACTION_NONE:   break;
    }
    return _("an unknown action");
}

LinkActionKind link_action_kind_from_url(const char *url) {
    if (!url || !*url) return LINK_ACTION_NONE;
    if (link_policy_is_file_uri(url)) return LINK_ACTION_GOTOR;
    if (*url == '#') return LINK_ACTION_GOTO;
    return strchr(url, ':') ? LINK_ACTION_URI : LINK_ACTION_GOTO;
}

gboolean link_action_is_allowed(App *app, LinkActionKind kind) {
    if (!app) return FALSE;
#ifndef PDFVIEWER_WITH_EXTERNAL_LINKS

    if (kind != LINK_ACTION_GOTO && kind != LINK_ACTION_NAMED) return FALSE;
#endif
    switch (kind) {
        case LINK_ACTION_GOTO:
        case LINK_ACTION_NAMED:  return app->link_allow_internal;
        case LINK_ACTION_GOTOR:  return app->link_allow_remote_goto;
        case LINK_ACTION_LAUNCH: return app->link_allow_launch;
        case LINK_ACTION_URI:    return app->link_allow_uri;

        case LINK_ACTION_GOTOE:
        case LINK_ACTION_RESETFORM:
        case LINK_ACTION_SUBMITFORM:
        case LINK_ACTION_OTHER:
        case LINK_ACTION_NONE:   break;
    }
    return FALSE;
}

}

static char *link_build_target_path(const char *doc_path, const char *spec, gboolean *is_network) {
    *is_network = FALSE;
    if (!spec || !*spec) return NULL;

    char *normalized = g_strdup(spec);
    for (char *c = normalized; *c; c++)
        if (*c == '\\') *c = '/';

    char *absolute = NULL;
    if (g_path_is_absolute(normalized)) {
        absolute = g_strdup(normalized);
    } else if (doc_path) {
        char *dir = g_path_get_dirname(doc_path);
        absolute = g_build_filename(dir, normalized, NULL);
        g_free(dir);
    }
    g_free(normalized);
    if (!absolute) return NULL;

    if (link_policy_path_is_network(absolute)) *is_network = TRUE;

    char *canonical = g_canonicalize_filename(absolute, NULL);
    g_free(absolute);
    if (link_policy_path_is_network(canonical)) *is_network = TRUE;
    return canonical;
}

static gboolean link_target_is_regular_file(const char *canonical) {
    return canonical && g_file_test(canonical, G_FILE_TEST_IS_REGULAR);
}

static Tab *link_find_open_tab(App *app, const char *canonical_path) {
    return app->findTabForPath(canonical_path);
}

typedef struct {
    App *app;
    char *path;
    char *dest_uri;
    gboolean new_window;
    gboolean is_launch;
    gboolean confirmed;
    gboolean absolute;
} LinkOpenRequest;

static void link_open_request_free(LinkOpenRequest *req) {
    if (!req) return;
    g_free(req->path);
    g_free(req->dest_uri);
    g_free(req);
}

static void link_open_target(LinkOpenRequest *req) {
    App *app = req->app;

    Tab *existing = link_find_open_tab(app, req->path);
    if (existing) {
        int idx = app->tabIndex(existing);
        LOG_UI("link: document already open, bringing to front doc=%d (%s)", existing->doc_id, req->path);
        if (idx >= 0 && app->notebook && GTK_IS_NOTEBOOK(app->notebook))
            gtk_notebook_set_current_page(GTK_NOTEBOOK(app->notebook), idx);
        if (req->dest_uri && existing->doc_loaded) {
            Job *job = g_new0(Job, 1);
            job->type = JOB_RESOLVE_DEST;
            job->doc_id = existing->doc_id;
            job->open_dest_uri = g_strdup(req->dest_uri);
            app->pushJob(job);
        } else if (req->dest_uri) {

            LOG_UI("link: tab %d still loading, jump not applied", existing->doc_id);
        }
        return;
    }

    if (req->new_window && app->link_allow_new_window) {
        LOG_UI("link: opening in a separate window %s", req->path);
        if (app_open_in_new_window(app, req->path, req->dest_uri)) return;

    }

    LOG_UI("link: opening in a new tab %s (dest=%s)", req->path, req->dest_uri ? req->dest_uri : "(none)");
    pdfviewer_open_in_new_tab_at(app, req->path, req->dest_uri);
}

static void on_link_open_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    LinkOpenRequest *req = (LinkOpenRequest *)user_data;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    if (choice == 1) {
        LOG_UI("user interaction: confirmed opening linked document %s", req->path);
        link_open_target(req);
    } else {
        LOG_UI("user interaction: declined opening linked document %s", req->path);
    }
    link_open_request_free(req);
}

static void link_ask(App *app, const char *question, LinkOpenRequest *req, GAsyncReadyCallback cb) {
    char *detail = link_policy_display_text(req->path, 400);
    GtkAlertDialog *dialog = gtk_alert_dialog_new("%s", question);
    gtk_alert_dialog_set_detail(dialog, detail);
    const char *buttons[] = { _("Cancel"), _("Open"), NULL };
    gtk_alert_dialog_set_buttons(dialog, buttons);
    gtk_alert_dialog_set_cancel_button(dialog, 0);
    gtk_alert_dialog_set_default_button(dialog, 1);
    gtk_alert_dialog_choose(dialog, GTK_WINDOW(app->window), NULL, cb, req);
    g_object_unref(dialog);
    g_free(detail);
}

static void link_confirm_and_open(App *app, const char *question, LinkOpenRequest *req) {
    if (!app->link_confirm_always) {
        link_open_target(req);
        link_open_request_free(req);
        return;
    }
    link_ask(app, question, req, on_link_open_confirmed);
}

static void link_split_file_uri(const char *url, char **out_path, char **out_dest) {
    *out_path = NULL;
    *out_dest = NULL;
    if (!link_policy_is_file_uri(url)) return;
    const char *body = url + strlen("file:");
    const char *hash = strchr(body, '#');
    char *raw = hash ? g_strndup(body, (gsize)(hash - body)) : g_strdup(body);

    char *decoded = g_uri_unescape_string(raw, NULL);
    *out_path = decoded ? decoded : g_strdup(raw);
    *out_dest = (hash && hash[1]) ? g_strdup(hash) : NULL;
    g_free(raw);
}

static void link_open_checked(LinkOpenRequest *req) {
    App *app = req->app;
    if (!link_target_is_regular_file(req->path)) {
        LOG_UI("link: target is not an existing regular file: %s", req->path);
        if (req->absolute)
            app->showError(_("The file the link points to doesn't exist at the given location"));
        else
            app->showError(_("The file the link points to doesn't exist next to this document"));
        link_open_request_free(req);
        return;
    }

    if (!app_document_path_is_supported(req->path)) {
        if (!app->link_allow_system_handler) {
            LOG_UI("link: unsupported file and system delegation disabled: %s", req->path);
            app->showError(_("The link points to a file this app doesn't open "
                             "(to allow opening it with the system's program: "
                             "Settings > Security)"));
        } else {

            LOG_UI("link: delegating to system handler %s", req->path);
            confirm_and_open_local_file(app, req->path);
        }
        link_open_request_free(req);
        return;
    }

    if (req->confirmed) {
        link_open_target(req);
        link_open_request_free(req);
        return;
    }
    link_confirm_and_open(app, req->is_launch ? _("Open the file this document points to?")
                                              : _("Open the linked document?"),
                          req);
}

static void on_link_network_confirmed(GObject *source, GAsyncResult *res, gpointer user_data) {
    LinkOpenRequest *req = (LinkOpenRequest *)user_data;
    int choice = gtk_alert_dialog_choose_finish(GTK_ALERT_DIALOG(source), res, NULL);
    if (choice == 1) {
        LOG_UI("user interaction: confirmed network path %s", req->path);
        req->confirmed = TRUE;
        link_open_checked(req);
    } else {
        LOG_UI("user interaction: declined network path %s", req->path);
        link_open_request_free(req);
    }
}

static void link_open_file_target(App *app, Tab *tab, LinkInfo *link) {

    char *uri_path = NULL, *uri_dest = NULL;
    if (!link->target_path) link_split_file_uri(link->url, &uri_path, &uri_dest);
    const char *spec = link->target_path ? link->target_path : uri_path;
    const char *dest_uri = link->dest_uri ? link->dest_uri : uri_dest;

    gboolean is_network = FALSE;
    char *path = link_build_target_path(tab->path, spec, &is_network);
    if (!path) {
        LOG_UI("link: %s not resolvable (doc=%d, spec=%s)", link->action_name ? link->action_name : "?",
               tab->doc_id, spec ? spec : "(no file)");
        if (!spec || !*spec)
            app->showError(_("The link doesn't indicate which file to open"));
        else
            app->showError(_("The file the link points to doesn't exist next to this document"));
        g_free(uri_path);
        g_free(uri_dest);
        return;
    }
    g_free(uri_path);

    LinkOpenRequest *req = g_new0(LinkOpenRequest, 1);
    req->app = app;
    req->path = path;
    req->dest_uri = g_strdup(dest_uri);
    req->new_window = link->new_window;
    req->is_launch = link->action == LINK_ACTION_LAUNCH;
    req->absolute = is_network || (spec && (g_path_is_absolute(spec) || spec[0] == '\\'));
    g_free(uri_dest);

    if (is_network) {

        LOG_UI("link: network path, asking for confirmation before touching it: %s", path);
        link_ask(app, _("Open a document from a network location? Your system may send your "
                        "credentials to that computer."),
                 req, on_link_network_confirmed);
        return;
    }
    link_open_checked(req);
}

extern "C" {

void link_follow(App *app, Tab *tab, LinkInfo *link) {
    if (!app || !tab || !link) return;

    if (tab->protected_mode) {
        LOG_UI("link: ignored (Protected Mode), doc=%d", tab->doc_id);
        return;
    }

    LinkActionKind kind = link->action != LINK_ACTION_NONE
                              ? link->action
                              : link_action_kind_from_url(link->url);

    if (!link_action_is_allowed(app, kind)) {
        LOG_UI("link: action %s not allowed (doc=%d)", link->action_name ? link->action_name : "?", tab->doc_id);
        char msg[320];

        if (kind == LINK_ACTION_GOTOE || kind == LINK_ACTION_OTHER || kind == LINK_ACTION_NONE ||
            kind == LINK_ACTION_RESETFORM || kind == LINK_ACTION_SUBMITFORM)
            snprintf(msg, sizeof(msg), _("This link requests %s (%s): not supported"),
                     link_action_label(kind), link->action_name ? link->action_name : "?");
        else
            snprintf(msg, sizeof(msg), _("This link requests %s: not allowed "
                                       "(Settings > Security)"), link_action_label(kind));
        app->showError(msg);
        return;
    }

    switch (kind) {
        case LINK_ACTION_GOTOR:
        case LINK_ACTION_LAUNCH:
            link_open_file_target(app, tab, link);
            return;
        case LINK_ACTION_URI:

            if (link_policy_is_file_uri(link->url)) {
                if (!link_policy_uri_permitted(link->url, link_action_is_allowed(app, LINK_ACTION_URI),
                                               link_action_is_allowed(app, LINK_ACTION_GOTOR))) {
                    LOG_UI("link: /URI file: refused, opening other documents not allowed (doc=%d)", tab->doc_id);
                    char msg[320];
                    snprintf(msg, sizeof(msg), _("This link requests %s: not allowed "
                                               "(Settings > Security)"), link_action_label(LINK_ACTION_GOTOR));
                    app->showError(msg);
                    return;
                }
                LOG_UI("link: /URI with file: scheme, treated as opening a document");
                link_open_file_target(app, tab, link);
            } else if (link->url) {
                confirm_and_open_external_link(app, link->url);
            }
            return;
        case LINK_ACTION_GOTO:
        case LINK_ACTION_NAMED:

            if (link->target_page >= 0 && link->target_page < tab->page_count) {
                LOG_UI("user interaction: follow internal link, doc=%d page=%d -> page=%d",
                       tab->doc_id, tab->sel.page, link->target_page);
                tab->gotoPageY(link->target_page, link->target_y);
            } else {
                LOG_UI("user interaction: link with unresolved target, doc=%d", tab->doc_id);
                app->showError(_("This link's destination doesn't exist in this document"));
            }
            return;
        case LINK_ACTION_GOTOE:
        case LINK_ACTION_RESETFORM:
        case LINK_ACTION_SUBMITFORM:
        case LINK_ACTION_OTHER:
        case LINK_ACTION_NONE:

            return;
    }
}

void link_follow_toc_url(App *app, Tab *tab, const char *url) {
    if (!app || !tab || !url || !*url) return;
    LinkInfo tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.action = link_action_kind_from_url(url);
    tmp.target_page = -1;
    tmp.url = (char *)url;

    link_follow(app, tab, &tmp);
}

}
