#include "sig_revisions.h"

#include <algorithm>
#include <cstring>

static const char *sig_revisions_identity(const char *msgid) { return msgid; }
const char *(*sig_revisions_translate)(const char *msgid) = sig_revisions_identity;

#define _(s) sig_revisions_translate(s)

namespace {

struct ObjSet {
    std::vector<char> bits;
    void add(int n) { if (n > 0) { if ((size_t)n >= bits.size()) bits.resize(n + 1); bits[n] = 1; } }
    bool has(int n) const { return n > 0 && (size_t)n < bits.size() && bits[n]; }
};

void reach(fz_context *ctx, pdf_obj *start, ObjSet &out, std::initializer_list<const char *> skip)
{
    std::vector<pdf_obj *> stack{ start };
    while (!stack.empty()) {
        pdf_obj *o = stack.back();
        stack.pop_back();
        if (!o)
            continue;
        if (pdf_is_indirect(ctx, o)) {
            int n = pdf_to_num(ctx, o);
            if (out.has(n))
                continue;
            out.add(n);
            o = pdf_resolve_indirect(ctx, o);
            if (!o)
                continue;
        }
        if (pdf_is_dict(ctx, o)) {
            int len = pdf_dict_len(ctx, o);
            for (int i = 0; i < len; i++) {
                const char *key = pdf_to_name(ctx, pdf_dict_get_key(ctx, o, i));
                bool skipped = false;
                for (const char *s : skip)
                    skipped = skipped || !strcmp(key, s);
                if (!skipped)
                    stack.push_back(pdf_dict_get_val(ctx, o, i));
            }
        } else if (pdf_is_array(ctx, o)) {
            int len = pdf_array_len(ctx, o);
            for (int i = 0; i < len; i++)
                stack.push_back(pdf_array_get(ctx, o, i));
        }
    }
}

struct PageTree {
    ObjSet nodes, pages, annots_arrays;
    std::vector<pdf_obj *> page_objs;
};

void walk_pages(fz_context *ctx, pdf_obj *root_pages, PageTree &t)
{
    ObjSet seen;
    std::vector<pdf_obj *> stack{ root_pages };
    while (!stack.empty()) {
        pdf_obj *o = stack.back();
        stack.pop_back();
        int n = pdf_to_num(ctx, o);
        if (!pdf_is_indirect(ctx, o) || seen.has(n))
            continue;
        seen.add(n);
        pdf_obj *kids = pdf_dict_get(ctx, o, PDF_NAME(Kids));
        if (pdf_is_array(ctx, kids)) {
            t.nodes.add(n);
            if (pdf_is_indirect(ctx, kids))
                t.nodes.add(pdf_to_num(ctx, kids));
            for (int i = 0, len = pdf_array_len(ctx, kids); i < len; i++)
                stack.push_back(pdf_array_get(ctx, kids, i));
        } else {
            t.pages.add(n);
            t.page_objs.push_back(o);
            pdf_obj *annots = pdf_dict_get(ctx, o, PDF_NAME(Annots));
            if (pdf_is_indirect(ctx, annots))
                t.annots_arrays.add(pdf_to_num(ctx, annots));
        }
    }
}

pdf_obj *load(fz_context *ctx, pdf_document *doc, int num)
{
    pdf_obj *o = nullptr;
    fz_var(o);
    fz_try(ctx)
        o = pdf_load_object(ctx, doc, num);
    fz_catch(ctx)
        o = nullptr;
    return o;
}

struct Roles {
    int root = 0, info = 0, metadata = 0, acroform = 0, names = 0;
    PageTree tree;
    ObjSet names_ap;
    ObjSet content;
    ObjSet dss;
    ObjSet form;
    ObjSet annots;
    ObjSet any;
};

Roles compute_roles(fz_context *ctx, pdf_document *doc)
{
    Roles r;
    pdf_obj *trailer = pdf_trailer(ctx, doc);
    pdf_obj *root = pdf_dict_get(ctx, trailer, PDF_NAME(Root));
    r.root = pdf_to_num(ctx, root);
    r.info = pdf_to_num(ctx, pdf_dict_get(ctx, trailer, PDF_NAME(Info)));
    pdf_obj *meta = pdf_dict_get(ctx, root, PDF_NAME(Metadata));
    r.metadata = pdf_is_indirect(ctx, meta) ? pdf_to_num(ctx, meta) : 0;
    pdf_obj *acro = pdf_dict_get(ctx, root, PDF_NAME(AcroForm));
    r.acroform = pdf_is_indirect(ctx, acro) ? pdf_to_num(ctx, acro) : 0;

    walk_pages(ctx, pdf_dict_get(ctx, root, PDF_NAME(Pages)), r.tree);

    for (pdf_obj *page : r.tree.page_objs)
        reach(ctx, page, r.content, { "Annots", "Parent", "B" });

    for (size_t n = 0; n < r.tree.nodes.bits.size(); n++)
        if (r.tree.nodes.has((int)n))
            if (pdf_obj *node = load(ctx, doc, (int)n)) {
                reach(ctx, pdf_dict_get(ctx, node, PDF_NAME(Resources)), r.content, {});
                pdf_drop_obj(ctx, node);
            }

    reach(ctx, pdf_dict_gets(ctx, root, "DSS"), r.dss, {});
    pdf_obj *names = pdf_dict_get(ctx, root, PDF_NAME(Names));
    r.names = pdf_is_indirect(ctx, names) ? pdf_to_num(ctx, names) : 0;
    reach(ctx, pdf_dict_get(ctx, names, PDF_NAME(AP)), r.names_ap, {});

    reach(ctx, acro, r.form, { "P", "Data" });
    for (pdf_obj *page : r.tree.page_objs) {
        pdf_obj *annots = pdf_dict_get(ctx, page, PDF_NAME(Annots));
        for (int i = 0, len = pdf_array_len(ctx, annots); i < len; i++) {
            pdf_obj *a = pdf_array_get(ctx, annots, i);
            bool widget = pdf_name_eq(ctx, pdf_dict_get(ctx, a, PDF_NAME(Subtype)), PDF_NAME(Widget));
            reach(ctx, a, widget ? r.form : r.annots, { "P", "Parent", "Data" });
        }
    }
    reach(ctx, trailer, r.any, { "Prev", "XRefStm" });
    return r;
}

bool entry_same(fz_context *ctx, pdf_document *a, pdf_document *b, int num, int depth = 0)
{
    bool in_a = num < pdf_xref_len(ctx, a), in_b = num < pdf_xref_len(ctx, b);
    pdf_xref_entry *ea = in_a ? pdf_get_xref_entry_no_null(ctx, a, num) : nullptr;
    pdf_xref_entry *eb = in_b ? pdf_get_xref_entry_no_null(ctx, b, num) : nullptr;
    char ta = ea && ea->type ? ea->type : 'f', tb = eb && eb->type ? eb->type : 'f';
    if (ta != tb)
        return false;
    if (ta == 'f')
        return true;
    if (ea->ofs != eb->ofs || ea->gen != eb->gen)
        return false;

    if (ta == 'o')
        return depth < 2 && entry_same(ctx, a, b, (int)ea->ofs, depth + 1);
    return true;
}

fz_buffer *raw_stream(fz_context *ctx, pdf_document *doc, int num)
{
    fz_buffer *b = nullptr;
    fz_var(b);
    fz_try(ctx)
        b = pdf_load_raw_stream_number(ctx, doc, num);
    fz_catch(ctx)
        b = nullptr;
    return b;
}

bool same_content(fz_context *ctx, pdf_document *a, pdf_document *b, int num)
{
    pdf_obj *oa = load(ctx, a, num), *ob = load(ctx, b, num);
    bool same = oa && ob && pdf_objcmp(ctx, oa, ob) == 0;
    if (same && pdf_is_stream(ctx, oa) != pdf_is_stream(ctx, ob))
        same = false;
    else if (same && pdf_is_stream(ctx, oa)) {
        fz_buffer *ba = raw_stream(ctx, a, num), *bb = raw_stream(ctx, b, num);
        unsigned char *da = nullptr, *db = nullptr;
        size_t la = ba ? fz_buffer_storage(ctx, ba, &da) : 0, lb = bb ? fz_buffer_storage(ctx, bb, &db) : 0;
        same = ba && bb && la == lb && !memcmp(da, db, la);
        fz_drop_buffer(ctx, ba);
        fz_drop_buffer(ctx, bb);
    }
    pdf_drop_obj(ctx, oa);
    pdf_drop_obj(ctx, ob);
    return same;
}

char entry_type(fz_context *ctx, pdf_document *doc, int num)
{
    if (num >= pdf_xref_len(ctx, doc))
        return 'f';
    char t = pdf_get_xref_entry_no_null(ctx, doc, num)->type;
    return t == 'n' || t == 'o' ? t : 'f';
}

bool is_timestamp_field(fz_context *ctx, pdf_obj *x)
{
    pdf_obj *v = pdf_dict_get(ctx, x, PDF_NAME(V));
    return pdf_is_dict(ctx, v) && !strcmp(pdf_to_name(ctx, pdf_dict_get(ctx, v, PDF_NAME(Type))), "DocTimeStamp");
}

bool delta_only_timestamps(fz_context *ctx, pdf_obj *a, pdf_obj *b)
{
    bool any = false;
    for (int pass = 0; pass < 2; pass++) {
        pdf_obj *from = pass ? b : a, *other = pass ? a : b;
        for (int i = 0, len = pdf_array_len(ctx, from); i < len; i++) {
            pdf_obj *x = pdf_array_get(ctx, from, i);
            bool present = false;
            for (int j = 0, l2 = pdf_array_len(ctx, other); j < l2 && !present; j++)
                present = pdf_objcmp(ctx, x, pdf_array_get(ctx, other, j)) == 0;
            if (present)
                continue;
            if (!is_timestamp_field(ctx, x))
                return false;
            any = true;
        }
    }
    return any;
}

ChangeKind annots_delta(fz_context *ctx, pdf_obj *a, pdf_obj *b)
{
    if (delta_only_timestamps(ctx, a, b))
        return ChangeKind::Extension;
    bool only_widgets = true, only_sigs = true;
    for (int pass = 0; pass < 2; pass++) {
        pdf_obj *from = pass ? b : a, *other = pass ? a : b;
        for (int i = 0, len = pdf_array_len(ctx, from); i < len; i++) {
            pdf_obj *x = pdf_array_get(ctx, from, i);
            bool present = false;
            for (int j = 0, l2 = pdf_array_len(ctx, other); j < l2 && !present; j++)
                present = pdf_objcmp(ctx, x, pdf_array_get(ctx, other, j)) == 0;
            if (present)
                continue;
            only_widgets = only_widgets && pdf_name_eq(ctx, pdf_dict_get(ctx, x, PDF_NAME(Subtype)), PDF_NAME(Widget));
            only_sigs = only_sigs && pdf_name_eq(ctx, pdf_dict_get_inheritable(ctx, x, PDF_NAME(FT)), PDF_NAME(Sig));
        }
    }
    return !only_widgets ? ChangeKind::Annotation : only_sigs ? ChangeKind::Signature : ChangeKind::FormFill;
}

std::vector<std::string> changed_keys(fz_context *ctx, pdf_obj *a, pdf_obj *b)
{
    std::vector<std::string> keys;
    for (pdf_obj *d : { a, b })
        for (int i = 0, len = pdf_dict_len(ctx, d); i < len; i++) {
            pdf_obj *k = pdf_dict_get_key(ctx, d, i);
            std::string name = pdf_to_name(ctx, k);
            if (std::find(keys.begin(), keys.end(), name) != keys.end())
                continue;
            if (pdf_objcmp(ctx, pdf_dict_get(ctx, a, k), pdf_dict_get(ctx, b, k)) != 0)
                keys.push_back(name);
        }
    return keys;
}

bool keys_within(const std::vector<std::string> &keys, std::initializer_list<const char *> allowed)
{
    for (const std::string &k : keys)
        if (std::none_of(allowed.begin(), allowed.end(), [&](const char *a) { return k == a; }))
            return false;
    return true;
}

std::string join(const std::vector<std::string> &v)
{
    std::string s;
    for (const std::string &x : v)
        s += (s.empty() ? "/" : ", /") + x;
    return s;
}

std::string fmt(const char *tmpl, std::initializer_list<std::string> args)
{
    std::string out;
    auto it = args.begin();
    for (const char *p = tmpl; *p; p++) {
        if (p[0] == '%' && p[1] == 's' && it != args.end()) {
            out += *it++;
            p++;
        } else {
            out += *p;
        }
    }
    return out;
}

int docmdp_level(fz_context *ctx, pdf_obj *sig)
{
    pdf_obj *refs = pdf_dict_get(ctx, sig, PDF_NAME(Reference));
    for (int i = 0, len = pdf_array_len(ctx, refs); i < len; i++) {
        pdf_obj *r = pdf_array_get(ctx, refs, i);
        if (pdf_name_eq(ctx, pdf_dict_get(ctx, r, PDF_NAME(TransformMethod)), PDF_NAME(DocMDP))) {
            int p = pdf_dict_get_int(ctx, pdf_dict_get(ctx, r, PDF_NAME(TransformParams)), PDF_NAME(P));
            return p >= 1 && p <= 3 ? p : 2;
        }
    }
    return 0;
}

struct Lock {
    enum { None, All, Include, Exclude } action = None;
    std::vector<std::string> fields;
    bool locks(const std::string &name) const
    {
        bool listed = std::find(fields.begin(), fields.end(), name) != fields.end();
        return action == All || (action == Include && listed) || (action == Exclude && !listed);
    }
};

Lock field_lock(fz_context *ctx, pdf_obj *field)
{
    Lock l;
    pdf_obj *lock = pdf_dict_get(ctx, field, PDF_NAME(Lock));
    const char *action = pdf_to_name(ctx, pdf_dict_get(ctx, lock, PDF_NAME(Action)));
    if (!strcmp(action, "All")) l.action = Lock::All;
    else if (!strcmp(action, "Include")) l.action = Lock::Include;
    else if (!strcmp(action, "Exclude")) l.action = Lock::Exclude;
    pdf_obj *fields = pdf_dict_get(ctx, lock, PDF_NAME(Fields));
    for (int i = 0, len = pdf_array_len(ctx, fields); i < len; i++)
        l.fields.push_back(pdf_to_text_string(ctx, pdf_array_get(ctx, fields, i)));
    return l;
}

int rank(ChangeKind k)
{
    switch (k) {
    case ChangeKind::Unused: return 0;
    case ChangeKind::Extension: return 1;
    case ChangeKind::Signature: return 2;
    case ChangeKind::FormFill: return 2;
    case ChangeKind::Annotation: return 3;
    case ChangeKind::Metadata: return 4;
    case ChangeKind::Forbidden: return 5;
    }
    return 5;
}

ChangeKind stricter(ChangeKind a, ChangeKind b)
{
    return rank(b) > rank(a) ? b : a;
}

bool allowed_by(ChangeKind k, int docmdp)
{
    switch (k) {
    case ChangeKind::Extension: case ChangeKind::Unused: return true;
    case ChangeKind::Signature: case ChangeKind::FormFill: return docmdp == 0 || docmdp >= 2;
    case ChangeKind::Annotation: return docmdp == 0 || docmdp >= 3;
    case ChangeKind::Metadata: return docmdp == 0;
    case ChangeKind::Forbidden: return false;
    }
    return false;
}

std::string field_name(fz_context *ctx, pdf_obj *field)
{
    char *s = nullptr;
    fz_var(s);
    fz_try(ctx)
        s = pdf_load_field_name(ctx, field);
    fz_catch(ctx)
        s = nullptr;
    std::string out = s ? s : "";
    fz_free(ctx, s);
    return out;
}

Change classify(fz_context *ctx, int num, pdf_document *sdoc, pdf_document *doc, const Roles &rs, const Roles &rf,
                int sig_num, const Lock &lock)
{
    pdf_obj *before = num < pdf_xref_len(ctx, sdoc) ? load(ctx, sdoc, num) : nullptr;
    pdf_obj *after = num < pdf_xref_len(ctx, doc) ? load(ctx, doc, num) : nullptr;
    Change c{ num, ChangeKind::Forbidden, "" };

    const int st = !before ? 0 : !after ? 1 : 2;
    pdf_obj *cur = after ? after : before;

    if (num == sig_num) {
        c.what = _("the data of this signature (reason, date, location...) was changed after signing");
    } else if (num == rf.root || num == rs.root) {

        std::vector<std::string> keys = changed_keys(ctx, before, after);
        c.what = fmt(_("document catalog: %s"), { join(keys) });
        c.kind = ChangeKind::Extension;
        for (const std::string &k : keys) {
            ChangeKind kk = ChangeKind::Forbidden;
            if (k == "DSS" || k == "Extensions")
                kk = ChangeKind::Extension;
            else if (k == "AcroForm")
                kk = ChangeKind::FormFill;
            else if (k == "Metadata")
                kk = ChangeKind::Metadata;
            else if (k == "Names" && keys_within(changed_keys(ctx, pdf_dict_get(ctx, before, PDF_NAME(Names)),
                                                             pdf_dict_get(ctx, after, PDF_NAME(Names))), { "AP" }))
                kk = ChangeKind::Annotation;
            c.kind = stricter(c.kind, kk);
        }
    } else if (num == rf.names || num == rs.names) {
        std::vector<std::string> keys = changed_keys(ctx, before, after);
        c.what = fmt(_("name tree (/Names): %s"), { join(keys) });
        if (keys_within(keys, { "AP" }))
            c.kind = ChangeKind::Annotation;
    } else if (rs.tree.pages.has(num) || rf.tree.pages.has(num)) {
        std::vector<std::string> keys = before && after ? changed_keys(ctx, before, after) : std::vector<std::string>{};

        const char *page[] = { _("page added"), _("page removed"), _("page modified") };
        c.what = keys.empty() ? std::string(page[st]) : fmt(_("page modified: %s"), { join(keys) });
        if (before && after && keys_within(keys, { "Annots" }))
            c.kind = annots_delta(ctx, pdf_dict_get(ctx, before, PDF_NAME(Annots)),
                                  pdf_dict_get(ctx, after, PDF_NAME(Annots)));
    } else if (rs.tree.nodes.has(num) || rf.tree.nodes.has(num)) {
        c.what = _("page tree: pages added, removed or reordered");
    } else if (rs.content.has(num) || rf.content.has(num)) {
        const char *content[] = { _("page content or resources (object added)"),
                                  _("page content or resources (object removed)"),
                                  _("page content or resources (object modified)") };
        c.what = content[st];
    } else if (rs.tree.annots_arrays.has(num) || rf.tree.annots_arrays.has(num)) {
        c.kind = annots_delta(ctx, before, after);
        c.what = _("list of annotations of a page");
    } else if (rf.dss.has(num) || (!after && rs.dss.has(num))) {
        c.kind = ChangeKind::Extension;
        c.what = _("long-term validation data (/DSS)");
    } else if (pdf_is_dict(ctx, cur) && !strcmp(pdf_to_name(ctx, pdf_dict_get(ctx, cur, PDF_NAME(Type))), "DocTimeStamp")) {
        c.kind = ChangeKind::Extension;
        c.what = _("document timestamp");
    } else if (pdf_is_dict(ctx, cur) && pdf_name_eq(ctx, pdf_dict_get(ctx, cur, PDF_NAME(Type)), PDF_NAME(Sig))) {
        c.kind = ChangeKind::Signature;
        c.what = _("another signature");
    } else if (num == rf.acroform || num == rs.acroform) {
        std::vector<std::string> keys = before && after ? changed_keys(ctx, before, after) : std::vector<std::string>{};
        c.what = fmt(_("form (/AcroForm): %s"), { join(keys) });
        if (before && after && keys_within(keys, { "Fields", "SigFlags", "DR", "DA", "NeedAppearances" })) {
            c.kind = ChangeKind::FormFill;
            if (keys_within(keys, { "Fields", "SigFlags" })
                && delta_only_timestamps(ctx, pdf_dict_get(ctx, before, PDF_NAME(Fields)), pdf_dict_get(ctx, after, PDF_NAME(Fields))))
                c.kind = ChangeKind::Extension;
        }
    } else if (rf.form.has(num) || rs.form.has(num)) {
        bool is_field = pdf_dict_get_inheritable(ctx, cur, PDF_NAME(FT)) != nullptr;
        bool is_sig = pdf_name_eq(ctx, pdf_dict_get_inheritable(ctx, cur, PDF_NAME(FT)), PDF_NAME(Sig));
        if (!is_field) {
            c.kind = ChangeKind::FormFill;
            const char *look[] = { _("field appearance or resources (object added)"),
                                   _("field appearance or resources (object removed)"),
                                   _("field appearance or resources (object modified)") };
            c.what = look[st];
        } else if (!before) {

            c.kind = is_sig ? ChangeKind::Signature : ChangeKind::Forbidden;
            if (is_sig && is_timestamp_field(ctx, cur))
                c.kind = ChangeKind::Extension;
            c.what = fmt(is_sig ? _("signature field added \"%s\"") : _("form field added \"%s\""),
                         { field_name(ctx, cur) });
        } else if (after) {
            std::vector<std::string> keys = changed_keys(ctx, before, after);
            std::string name = field_name(ctx, cur);
            c.what = fmt(_("field \"%s\": %s"), { name, join(keys) });

            if (keys_within(keys, { "V", "I", "RV", "AS", "AP", "MK", "Kids" })) {
                c.kind = is_sig ? ChangeKind::Signature : ChangeKind::FormFill;
                if (!is_sig && lock.locks(name)) {
                    c.kind = ChangeKind::Forbidden;
                    c.what = fmt(_("field \"%s\": %s (field locked by this signature)"), { name, join(keys) });
                }
            }
        } else {
            c.what = fmt(_("form field removed \"%s\""), { field_name(ctx, before) });
        }
    } else if (rf.names_ap.has(num) || (!after && rs.names_ap.has(num))) {
        c.kind = ChangeKind::Annotation;
        c.what = _("named appearances for annotations (/Names /AP)");
    } else if (rf.annots.has(num) || rs.annots.has(num)) {
        c.kind = ChangeKind::Annotation;
        const char *sub = pdf_to_name(ctx, pdf_dict_get(ctx, cur, PDF_NAME(Subtype)));
        const char *annot[] = { _("annotation /%s added"), _("annotation /%s removed"), _("annotation /%s modified") };
        c.what = *sub ? fmt(annot[st], { sub }) : std::string(_("appearance of an annotation"));
    } else if (num == rf.info || num == rs.info || num == rf.metadata || num == rs.metadata) {
        c.kind = ChangeKind::Metadata;
        c.what = _("document metadata");
    } else if (!rf.any.has(num)) {
        c.kind = ChangeKind::Unused;
        const char *unused[] = { _("unused object added"), _("unused object removed"), _("unused object modified") };
        c.what = unused[st];
    } else {
        const char *other[] = { _("object with no recognized role (added)"),
                                _("object with no recognized role (removed)"),
                                _("object with no recognized role (modified)") };
        c.what = other[st];
    }
    pdf_drop_obj(ctx, before);
    pdf_drop_obj(ctx, after);
    return c;
}

fz_buffer *read_range(fz_context *ctx, pdf_document *doc, int64_t ofs, size_t len)
{
    fz_buffer *buf = nullptr;
    fz_var(buf);
    fz_try(ctx) {
        buf = fz_new_buffer(ctx, len ? len : 1);
        fz_seek(ctx, doc->file, ofs, SEEK_SET);
        size_t got = fz_read(ctx, doc->file, buf->data, len);
        buf->len = got;
    }
    fz_catch(ctx) {
        fz_drop_buffer(ctx, buf);
        buf = nullptr;
    }
    return buf;
}

pdf_document *open_prefix(fz_context *ctx, pdf_document *doc, int64_t end)
{
    if (end <= 0 || end > doc->file_size)
        return nullptr;
    fz_buffer *prefix = read_range(ctx, doc, 0, (size_t)end);
    if (!prefix || (int64_t)prefix->len != end) {
        fz_drop_buffer(ctx, prefix);
        return nullptr;
    }
    pdf_document *sdoc = nullptr;
    fz_stream *stm = nullptr;
    fz_var(stm);
    fz_try(ctx) {
        stm = fz_open_buffer(ctx, prefix);
        sdoc = pdf_open_document_with_stream(ctx, stm);
    }
    fz_always(ctx) {
        fz_drop_stream(ctx, stm);
        fz_drop_buffer(ctx, prefix);
    }
    fz_catch(ctx)
        sdoc = nullptr;
    return sdoc;
}

int count_pages_safe(fz_context *ctx, pdf_document *doc)
{
    int n = -1;
    fz_var(n);
    fz_try(ctx)
        n = pdf_count_pages(ctx, doc);
    fz_catch(ctx)
        n = -1;
    return n;
}

}

