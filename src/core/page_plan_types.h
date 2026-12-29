#ifndef PDFVIEWER_PAGE_PLAN_TYPES_H
#define PDFVIEWER_PAGE_PLAN_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int src_doc_id;

    int src_page;
    int rot;
    unsigned uid;

    float box[4];

    int crop_remove;
} PagePlanEntry;

enum { PAGE_SIDE_TOP, PAGE_SIDE_RIGHT, PAGE_SIDE_BOTTOM, PAGE_SIDE_LEFT };

#ifdef __cplusplus
}
#endif

#endif
