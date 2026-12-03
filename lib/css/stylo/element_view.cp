// lib/css/stylo/element_view.cp
// Servo Stylo-inspired DOM-agnostic ElementView & 64-bit AncestorBloomFilter
// Zero external dependencies, Pure CP

pub type ElementHandle = u32;
pub const NULL_ELEMENT: ElementHandle = 0;

pub type StrPropFn = fn (ctx: usize, el: ElementHandle): []const u8;
pub type AttrGetterFn = fn (ctx: usize, el: ElementHandle, name: []const u8): ([]const u8)?;
pub type NavFn = fn (ctx: usize, el: ElementHandle): ElementHandle;
pub type PredFn = fn (ctx: usize, el: ElementHandle): bool;

fn ev_toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn ev_isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn ev_fnv1a32Tagged(ns_tag: u8, s: []const u8): u32 {
    let h: u32 = 2166136261;
    h = (h ^ @as(u32, ns_tag)) *% 16777619;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = ev_toLowerAscii(s[i]);
        h = (h ^ @as(u32, b)) *% 16777619;
    }
    return h;
}

fn ev_maskFromHash(h: u32): u64 {
    const b1: u6 = @truncate(h & 63);
    const b2: u6 = @truncate((h >> 6) & 63);
    const one: u64 = 1;
    return (one << b1) | (one << b2);
}

/// 64-bit fast ancestor bloom filter aligned with Servo Stylo selector pruning.
/// Uses two 6-bit hash probes per token across tag/id/class/generic namespaces.
pub struct AncestorBloomFilter {
    bits: u64 = 0,

    static fn empty(): AncestorBloomFilter {
        return AncestorBloomFilter{ bits: 0 };
    }

    static fn hashToken(ns_tag: u8, s: []const u8): u32 {
        return ev_fnv1a32Tagged(ns_tag, s);
    }

    fn clear(*_) {
        _.bits = 0;
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn addHash(*_, h: u32) {
        _.bits |= ev_maskFromHash(h);
    }

    fn mightContainHash(h: u32): bool {
        const mask = ev_maskFromHash(h);
        return (_.bits & mask) == mask;
    }

    fn add(*_, s: []const u8) {
        if (s.len == 0) return;
        _.addHash(ev_fnv1a32Tagged(0, s));
    }

    fn mightContain(s: []const u8): bool {
        if (s.len == 0) return false;
        return _.mightContainHash(ev_fnv1a32Tagged(0, s));
    }

    fn addTag(*_, tag: []const u8) {
        if (tag.len == 0) return;
        _.addHash(ev_fnv1a32Tagged(1, tag));
    }

    fn mightContainTag(tag: []const u8): bool {
        if (tag.len == 0) return false;
        return _.mightContainHash(ev_fnv1a32Tagged(1, tag));
    }

    fn addId(*_, id_str: []const u8) {
        if (id_str.len == 0) return;
        _.addHash(ev_fnv1a32Tagged(2, id_str));
    }

    fn mightContainId(id_str: []const u8): bool {
        if (id_str.len == 0) return false;
        return _.mightContainHash(ev_fnv1a32Tagged(2, id_str));
    }

    fn addClass(*_, cls: []const u8) {
        if (cls.len == 0) return;
        _.addHash(ev_fnv1a32Tagged(3, cls));
    }

    fn mightContainClass(cls: []const u8): bool {
        if (cls.len == 0) return false;
        return _.mightContainHash(ev_fnv1a32Tagged(3, cls));
    }

    fn addClassList(*_, class_attr: []const u8) {
        let i: usize = 0;
        const n = class_attr.len;
        while (i < n) {
            while (i < n && ev_isAsciiSpace(class_attr[i])) : (i += 1) {}
            const start = i;
            while (i < n && !ev_isAsciiSpace(class_attr[i])) : (i += 1) {}
            if (i > start) {
                _.addClass(class_attr[start..i]);
            }
        }
    }

    fn merge(*_, other: AncestorBloomFilter) {
        _.bits |= other.bits;
    }
}

/// DOM-agnostic read-only element adapter backed by an opaque context handle
/// (`usize`, zero `anyopaque`) and a virtual function pointer table.
pub struct ElementView {
    ctx: usize = 0,
    tag_name: StrPropFn,
    id: StrPropFn,
    class_name: StrPropFn,
    get_attr: AttrGetterFn,
    parent: NavFn,
    prev_sibling: NavFn,
    next_sibling: NavFn,
    first_child: NavFn,
    is_element: PredFn,
    is_empty: PredFn,
    is_hovered: PredFn,
    is_focused: PredFn,
    is_checked: PredFn,
    is_disabled: PredFn,
    is_focus_visible: PredFn? = null,
    is_target: PredFn? = null,

