#ifndef PDFVIEWER_LICENSE_3D_STATE_H
#define PDFVIEWER_LICENSE_3D_STATE_H

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PDF3D_LICENSE_UNKNOWN = 0,
    PDF3D_LICENSE_ACCEPTED = 1,
    PDF3D_LICENSE_DECLINED = 2,
};

void pdf3d_license_set_request_cb(void (*cb)(int doc_id));

void pdf3d_license_set_state(int doc_id, int state);

#ifdef __cplusplus
}
#endif

#endif