const char *change_kind_label(ChangeKind k)
{
    switch (k) {
    case ChangeKind::Extension: return "PAdES extension";
    case ChangeKind::Signature: return "signature";
    case ChangeKind::FormFill: return "form filling";
    case ChangeKind::Annotation: return "annotation";
    case ChangeKind::Metadata: return "metadata";
    case ChangeKind::Unused: return "unused";
    case ChangeKind::Forbidden: return "NOT ALLOWED";
    }
    return "?";
}

RevisionReport analyze_revisions(fz_context *ctx, pdf_document *doc, pdf_obj *field, int64_t signed_end)
{
    RevisionReport rep;
    pdf_obj *sig = pdf_dict_get(ctx, field, PDF_NAME(V));
    rep.docmdp = docmdp_level(ctx, sig);

    int64_t tail_len = doc->file_size - signed_end;
    if (tail_len <= 0) {
        rep.analyzed = true;
        return rep;
    }
    if (tail_len <= 4096) {
        fz_buffer *tail = read_range(ctx, doc, signed_end, (size_t)tail_len);
        bool blank = tail != nullptr;
        for (size_t i = 0; blank && i < tail->len; i++)
            blank = strchr(" \t\r\n", tail->data[i]) && tail->data[i];
        fz_drop_buffer(ctx, tail);
        if (blank) {
            rep.analyzed = true;
            return rep;
        }
    }
    rep.trailing_data = true;

    if (pdf_was_repaired(ctx, doc)) {

        rep.error = _("the document is damaged and was rebuilt when opened");
        return rep;
    }
    pdf_document *sdoc = open_prefix(ctx, doc, signed_end);
    if (!sdoc || pdf_was_repaired(ctx, sdoc) || count_pages_safe(ctx, sdoc) < 0) {
        rep.error = _("the signed revision does not open as a PDF on its own");
        pdf_drop_document(ctx, sdoc);
        return rep;
    }

    Roles rs = compute_roles(ctx, sdoc), rf = compute_roles(ctx, doc);
    if (rs.root != rf.root)
        rep.changes.push_back({ rf.root, ChangeKind::Forbidden, _("the document catalog was replaced") });
    Lock lock = field_lock(ctx, field);
    int sig_num = pdf_to_num(ctx, sig);

    int n = std::max(pdf_xref_len(ctx, sdoc), pdf_xref_len(ctx, doc));
    for (int num = 1; num < n; num++) {
        if (entry_same(ctx, sdoc, doc, num))
            continue;
        bool in_s = entry_type(ctx, sdoc, num) != 'f', in_f = entry_type(ctx, doc, num) != 'f';
        if (in_s && in_f && same_content(ctx, sdoc, doc, num))
            continue;

        if (in_f && !rf.any.has(num) && !rs.any.has(num)) {
            pdf_obj *o = load(ctx, doc, num);
            const char *type = pdf_to_name(ctx, pdf_dict_get(ctx, o, PDF_NAME(Type)));
            bool container = !strcmp(type, "ObjStm") || !strcmp(type, "XRef");
            pdf_drop_obj(ctx, o);
            if (container)
                continue;
        }
        rep.changes.push_back(classify(ctx, num, sdoc, doc, rs, rf, sig_num, lock));
    }
    pdf_drop_document(ctx, sdoc);

    rep.analyzed = true;
    for (const Change &c : rep.changes)
        rep.permitted = rep.permitted && allowed_by(c.kind, rep.docmdp);
    return rep;
}
