#ifndef PDFVIEWER_LINK_ACTIONS_H
#define PDFVIEWER_LINK_ACTIONS_H

#include "../core/types.h"

#ifdef __cplusplus
extern "C" {
#endif

const char *link_action_label(LinkActionKind kind);

LinkActionKind link_action_kind_from_url(const char *url);

gboolean link_action_is_allowed(struct App *app, LinkActionKind kind);

void link_follow(struct App *app, struct Tab *tab, LinkInfo *link);

void link_follow_toc_url(struct App *app, struct Tab *tab, const char *url);

#ifdef __cplusplus
}
#endif

#endif
