#include "result.h"
#include "types.h"
#include <glib.h>

void result_free_links(Result *r) {
    if (!r || !r->page_links) return;
    for (int i = 0; i < r->page_count; i++) {
        if (r->page_links[i]) {
            for (int k = 0; k < r->page_link_counts[i]; k++) free_link_info_fields(&r->page_links[i][k]);
            g_free(r->page_links[i]);
        }
    }
    g_free(r->page_links);
    g_free(r->page_link_counts);
    r->page_links = NULL;
    r->page_link_counts = NULL;
}

void result_free_3d_annots(Result *r) {
    if (!r || !r->page_3d_annots) return;
    for (int i = 0; i < r->page_count; i++) {
        if (r->page_3d_annots[i]) {
            for (int k = 0; k < r->page_3d_annot_counts[i]; k++) {
                g_clear_pointer(&r->page_3d_annots[i][k].data, g_bytes_unref);
                g_free(r->page_3d_annots[i][k].stream_format);
                g_free(r->page_3d_annots[i][k].mesh_positions);
                g_free(r->page_3d_annots[i][k].mesh_indices);
                g_free(r->page_3d_annots[i][k].mesh_colors);
                g_free(r->page_3d_annots[i][k].mesh_point_indices);
                g_free(r->page_3d_annots[i][k].mesh_line_indices);
                g_free(r->page_3d_annots[i][k].mesh_line_widths);
                g_free(r->page_3d_annots[i][k].mesh_error);
                g_free(r->page_3d_annots[i][k].mesh_texcoords);
                g_free(r->page_3d_annots[i][k].mesh_texture_rgba);
                g_free(r->page_3d_annots[i][k].mesh_tex_units);
                g_free(r->page_3d_annots[i][k].mesh_tex_unit_ids);
                g_free(r->page_3d_annots[i][k].mesh_texcoords2);
                g_free(r->page_3d_annots[i][k].mesh_anim_tracks);
                g_free(r->page_3d_annots[i][k].mesh_anim_keys);
                g_free(r->page_3d_annots[i][k].mesh_rest_positions);
                g_free(r->page_3d_annots[i][k].mesh_rest_normals);
                g_free(r->page_3d_annots[i][k].mesh_normals);
                g_free(r->page_3d_annots[i][k].mesh_material_ids);
                g_free(r->page_3d_annots[i][k].mesh_materials);
                g_free(r->page_3d_annots[i][k].nodes);
                g_free(r->page_3d_annots[i][k].views);
                g_free(r->page_3d_annots[i][k].pdf_views);
                g_free(r->page_3d_annots[i][k].pdf_view_nodes);
                g_free(r->page_3d_annots[i][k].node_opacity);
            }
            g_free(r->page_3d_annots[i]);
        }
    }
    g_free(r->page_3d_annots);
    g_free(r->page_3d_annot_counts);
    r->page_3d_annots = NULL;
    r->page_3d_annot_counts = NULL;
}

void result_free_strokes(Result *r) {
    if (!r || !r->page_strokes) return;
    for (int i = 0; i < r->page_count; i++) {
        if (r->page_strokes[i]) {
            for (int k = 0; k < r->page_stroke_counts[i]; k++) g_free(r->page_strokes[i][k].pts);
            g_free(r->page_strokes[i]);
        }
    }
    g_free(r->page_strokes);
    g_free(r->page_stroke_counts);
    r->page_strokes = NULL;
    r->page_stroke_counts = NULL;
}

void result_free_text_markups(Result *r) {
    if (!r || !r->page_text_markups) return;
    for (int i = 0; i < r->page_count; i++) {
        if (r->page_text_markups[i]) {
            for (int k = 0; k < r->page_text_markup_counts[i]; k++) {
                g_free(r->page_text_markups[i][k].quads);
                g_free(r->page_text_markups[i][k].src_corners);
            }
            g_free(r->page_text_markups[i]);
        }
    }
    g_free(r->page_text_markups);
    g_free(r->page_text_markup_counts);
    r->page_text_markups = NULL;
    r->page_text_markup_counts = NULL;
}

