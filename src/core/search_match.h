#ifndef CORE_SEARCH_MATCH_H
#define CORE_SEARCH_MATCH_H

#include <glib.h>

#ifdef __cplusplus
extern "C" {
#endif

GRegex *search_match_compile(const char *needle, gboolean case_sensitive, gboolean whole_word,
                             gboolean use_regex, gboolean ignore_accents, GError **err);

gunichar search_match_fold_char(gunichar c);

char *search_match_fold_accents(const char *s);

#ifdef __cplusplus
}
#endif

#endif
