#include "tab_forms.h"

#include <glib.h>

#include "../core/types.h"
#include "../core/tab_full.h"

FormFieldInfo *Tab::findFormFieldAt(int page_no, double px, double py) {
    (void)page_no; (void)px; (void)py;
    return NULL;
}

const char *Tab::effectiveFieldValue(int page_no, int field_index) {
    (void)page_no; (void)field_index;
    return NULL;
}

void Tab::applyFieldEditValue(int page_no, int field_index, const char *value) {
    (void)page_no; (void)field_index; (void)value;
}

void Tab::setFieldEditValue(int page_no, int field_index, const char *value) {
    (void)page_no; (void)field_index; (void)value;
}

void Tab::triggerFormJSEvent(int page_no, int field_index) {
    (void)page_no; (void)field_index;
}

void Tab::clearAllFieldEdits() {}

void Tab::toggleFormFieldAt(int page_no, int field_index) {
    (void)page_no; (void)field_index;
}

void Tab::triggerEditFormField(int page_no, int field_index) {
    (void)page_no; (void)field_index;
}

void Tab::closeFieldEditor(gboolean commit) { (void)commit; }

void Tab::openChoiceFieldPopover(int page_no, int field_index) {
    (void)page_no; (void)field_index;
}

void Tab::triggerPushButton(int page_no, int field_index) {
    (void)page_no; (void)field_index;
}

void Tab::focusNextFormField(int dir) { (void)dir; }

void Tab::activateFocusedFormField() {}
