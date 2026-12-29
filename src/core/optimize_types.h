#ifndef PDFVIEWER_OPTIMIZE_TYPES_H
#define PDFVIEWER_OPTIMIZE_TYPES_H

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    OPTIMIZE_IMAGES_HIGH,
    OPTIMIZE_IMAGES_MEDIUM,
    OPTIMIZE_IMAGES_LOW,
    OPTIMIZE_IMAGES_N
} OptimizeImagePreset;

typedef struct {

    int remove_unused;
    int compress_streams;
    int object_streams;
    int clean_content;

    int images;
    int image_preset;

    int subset_fonts;

    int drop_metadata;
    int drop_image_metadata;
    int drop_thumbnails;
    int drop_structure;
    int drop_attachments;
    int drop_javascript;

    int drop_attachment_annots;
    int drop_associated_files;
    int drop_uri_actions;
    int drop_launch_actions;
    int drop_submit_actions;
    int drop_remote_gotos;
    int drop_embedded_gotos;
    int drop_multimedia;
    int drop_xfa;
    int reencode_images;

    int drop_info;
    int drop_comment_authors;
    int drop_private_data;

    int rasterize;
    int raster_preset;
} OptimizeOptions;

#ifdef __cplusplus
}
#endif

#endif
