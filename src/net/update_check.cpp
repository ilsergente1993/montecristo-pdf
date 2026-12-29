#ifdef PDFVIEWER_WITH_NETWORK

#include "update_check.h"

#include <atomic>
#include <string>
#include <thread>

#include "../app/app_state.h"
#include "../core/build_variant.h"
#include "update_https.h"
#include "update_manifest.h"
#include "update_pubkey.h"

#ifndef PDFVIEWER_APP_VERSION
#define PDFVIEWER_APP_VERSION "0.0.0"
#endif

namespace {

const char UPDATE_HOST[] = "montecristo-pdf.it";
const char UPDATE_PATH[] = "/api/latest.json";

const char UPDATE_SITE_URL[] = "https://montecristo-pdf.it/#download";
const int UPDATE_TIMEOUT_S = 10;
const size_t UPDATE_MAX_BODY = 16 * 1024;

#ifdef _WIN32
const char UPDATE_PLATFORM[] = "windows";
#else
const char UPDATE_PLATFORM[] = "linux";
#endif

std::atomic<bool> s_running{false};

struct UpdateResult {
    App *app;
    UpdateCheckResult result;
    UpdateCheckDone done;
    gpointer user_data;
};

gboolean apply_result(gpointer data)
{
    UpdateResult *r = static_cast<UpdateResult *>(data);

    if (r->app->ui_torn_down) {
        if (r->done)
            r->done(r->result, r->user_data);
        delete r;
        return G_SOURCE_REMOVE;
    }

    if (r->result != UPDATE_CHECK_FAILED || !r->done)
        r->app->update_available = r->result == UPDATE_CHECK_NEWER && r->app->update_check_enabled;
    update_check_sync_ui(r->app);
    if (r->done)
        r->done(r->result, r->user_data);
    delete r;
    return G_SOURCE_REMOVE;
}

UpdateCheckResult check_for_newer()
{

    std::string ua = std::string("Montecristo/") + PDFVIEWER_APP_VERSION + " (" + UPDATE_PLATFORM + "; "
                     + PDFVIEWER_VARIANT_NAME + ")";
    UpdateHttpsResponse resp;
    std::string err;

    if (!update_https_get(UPDATE_HOST, UPDATE_PATH, ua, UPDATE_TIMEOUT_S, UPDATE_MAX_BODY, resp, err))
        return UPDATE_CHECK_FAILED;
    std::string sig;
    if (resp.status != 200 || !update_base64_decode(resp.signature_header, sig)
        || !update_signature_ok((const unsigned char *)resp.body.data(), resp.body.size(),
                                (const unsigned char *)sig.data(), sig.size(), UPDATE_PUBLIC_KEY,
                                sizeof UPDATE_PUBLIC_KEY))
        return UPDATE_CHECK_FAILED;
    std::string latest;
    if (!update_manifest_version(resp.body, UPDATE_PLATFORM, latest))
        return UPDATE_CHECK_FAILED;
    return update_version_compare(PDFVIEWER_APP_VERSION, latest.c_str()) < 0 ? UPDATE_CHECK_NEWER
                                                                           : UPDATE_CHECK_UP_TO_DATE;
}

}

void update_check_start(App *app)
{
    if (!app || !app->update_check_enabled)
        return;
    if (s_running.exchange(true))
        return;
    try {
        std::thread([app] {
            UpdateCheckResult res = check_for_newer();
            g_idle_add(apply_result, new UpdateResult{app, res, nullptr, nullptr});
            s_running = false;
        }).detach();
    } catch (...) {
        s_running = false;
    }
}

void update_check_manual(App *app, UpdateCheckDone done, gpointer user_data)
{
    if (!app || !done)
        return;
    try {
        std::thread([app, done, user_data] {
            UpdateCheckResult res = check_for_newer();
            g_idle_add(apply_result, new UpdateResult{app, res, done, user_data});
        }).detach();
    } catch (...) {

        g_idle_add(apply_result, new UpdateResult{app, UPDATE_CHECK_FAILED, done, user_data});
    }
}

void update_check_sync_ui(App *app)
{
    if (!app)
        return;
    bool show = app->update_check_enabled && app->update_available;
    if (app->update_badge)
        gtk_widget_set_visible(app->update_badge, show && !app->update_badge_dismissed);
    if (app->update_item)
        gtk_widget_set_visible(app->update_item, show);
}

void update_check_open_site(App *app)
{

    if (app) {
        app->update_badge_dismissed = TRUE;
        update_check_sync_ui(app);
    }
    GtkUriLauncher *launcher = gtk_uri_launcher_new(UPDATE_SITE_URL);
    gtk_uri_launcher_launch(launcher, app ? GTK_WINDOW(app->window) : NULL, NULL, NULL, NULL);
    g_object_unref(launcher);
}

#endif
