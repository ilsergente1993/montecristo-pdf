#ifndef OPEN_FAILURE_POLICY_H
#define OPEN_FAILURE_POLICY_H

#include <glib.h>

#ifdef PDFVIEWER_WITH_ANNOTATIONS
#define OPEN_FAILURE_CAN_SAVE TRUE
#else
#define OPEN_FAILURE_CAN_SAVE FALSE
#endif

typedef struct {
    gboolean repairable;
    gboolean after_save;
    gboolean repair_failed;
    gboolean forget_recent;
} OpenErrorDecision;

static inline OpenErrorDecision open_failure_decide_error(gboolean open_repairable, gboolean is_reopen_refresh,
                                                          gboolean was_repairing, gboolean can_save) {
    OpenErrorDecision d;
    d.repairable = can_save && open_repairable && !was_repairing;
    d.after_save = is_reopen_refresh;
    d.repair_failed = was_repairing;
    d.forget_recent = !is_reopen_refresh;
    return d;
}

typedef enum {
    OPEN_FAILURE_CLOSE_TAB,
    OPEN_FAILURE_KEEP_TAB,
    OPEN_FAILURE_COPY_AND_RESHOW,
    OPEN_FAILURE_START_REPAIR
} OpenFailureAction;

#define OPEN_FAILURE_CHOICE_CLOSE 0
#define OPEN_FAILURE_CHOICE_COPY 1
#define OPEN_FAILURE_CHOICE_REPAIR 2

static inline OpenFailureAction open_failure_action_for_choice(int choice, gboolean dismissed,
                                                               gboolean repairable, gboolean after_save) {
    if (dismissed) choice = OPEN_FAILURE_CHOICE_CLOSE;
    if (choice == OPEN_FAILURE_CHOICE_COPY) return OPEN_FAILURE_COPY_AND_RESHOW;
    if (choice == OPEN_FAILURE_CHOICE_REPAIR && repairable) return OPEN_FAILURE_START_REPAIR;
    return after_save ? OPEN_FAILURE_KEEP_TAB : OPEN_FAILURE_CLOSE_TAB;
}

typedef struct {
    gboolean repaired;
    gboolean by_user;
    gboolean unsaved;
    int pages_failed;
} RepairState;

enum RepairedCloseAfter {
    REPAIRED_CLOSE_NOTHING = 0,
    REPAIRED_CLOSE_TAB,
    REPAIRED_CLOSE_WINDOW,
    REPAIRED_CLOSE_QUIT,
};

static inline RepairState repair_state_after_open(gboolean repaired_by_user, gboolean repaired_on_open,
                                                  int pages_failed) {
    RepairState s;
    if (repaired_by_user) {
        s.repaired = TRUE;
        s.by_user = TRUE;
        s.unsaved = TRUE;
        s.pages_failed = pages_failed;
    } else {
        s.repaired = repaired_on_open;
        s.by_user = FALSE;
        s.unsaved = FALSE;
        s.pages_failed = 0;
    }
    return s;
}

static inline RepairState repair_state_after_error(void) {
    RepairState s = { FALSE, FALSE, FALSE, 0 };
    return s;
}

static inline RepairState repair_state_after_save_as(RepairState s) {
    if (s.repaired && s.unsaved) s.unsaved = FALSE;
    return s;
}

static inline gboolean repair_counts_as_modified(RepairState s, gboolean can_save) {
    return can_save && s.unsaved;
}

static inline gboolean repair_shows_save_button(RepairState s, gboolean doc_loaded, gboolean can_save) {
    return can_save && doc_loaded && s.repaired;
}

static inline gboolean repair_save_redirects(RepairState s, gboolean doc_loaded, gboolean can_save) {
    return can_save && doc_loaded && s.repaired;
}

#endif