    fn tagName(el: ElementHandle): []const u8 {
        if (el == NULL_ELEMENT) return "";
        return _.tag_name(_.ctx, el);
    }

    fn elementId(el: ElementHandle): []const u8 {
        if (el == NULL_ELEMENT) return "";
        return _.id(_.ctx, el);
    }

    fn className(el: ElementHandle): []const u8 {
        if (el == NULL_ELEMENT) return "";
        return _.class_name(_.ctx, el);
    }

    fn attr(el: ElementHandle, name: []const u8): ([]const u8)? {
        if (el == NULL_ELEMENT) return null;
        return _.get_attr(_.ctx, el, name);
    }

    fn parentOf(el: ElementHandle): ElementHandle {
        if (el == NULL_ELEMENT) return NULL_ELEMENT;
        return _.parent(_.ctx, el);
    }

    fn prevSiblingOf(el: ElementHandle): ElementHandle {
        if (el == NULL_ELEMENT) return NULL_ELEMENT;
        return _.prev_sibling(_.ctx, el);
    }

    fn nextSiblingOf(el: ElementHandle): ElementHandle {
        if (el == NULL_ELEMENT) return NULL_ELEMENT;
        return _.next_sibling(_.ctx, el);
    }

    fn firstChildOf(el: ElementHandle): ElementHandle {
        if (el == NULL_ELEMENT) return NULL_ELEMENT;
        return _.first_child(_.ctx, el);
    }

    fn isElement(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return false;
        return _.is_element(_.ctx, el);
    }

    fn isEmpty(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return true;
        return _.is_empty(_.ctx, el);
    }

    fn isHovered(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return false;
        return _.is_hovered(_.ctx, el);
    }

    fn isFocused(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return false;
        return _.is_focused(_.ctx, el);
    }

    fn isChecked(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return false;
        return _.is_checked(_.ctx, el);
    }

    fn isDisabled(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return false;
        return _.is_disabled(_.ctx, el);
    }

    fn isFocusVisible(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return false;
        if (f := _.is_focus_visible) {
            return f(_.ctx, el);
        }
        return _.is_focused(_.ctx, el);
    }

    fn isTarget(el: ElementHandle): bool {
        if (el == NULL_ELEMENT) return false;
        if (f := _.is_target) {
            return f(_.ctx, el);
        }
        return false;
    }

    fn hasClass(el: ElementHandle, target: []const u8): bool {
        if (el == NULL_ELEMENT || target.len == 0) return false;
        const classes = _.class_name(_.ctx, el);
        let i: usize = 0;
        const n = classes.len;
        while (i < n) {
            while (i < n && ev_isAsciiSpace(classes[i])) : (i += 1) {}
            const start = i;
            while (i < n && !ev_isAsciiSpace(classes[i])) : (i += 1) {}
            if (i > start) {
                const tok = classes[start..i];
                if (std.mem.eql(u8, tok, target)) return true;
            }
        }
        return false;
    }

    fn pushToBloom(el: ElementHandle, bloom: *AncestorBloomFilter) {
        if (el == NULL_ELEMENT) return;
        const t = _.tag_name(_.ctx, el);
        if (t.len > 0) bloom.addTag(t);
        const id_val = _.id(_.ctx, el);
        if (id_val.len > 0) bloom.addId(id_val);
        const cls_val = _.class_name(_.ctx, el);
        if (cls_val.len > 0) bloom.addClassList(cls_val);
    }
}