void result_free_text_annots(Result *r) {
    if (!r || !r->page_text_annots) return;
    for (int i = 0; i < r->page_count; i++) {
        if (r->page_text_annots[i]) {
            for (int k = 0; k < r->page_text_annot_counts[i]; k++) {
                g_free(r->page_text_annots[i][k].contents);
                g_free(r->page_text_annots[i][k].rich_contents);
                g_free(r->page_text_annots[i][k].link_uri);
                annot_image_unref(r->page_text_annots[i][k].image);
            }
            g_free(r->page_text_annots[i]);
        }
    }
    g_free(r->page_text_annots);
    g_free(r->page_text_annot_counts);
    r->page_text_annots = NULL;
    r->page_text_annot_counts = NULL;
}

void result_free_form_fields(Result *r) {
    if (!r || !r->page_form_fields) return;
    for (int i = 0; i < r->page_count; i++) {
        if (r->page_form_fields[i]) {
            for (int k = 0; k < r->page_form_field_counts[i]; k++) {
                FormFieldInfo *f = &r->page_form_fields[i][k];
                g_free(f->name);
                g_free(f->value);
                g_free(f->on_value);
                if (f->options) {
                    for (int j = 0; j < f->option_count; j++) g_free(f->options[j]);
                    g_free(f->options);
                }
            }
            g_free(r->page_form_fields[i]);
        }
    }
    g_free(r->page_form_fields);
    g_free(r->page_form_field_counts);
    r->page_form_fields = NULL;
    r->page_form_field_counts = NULL;
}

void result_free_form_js_event(Result *r) {
    if (!r) return;
    g_free(r->js_target_corrected_value);
    r->js_target_corrected_value = NULL;
    g_free(r->js_alert_message);
    r->js_alert_message = NULL;
    if (r->js_updated_fields) {
        for (int i = 0; i < r->js_updated_field_count; i++) {
            g_free(r->js_updated_fields[i].name);
            g_free(r->js_updated_fields[i].value);
        }
        g_free(r->js_updated_fields);
        r->js_updated_fields = NULL;
    }
}

void result_free(Result *r) {
    if (!r) return;

    g_free(r->error);
    g_free(r->title);
    g_free(r->signatures);
    g_free(r->page_w_pt);
    g_free(r->page_h_pt);
    result_free_links(r);
    result_free_3d_annots(r);
    result_free_form_fields(r);
    result_free_text_annots(r);
    result_free_strokes(r);
    result_free_text_markups(r);
    if (r->flatten_objs) g_array_free(r->flatten_objs, TRUE);
    result_free_form_js_event(r);
    free_toc_entries(r->toc, r->toc_count);

    g_free(r->pixels);
    g_free(r->hits);
    g_free(r->sel_quads);
    g_free(r->sel_range_pages);
    g_free(r->sel_range_counts);
    g_free(r->text_rects);
    g_free(r->copied_text);
    g_free(r->image_rects);
    g_free(r->image_png_data);
    g_free(r->protect_dest_path);
    g_free(r->optimize_dest_path);
    if (r->meta_labels || r->meta_values) {
        for (int i = 0; i < r->meta_count; i++) {
            if (r->meta_labels) g_free(r->meta_labels[i]);
            if (r->meta_values) g_free(r->meta_values[i]);
        }
        g_free(r->meta_labels);
        g_free(r->meta_values);
    }
    if (r->exif_labels || r->exif_values) {
        for (int i = 0; i < r->exif_count; i++) {
            if (r->exif_labels) g_free(r->exif_labels[i]);
            if (r->exif_values) g_free(r->exif_values[i]);
        }
        g_free(r->exif_labels);
        g_free(r->exif_values);
    }

    g_free(r->mesh_positions);
    g_free(r->mesh_indices);
    g_free(r->mesh_colors);
    g_free(r->mesh_point_indices);
    g_free(r->mesh_line_indices);
    g_free(r->mesh_line_widths);
    g_free(r->mesh_nodes);
    g_free(r->mesh_views);
    g_free(r->mesh_error);
    g_free(r->mesh_texcoords);
    g_free(r->mesh_texture_rgba);
    g_free(r->mesh_tex_units);
    g_free(r->mesh_tex_unit_ids);
    g_free(r->mesh_texcoords2);
    g_free(r->mesh_anim_tracks);
    g_free(r->mesh_anim_keys);
    g_free(r->mesh_normals);
    g_free(r->mesh_material_ids);
    g_free(r->mesh_materials);

    g_free(r->source_text);
    g_free(r->source_ranges);
    g_free(r->source_page_to_line);

    g_free(r);
}
