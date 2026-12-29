#ifndef PDFVIEWER_TAB_H
#define PDFVIEWER_TAB_H

#include <gtk/gtk.h>

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

struct App;
typedef struct Tab Tab;

int tab_doc_id(Tab *tab);
int tab_toc_count(const Tab *tab);
TocEntry **tab_toc_entries(const Tab *tab, int *count_out);
gboolean tab_toc_open_get(const Tab *tab);
void tab_toc_open_set(Tab *tab, gboolean open);
const char *tab_search_needle(const Tab *tab);
gboolean tab_is_searching(const Tab *tab);

int tab_search_count_for_entry(const Tab *tab, TocEntry *entry);
gboolean tab_is_protected(const Tab *tab);
int tab_page_count(const Tab *tab);
int tab_page_hit_count(const Tab *tab, int page_no);
gboolean tab_supports_search(const Tab *tab);
gboolean tab_search_done(const Tab *tab);
gboolean tab_search_case_sensitive(const Tab *tab);
gboolean tab_search_use_regex(const Tab *tab);
void tab_set_search_case_sensitive(Tab *tab, gboolean enabled);
void tab_set_search_use_regex(Tab *tab, gboolean enabled);
gboolean tab_supports_forms(const Tab *tab);
gboolean tab_search_whole_word(const Tab *tab);
gboolean tab_search_ignore_accents(const Tab *tab);
gboolean tab_search_in_notes(const Tab *tab);
gboolean tab_search_in_forms(const Tab *tab);
void tab_set_search_whole_word(Tab *tab, gboolean enabled);
void tab_set_search_ignore_accents(Tab *tab, gboolean enabled);
void tab_set_search_in_notes(Tab *tab, gboolean enabled);
void tab_set_search_in_forms(Tab *tab, gboolean enabled);

ToolbarBarId tab_toolbar_bar_get(const Tab *tab);
void tab_toolbar_bar_set(Tab *tab, ToolbarBarId bar);
int tab_total_hits(const Tab *tab);
int tab_cur_hit_page(const Tab *tab);
int tab_cur_hit_index(const Tab *tab);
void tab_start_search(Tab *tab, const char *needle);
void tab_clear_search(Tab *tab);
void tab_goto_adjacent_hit(Tab *tab, int delta);
void tab_mark_resize_fit_immediately(Tab *tab);

void tab_open_toc_entry(App *app, Tab *tab, TocEntry *entry, int section_last_page);

gboolean tab_has_loaded_document(const Tab *tab);

#ifdef __cplusplus
}
#endif

#endif
