#include "render_watchdog.h"

#include <glib.h>

#include "app_state.h"
#include "../core/app_log.h"
#include "../core/constants.h"
#include "../core/tab_full.h"
#include "../worker/render_abort.h"

#define WATCHDOG_INTERVAL_MS 250

static gboolean on_watchdog(gpointer user_data) {
    App *app = (App *)user_data;
    if (app->ui_torn_down) return G_SOURCE_REMOVE;

    int doc_id;
    guint gen;
    gint64 start_us;
    if (!worker_render_active(&doc_id, &gen, &start_us)) return G_SOURCE_CONTINUE;
    if (gen == PRINT_GENERATION) return G_SOURCE_CONTINUE;

    const gboolean aux = gen == RENDER_GENERATION_AUX;
    Tab *tab = aux ? NULL : app->tabByDocId(doc_id);
    if (!aux && (!tab || tab->generation != gen)) {

        LOG_UI("render watchdog: doc=%d gen=%u superseded (tab gen=%u), aborting", doc_id, gen,
               tab ? tab->generation : 0u);
        worker_render_abort(RENDER_ABORT_STALE);
    } else if ((g_get_monotonic_time() - start_us) / 1000 > RENDER_TIMEOUT_MS) {
        LOG_UI("render watchdog: doc=%d gen=%u running for over %d ms, aborting", doc_id, gen, RENDER_TIMEOUT_MS);
        worker_render_abort(RENDER_ABORT_TIMEOUT);
    }
    return G_SOURCE_CONTINUE;
}

void render_watchdog_start(App *app) {
    if (!app || app->render_watchdog_id) return;
    app->render_watchdog_id = g_timeout_add(WATCHDOG_INTERVAL_MS, on_watchdog, app);
}
