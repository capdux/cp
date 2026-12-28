// Origin: Ported from _ref/blood/pkg/ui/a11y.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Accessibility core vocabulary: 14 semantic roles (with macOS AX / Win UIA / Linux AT-SPI
// mappings), 6 state flags, 64-byte C ABI `A11yNode`, `Sem`, `SemTree`, `TreeUpdate`, live-region
// announcements, exact f64 clip/origin stacks, and declaration/shown inputs. Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Id, NO_KEY, NO_NODE, Rect, clipTo, emptyClip, finiteRect, isFiniteF32, isNoClip, nonnegF32,
} from "./gpu/abi.cp";
import { innerClipBox } from "./gpu/paint.cp";
import { NodeKind } from "./gpu/encodePrimitives.cp";
import { Style } from "./style.cp";
import { IdIndex } from "./slab/motion.cp";

// --- State Flags, Mark Discriminants & Limits ---

pub const CHECKED: u8 = 1;
pub const EXPANDED: u8 = 2;
pub const SELECTED: u8 = 4;
pub const DISABLED: u8 = 8;
pub const SELECTABLE: u8 = 16;
pub const READ_ONLY: u8 = 32;
pub const LIVE_POLITE_FLAG: u8 = 64;
pub const LIVE_ASSERTIVE_FLAG: u8 = 128;

pub const MARK_RADIO: u8 = 1;
pub const MARK_IMAGE: u8 = 2;
pub const MARK_LIVE_POLITE: u8 = 3;
pub const MARK_CLICK_LABEL: u8 = 4;
pub const MARK_RANGE: u8 = 5;
pub const MARK_RANGE_ADJ: u8 = 6;
pub const MARK_SLIDER: u8 = 7;
pub const MARK_TRAVERSAL: u8 = 8;
pub const MARK_FOCUS_REQ: u8 = 9;
pub const MARK_PANE_TITLE: u8 = 10;
pub const MARK_LOCALE: u8 = 11;
pub const MARK_LABEL: u8 = 12;
pub const MARK_LIVE_ASSERTIVE: u8 = 13;

pub const FNV_BASIS: u64 = 14695981039346656037;
pub const FNV_PRIME: u64 = 1099511628211;
pub const A11Y_CLIP_STACK_CAP: usize = 32;
pub const A11Y_ORIGIN_CAP: usize = 128;
pub const A11Y_DERIVED_LABEL_MAX_BYTES: usize = 512;
pub const A11Y_STACK_PROBE_MIN: usize = 16;

// --- 14 Semantic Roles & Platform Bridge Mappings ---

/// Screen-reader role (`UI_A11Y_ROLE_*` 0..=13).
pub enum Role: u8 {
    Group = 0, Grid = 1, ScrollView = 2, List = 3, ListItem = 4, Heading = 5, Label = 6,
    Button = 7, TextField = 8, Switch = 9, Dialog = 10, Embed = 11, RadioButton = 12, Image = 13,

    fn raw(): u8 { return (@intFromEnum(_)) as u8; }

    static fn fromRaw(v: u8): Role? {
        switch (v) {
            0 => return Role.Group, 1 => return Role.Grid, 2 => return Role.ScrollView,
            3 => return Role.List, 4 => return Role.ListItem, 5 => return Role.Heading,
            6 => return Role.Label, 7 => return Role.Button, 8 => return Role.TextField,
            9 => return Role.Switch, 10 => return Role.Dialog, 11 => return Role.Embed,
            12 => return Role.RadioButton, 13 => return Role.Image, else => return null,
        }
    }

    fn name(): string {
        switch (_) {
            .Group => return "group", .Grid => return "grid", .ScrollView => return "scroll area",
            .List => return "list", .ListItem => return "list item", .Heading => return "heading",
            .Label => return "text", .Button => return "button", .TextField => return "text field",
            .Switch => return "switch", .Dialog => return "dialog", .Embed => return "embed",
            .RadioButton => return "radio button", .Image => return "image",
        }
    }

    fn axRoleName(): string {
        switch (_) {
            .Group => return "AXGroup", .Grid => return "AXGrid", .ScrollView => return "AXScrollArea",
            .List => return "AXList", .ListItem => return "AXRow", .Heading => return "AXHeading",
            .Label => return "AXStaticText", .Button => return "AXButton", .TextField => return "AXTextField",
            .Switch => return "AXCheckBox", .Dialog => return "AXSheet", .Embed => return "AXGroup",
            .RadioButton => return "AXRadioButton", .Image => return "AXImage",
        }
    }

    fn uiaControlTypeId(): u32 {
        switch (_) {
            .Group => return 50026, .Grid => return 50036, .ScrollView => return 50033,
            .List => return 50008, .ListItem => return 50007, .Heading => return 50020,
            .Label => return 50020, .Button => return 50000, .TextField => return 50004,
            .Switch => return 50002, .Dialog => return 50032, .Embed => return 50033,
            .RadioButton => return 50013, .Image => return 50006,
        }
    }

    fn atspiRoleName(): string {
        switch (_) {
            .Group => return "panel", .Grid => return "table", .ScrollView => return "scroll-pane",
            .List => return "list", .ListItem => return "list-item", .Heading => return "heading",
            .Label => return "label", .Button => return "push-button", .TextField => return "text",
            .Switch => return "toggle-button", .Dialog => return "dialog", .Embed => return "embedded",
            .RadioButton => return "radio-button", .Image => return "image",
        }
    }

    fn derivesName(): bool {
        switch (_) {
            .Button, .Switch, .RadioButton, .ListItem, .Heading => return true,
            else => return false,
        }
    }

    fn isFocusableRole(): bool {
        switch (_) {
            .Button, .TextField, .Switch, .RadioButton, .ListItem, .ScrollView, .Dialog => return true,
            else => return false,
        }
    }
}

// --- 64-Byte C ABI Wire Node (`A11yNode`) & `Sem` ---

/// C ABI semantic node matching `UiA11yNode` in `ui_host_abi.h`: 64 bytes, align 8, zero padding.
pub @c struct A11yNode {
    id: u64, parent: u64,
    x: f32, y: f32, w: f32, h: f32,
    label_at: u32, label_len: u32, value_at: u32, value_len: u32,
    pos_in_set: u32, set_size: u32,
    role: u8, flags: u8, reserved: u16, pad: u32,

    fn eql(other: A11yNode): bool {
        return _.id == other.id && _.parent == other.parent
            && _.x == other.x && _.y == other.y && _.w == other.w && _.h == other.h
            && _.label_at == other.label_at && _.label_len == other.label_len
            && _.value_at == other.value_at && _.value_len == other.value_len
            && _.pos_in_set == other.pos_in_set && _.set_size == other.set_size
            && _.role == other.role && _.flags == other.flags
            && _.reserved == other.reserved && _.pad == other.pad;
    }
}

@inline pub fn clampU32(v: u64): u32 { return if (v > 4294967295) 4294967295 else (v as u32); }

/// Semantic node with parent-relative bounds, FNV-1a label/value hashes, and list set position.
pub struct Sem {
    id: Id = NO_KEY, parent: Id = NO_KEY, role: Role = Role.Group,
    label_at: u32 = 0, label_len: u32 = 0, label: u64 = FNV_BASIS,
    value_at: u32 = 0, value_len: u32 = 0, value: u64 = FNV_BASIS,
    flags: u8 = 0, pos_in_set: u64 = 0, set_size: u64 = 0, bounds: Rect = Rect{},

    fn hasFlag(bit: u8): bool { return (_.flags & bit) != 0; }
    fn isChecked(): bool { return (_.flags & CHECKED) != 0; }
    fn isExpanded(): bool { return (_.flags & EXPANDED) != 0; }
    fn isSelected(): bool { return (_.flags & SELECTED) != 0; }
    fn isDisabled(): bool { return (_.flags & DISABLED) != 0; }
    fn isSelectable(): bool { return (_.flags & SELECTABLE) != 0; }
    fn isReadOnly(): bool { return (_.flags & READ_ONLY) != 0; }

    fn toAbi(rebased_label_at: u32, rebased_value_at: u32): A11yNode {
        return A11yNode{
            id: _.id.bits, parent: _.parent.bits,
            x: _.bounds.x, y: _.bounds.y, w: _.bounds.w, h: _.bounds.h,
            label_at: rebased_label_at, label_len: _.label_len,
            value_at: rebased_value_at, value_len: _.value_len,
            pos_in_set: clampU32(_.pos_in_set), set_size: clampU32(_.set_size),
            role: _.role.raw(), flags: _.flags, reserved: 0, pad: 0,
        };
    }
}

@inline pub fn sameSem(a: Sem, b: Sem): bool {
    return a.parent.eql(b.parent) && a.role == b.role && a.label == b.label && a.value == b.value
        && a.flags == b.flags && a.pos_in_set == b.pos_in_set && a.set_size == b.set_size
        && a.bounds.eql(b.bounds);
}

// --- Hashing & Byte-Packing ---

pub fn fnv1aFrom(basis: u64, data: []const u8): u64 {
    let h: u64 = basis;
    let i: usize = 0;
    while (i < data.len) : (i += 1) { h = (h ^ (data[i] as u64)) *% FNV_PRIME; }
    return h;
}

pub fn textHash(bytes: []const u8, at: u32, len: u32): u64 {
    if (len == 0) return FNV_BASIS;
    const start: usize = at as usize;
    const n: usize = len as usize;
    if (start <= bytes.len && n <= bytes.len - start) return fnv1aFrom(FNV_BASIS, bytes[start..start + n]);
    return FNV_BASIS;
}

pub fn utf8Floor(src: []const u8, start: usize, max_len: usize): usize {
    let n: usize = max_len;
    while (n > 0 && start + n < src.len && (src[start + n] & 0xC0) == 0x80) { n -= 1; }
    return n;
}

pub struct PackedSpan { at: u32 = 0, len: u32 = 0 }

pub fn packBytes(dst: *OwnedBytes, src: []const u8, at: u32, len: u32): PackedSpan ! RaiiColError {
    if (len == 0) return PackedSpan{ at: 0, len: 0 };
    const start: usize = at as usize;
    const n: usize = len as usize;
    const dst_len: usize = dst.len;
    if (start > src.len || n > src.len - start || dst_len > 4294967295 || n > 4294967295 - dst_len) {
        return PackedSpan{ at: 0, len: 0 };
    }
    const rebased: u32 = dst_len as u32;
    dst.appendSlice(src[start..start + n])?;
    return PackedSpan{ at: rebased, len: len };
}

pub fn packSlice(
    src_nodes: []const Sem, src_bytes: []const u8, nodes: *ManagedVec<A11yNode>, bytes: *OwnedBytes,
): void ! RaiiColError {
    let k: usize = 0;
    while (k < src_nodes.len) : (k += 1) {
        const s = src_nodes[k];
        const lspan = packBytes(bytes, src_bytes, s.label_at, s.label_len)?;
        const vspan = packBytes(bytes, src_bytes, s.value_at, s.value_len)?;
        let node = s.toAbi(lspan.at, vspan.at);
        node.label_len = lspan.len;
        node.value_len = vspan.len;
        nodes.push(node)?;
    }
}

// --- Live-Region Announcements ---

pub enum LivePoliteness: u8 { Off = 0, Polite = 1, Assertive = 2 }

pub struct LiveAnnouncement {
    node_id: Id = NO_KEY, politeness: LivePoliteness = LivePoliteness.Polite,
    text_at: u32 = 0, text_len: u32 = 0, text_hash: u64 = FNV_BASIS, seq: u64 = 0,
}

/// Strict-RAII live-region announcement queue with assertive preemption and deduplication.
pub struct LiveAnnouncer {
    items: ManagedVec<LiveAnnouncement>, bytes: OwnedBytes, next_seq: u64 = 1,

    static fn init(alloc: std.mem.Allocator): LiveAnnouncer {
        return LiveAnnouncer{ items: ManagedVec<LiveAnnouncement>.init(alloc), bytes: OwnedBytes.init(alloc), next_seq: 1 };
    }

    fn clear(*_) { _.items.clearRetainingCapacity(); _.bytes.clearRetainingCapacity(); }
    fn len(): usize { return _.items.len; }
    fn isEmpty(): bool { return _.items.len == 0; }

    fn textAt(idx: usize): []const u8 {
        if (idx >= _.items.len) return "";
        const it = _.items.buf[idx];
        const start: usize = it.text_at as usize;
        const n: usize = it.text_len as usize;
        if (start <= _.bytes.len && n <= _.bytes.len - start) return _.bytes.asSlice()[start..start + n];
        return "";
    }

    fn push(*_, node_id: Id, politeness: LivePoliteness, text: []const u8): void ! RaiiColError {
        if (politeness == LivePoliteness.Off || text.len == 0) return;
        const h = fnv1aFrom(FNV_BASIS, text);
        if (_.items.len > 0) {
            const last = _.items.buf[_.items.len - 1];
            if (last.node_id.eql(node_id) && last.politeness == politeness && last.text_hash == h) return;
        }
        if (politeness == LivePoliteness.Assertive) {
            let w: usize = 0;
            let r: usize = 0;
            while (r < _.items.len) : (r += 1) {
                if (_.items.buf[r].politeness == LivePoliteness.Assertive) {
                    _.items.buf[w] = _.items.buf[r];
                    w += 1;
                }
            }
            _.items.truncate(w);
        }
        const at_usize = _.bytes.len;
        if (at_usize > 4294967295 || text.len > 4294967295 - at_usize) return;
        _.bytes.appendSlice(text)?;
        const seq = _.next_seq;
        _.next_seq += 1;
        _.items.push(LiveAnnouncement{
            node_id: node_id, politeness: politeness, text_at: at_usize as u32,
            text_len: text.len as u32, text_hash: h, seq: seq,
        })?;
    }

    fn deinit(*_) { _.items.~init(); _.bytes.~init(); }
    ~init() { _.deinit(); }
}

// --- SemTree & TreeUpdate ---

pub struct SemTree {
    nodes: ManagedVec<Sem>, ids: ManagedVec<Id>, bytes: OwnedBytes, index: IdIndex,

    static fn init(alloc: std.mem.Allocator, cap: usize): SemTree ! RaiiColError {
        let nodes = ManagedVec<Sem>.init(alloc);
        let ids = ManagedVec<Id>.init(alloc);
        let bytes = OwnedBytes.init(alloc);
        let index = IdIndex.init(alloc, cap)?;
        let ok = false;
        defer if (!ok) { nodes.~init(); ids.~init(); bytes.~init(); index.~init(); }
        if (cap > 0) { nodes.reserve(cap)?; ids.reserve(cap)?; bytes.reserve(cap * 16 + 256)?; }
        ok = true;
        return SemTree{ nodes: move nodes, ids: move ids, bytes: move bytes, index: move index };
    }

    fn nameBytes(): []const u8 { return _.bytes.asSlice(); }
    fn len(): usize { return _.nodes.len; }
    fn find(id: Id): usize? { return _.index.find(_.ids.asSlice(), id); }
    fn seal(*_): void ! RaiiColError { _.index.fill(_.ids.asSlice())?; }

    fn clear(*_) {
        _.nodes.clearRetainingCapacity(); _.ids.clearRetainingCapacity();
        _.bytes.clearRetainingCapacity(); _.index.clearSlots();
    }

    fn labelSlice(s: Sem): []const u8 {
        const start: usize = s.label_at as usize;
        const n: usize = s.label_len as usize;
        return if (n == 0 || start > _.bytes.len || n > _.bytes.len - start) "" else _.bytes.asSlice()[start..start + n];
    }

    fn valueSlice(s: Sem): []const u8 {
        const start: usize = s.value_at as usize;
        const n: usize = s.value_len as usize;
        return if (n == 0 || start > _.bytes.len || n > _.bytes.len - start) "" else _.bytes.asSlice()[start..start + n];
    }

    fn putText(*_, src: []const u8, at: u32, byte_len: u32): PackedSpan ! RaiiColError {
        return packBytes(*_.bytes, src, at, byte_len);
    }

    fn deinit(*_) { _.nodes.~init(); _.ids.~init(); _.bytes.~init(); _.index.~init(); }
    ~init() { _.deinit(); }
}

pub struct TreeUpdate {
    nodes: ManagedVec<Sem>, removed: ManagedVec<Id>, focus: Id? = null, announcements: LiveAnnouncer,

    static fn init(alloc: std.mem.Allocator, cap: usize): TreeUpdate ! RaiiColError {
        let nodes = ManagedVec<Sem>.init(alloc);
        let removed = ManagedVec<Id>.init(alloc);
        let ok = false;
        defer if (!ok) { nodes.~init(); removed.~init(); }
        if (cap > 0) { nodes.reserve(cap)?; removed.reserve(cap)?; }
        ok = true;
        return TreeUpdate{ nodes: move nodes, removed: move removed, focus: null, announcements: LiveAnnouncer.init(alloc) };
    }

    fn clear(*_) { _.nodes.clearRetainingCapacity(); _.removed.clearRetainingCapacity(); _.focus = null; _.announcements.clear(); }
    fn isEmpty(): bool { return _.nodes.len == 0 && _.removed.len == 0 && _.focus == null && _.announcements.isEmpty(); }
    fn size(): usize { return _.nodes.len + _.removed.len + (if (_.focus != null) 1 else 0) + _.announcements.len(); }

    fn removes(id: Id): bool {
        let i: usize = 0;
        while (i < _.removed.len) : (i += 1) { if (_.removed.buf[i].eql(id)) return true; }
        return false;
    }

    fn deinit(*_) { _.nodes.~init(); _.removed.~init(); _.announcements.~init(); }
    ~init() { _.deinit(); }
}

// --- Seat, OverlayBackdrop, Exact f64 Clip Stack & Origin Stack ---

pub struct RowSeat { pos: u64 = 0, total: u64 = 0 }
pub enum Seat { Plain, Row: RowSeat, Header }
pub struct OverlayBackdrop { at: usize = 0, end: usize = 0, cover: Rect = Rect{} }

pub struct A11yClipEdges {
    x0: f64 = 0.0, y0: f64 = 0.0, x1: f64 = 0.0, y1: f64 = 0.0, empty: bool = true,

    static fn fromRect(r: Rect): A11yClipEdges {
        if (!finiteRect(r) || !(r.w > 0.0 && r.h > 0.0)) return A11yClipEdges{ empty: true };
        const x0: f64 = r.x as f64; const y0: f64 = r.y as f64;
        const x1: f64 = x0 + (r.w as f64); const y1: f64 = y0 + (r.h as f64);
        if (!(x1 > x0 && y1 > y0)) return A11yClipEdges{ empty: true };
        return A11yClipEdges{ x0: x0, y0: y0, x1: x1, y1: y1, empty: false };
    }

    static fn intersect(a: A11yClipEdges, b: A11yClipEdges): A11yClipEdges {
        if (a.empty || b.empty) return A11yClipEdges{ empty: true };
        const x0 = if (a.x0 > b.x0) a.x0 else b.x0;
        const y0 = if (a.y0 > b.y0) a.y0 else b.y0;
        const x1 = if (a.x1 < b.x1) a.x1 else b.x1;
        const y1 = if (a.y1 < b.y1) a.y1 else b.y1;
        if (!(x1 > x0 && y1 > y0)) return A11yClipEdges{ empty: true };
        return A11yClipEdges{ x0: x0, y0: y0, x1: x1, y1: y1, empty: false };
    }

    fn toRect(): Rect {
        if (_.empty) return emptyClip();
        const w: f32 = @floatCast(_.x1 - _.x0);
        const h: f32 = @floatCast(_.y1 - _.y0);
        if (isFiniteF32(w) && isFiniteF32(h) && w > 0.0 && h > 0.0) {
            return Rect{ x: @floatCast(_.x0), y: @floatCast(_.y0), w: w, h: h };
        }
        return emptyClip();
    }

    fn containsTol(inner: A11yClipEdges): bool {
        return !_.empty && !inner.empty
            && inner.x0 >= _.x0 - 1.0 && inner.y0 >= _.y0 - 1.0
            && inner.x1 <= _.x1 + 1.0 && inner.y1 <= _.y1 + 1.0;
    }
}

pub struct A11yClipFrame { end: usize = 0, edges: A11yClipEdges = A11yClipEdges{}, has_clip: bool = false }

pub struct A11yClipStack {
    frames: [32]A11yClipFrame = [A11yClipFrame{}; 32], sp: usize = 0, overflow_until: usize = 0,

    fn popTo(*_, i: usize) { while (_.sp > 0 && _.frames[_.sp - 1].end <= i) { _.sp -= 1; } }

    fn pushScroll(*_, i: usize, end: usize) {
        if (end <= i + 1) return;
        if (i < _.overflow_until) { if (end > _.overflow_until) _.overflow_until = end; return; }
        if (_.sp == 0 || !_.frames[_.sp - 1].has_clip) return;
        if (_.sp < A11Y_CLIP_STACK_CAP) {
            _.frames[_.sp] = A11yClipFrame{ end: end, edges: A11yClipEdges{}, has_clip: false };
            _.sp += 1;
        } else if (end > _.overflow_until) { _.overflow_until = end; }
    }

    fn pushClip(*_, inner_clip: Rect, i: usize, end: usize) {
        if (end <= i + 1) return;
        if (i < _.overflow_until || _.sp >= A11Y_CLIP_STACK_CAP) {
            if (end > _.overflow_until) _.overflow_until = end;
            return;
        }
        const own = A11yClipEdges.fromRect(inner_clip);
        const next = if (_.sp > 0 && _.frames[_.sp - 1].has_clip) A11yClipEdges.intersect(_.frames[_.sp - 1].edges, own) else own;
        _.frames[_.sp] = A11yClipFrame{ end: end, edges: next, has_clip: true };
        _.sp += 1;
    }
}

pub struct A11yOriginFrame { id: Id = NO_KEY, node: u32 = 0, end: u32 = 0, x: f32 = 0.0, y: f32 = 0.0 }

pub struct A11yOriginStack {
    frames: [128]A11yOriginFrame = [A11yOriginFrame{}; 128],
    sp: usize = 0, overflow_until: usize = 0, overflow_base: usize = 0,

    fn popTo(*_, i: usize) { while (_.sp > 0 && (_.frames[_.sp - 1].end as usize) <= i) { _.sp -= 1; } }
}

pub struct A11yVisibleText {
    owner: u32 = NO_NODE, text_at: u32 = 0, text_len: u32 = 0,
    next_owned: u32 = NO_NODE, edges: A11yClipEdges = A11yClipEdges{},
}

pub struct A11yPendingName {
    sem_ix: u32 = 0, owner_limit: u32 = NO_NODE, stack_lo: u32 = 0, stack_hi: u32 = 0,
    own_first: u32 = NO_NODE, own_last: u32 = NO_NODE, edges: A11yClipEdges = A11yClipEdges{},
}

pub struct A11yOwnerFrame { node: u32 = 0, end: u32 = 0, pending_ix: u32 = NO_NODE }
pub struct A11yStackFrame { node: u32 = 0, end: u32 = 0, text_start: usize = 0 }
pub enum NodeVis { Hidden, Skipped, Visible: Rect }

// --- Declaration / Shown / Ephemera Inputs ---

pub struct A11yMark {
    node: u32 = 0, extra: u8 = 0, flags: u8 = 0,
    is_switch: bool = false, is_dialog: bool = false, is_heading: bool = false,
    multiline_field: bool = false, decorative: bool = false, draggable: bool = false,
    has_right_click: bool = false, input_mask: u16 = 0,
    has_field_label: bool = false, field_label_at: u32 = 0, field_label_len: u32 = 0,
    value_at: u32 = 0, value_len: u32 = 0, aux0: u32 = 0, aux1: u32 = 0, aux2: u32 = 0,
}

pub struct A11yListMeta { first: u64 = 0, end: u64 = 0, count: u64 = 0, has_sticky: bool = false }

pub struct A11yDeclInput {
    id: ManagedVec<Id>, kind: ManagedVec<NodeKind>, parent: ManagedVec<u32>, end: ManagedVec<u32>,
    has_msg: ManagedVec<bool>, clips_child: ManagedVec<bool>, secondary_only: ManagedVec<bool>,
    modal_backdrop: ManagedVec<bool>, text_at: ManagedVec<u32>, text_len: ManagedVec<u32>,
    bytes: OwnedBytes, marks: ManagedVec<A11yMark>, lists: ManagedVec<A11yListMeta>,
    has_overlay: bool = false, has_routes: bool = true,

    static fn init(alloc: std.mem.Allocator): A11yDeclInput {
        return A11yDeclInput{
            id: ManagedVec<Id>.init(alloc), kind: ManagedVec<NodeKind>.init(alloc),
            parent: ManagedVec<u32>.init(alloc), end: ManagedVec<u32>.init(alloc),
            has_msg: ManagedVec<bool>.init(alloc), clips_child: ManagedVec<bool>.init(alloc),
            secondary_only: ManagedVec<bool>.init(alloc), modal_backdrop: ManagedVec<bool>.init(alloc),
            text_at: ManagedVec<u32>.init(alloc), text_len: ManagedVec<u32>.init(alloc),
            bytes: OwnedBytes.init(alloc), marks: ManagedVec<A11yMark>.init(alloc),
            lists: ManagedVec<A11yListMeta>.init(alloc),
        };
    }

    fn len(): usize { return _.id.len; }
    fn clipsChildren(i: usize): bool { return if (i < _.clips_child.len) _.clips_child.buf[i] else false; }
    fn isSecondaryOnly(i: usize): bool { return if (i < _.secondary_only.len) _.secondary_only.buf[i] else false; }
    fn isModalBackdrop(i: usize): bool { return if (i < _.modal_backdrop.len) _.modal_backdrop.buf[i] else false; }

    fn clear(*_) {
        _.id.clearRetainingCapacity(); _.kind.clearRetainingCapacity(); _.parent.clearRetainingCapacity();
        _.end.clearRetainingCapacity(); _.has_msg.clearRetainingCapacity(); _.clips_child.clearRetainingCapacity();
        _.secondary_only.clearRetainingCapacity(); _.modal_backdrop.clearRetainingCapacity();
        _.text_at.clearRetainingCapacity(); _.text_len.clearRetainingCapacity();
        _.bytes.clearRetainingCapacity(); _.marks.clearRetainingCapacity(); _.lists.clearRetainingCapacity();
        _.has_overlay = false; _.has_routes = true;
    }

    fn findId(target: Id): usize? {
        let i: usize = 0;
        while (i < _.id.len) : (i += 1) { if (_.id.buf[i].eql(target)) return i; }
        return null;
    }

    fn pushBytes(*_, text: []const u8): PackedSpan ! RaiiColError {
        if (text.len == 0) return PackedSpan{ at: 0, len: 0 };
        const at: u32 = _.bytes.len as u32;
        _.bytes.appendSlice(text)?;
        return PackedSpan{ at: at, len: text.len as u32 };
    }

    fn pushNode(
        *_, id: Id, kind: NodeKind, parent: u32, end_idx: u32, clickable: bool, text: []const u8, clips: bool,
    ): u32 ! RaiiColError {
        const idx: u32 = _.id.len as u32;
        const span = _.pushBytes(text)?;
        _.id.push(id)?; _.kind.push(kind)?; _.parent.push(parent)?; _.end.push(end_idx)?;
        _.has_msg.push(clickable)?; _.clips_child.push(clips)?; _.secondary_only.push(false)?;
        _.modal_backdrop.push(false)?; _.text_at.push(span.at)?; _.text_len.push(span.len)?;
        return idx;
    }

    fn deinit(*_) {
        _.id.~init(); _.kind.~init(); _.parent.~init(); _.end.~init();
        _.has_msg.~init(); _.clips_child.~init(); _.secondary_only.~init(); _.modal_backdrop.~init();
        _.text_at.~init(); _.text_len.~init(); _.bytes.~init(); _.marks.~init(); _.lists.~init();
    }
    ~init() { _.deinit(); }
}

pub struct A11yShownInput {
    id: ManagedVec<Id>, presented: ManagedVec<Rect>, clip: ManagedVec<Rect>,
    alpha: ManagedVec<f32>, style: ManagedVec<Style>, viewport: Rect = Rect{},
    moving: bool = false, scrolling: bool = false, bounds_settled: bool = false,

    static fn init(alloc: std.mem.Allocator): A11yShownInput {
        return A11yShownInput{
            id: ManagedVec<Id>.init(alloc), presented: ManagedVec<Rect>.init(alloc),
            clip: ManagedVec<Rect>.init(alloc), alpha: ManagedVec<f32>.init(alloc),
            style: ManagedVec<Style>.init(alloc),
        };
    }

    fn liveRowLen(): usize {
        let n = _.id.len;
        if (_.presented.len < n) n = _.presented.len;
        if (_.clip.len < n) n = _.clip.len;
        if (_.alpha.len < n) n = _.alpha.len;
        if (_.style.len < n) n = _.style.len;
        return n;
    }

    fn clear(*_) {
        _.id.clearRetainingCapacity(); _.presented.clearRetainingCapacity();
        _.clip.clearRetainingCapacity(); _.alpha.clearRetainingCapacity();
        _.style.clearRetainingCapacity(); _.moving = false; _.scrolling = false; _.bounds_settled = false;
    }

    fn pushRow(*_, id: Id, rect: Rect, clip_r: Rect, alpha_v: f32, st: Style): void ! RaiiColError {
        _.id.push(id)?; _.presented.push(rect)?; _.clip.push(clip_r)?; _.alpha.push(alpha_v)?; _.style.push(st)?;
    }

    fn deinit(*_) { _.id.~init(); _.presented.~init(); _.clip.~init(); _.alpha.~init(); _.style.~init(); }
    ~init() { _.deinit(); }
}

pub struct A11yEphemera { focus: Id = NO_KEY, voice: Id = NO_KEY, scroll_clock: u64 = 0 }

// --- Visibility, Clip & Role Resolution Helpers ---

pub fn isScrollOrListKind(k: NodeKind): bool {
    switch (k) { .Scroll => return true, .List _ => return true, else => return false }
}
pub fn isTextNodeKind(k: NodeKind): bool { switch (k) { .Text => return true, else => return false } }
pub fn isButtonNodeKind(k: NodeKind): bool { switch (k) { .Button => return true, else => return false } }
pub fn isStackNodeKind(k: NodeKind): bool { switch (k) { .Stack => return true, else => return false } }
pub fn isContainerKind(k: NodeKind): bool {
    switch (k) {
        .Row _ => return true,
        .Col _ => return true,
        .Stack => return true,
        .Grid _ => return true,
        .Scroll => return true,
        .List _ => return true,
        else => return false,
    }
}

pub fn roleOf(k: NodeKind, seat: Seat, clickable: bool): Role? {
    switch (seat) {
        .Header => return Role.Heading,
        .Row _ => return Role.ListItem,
        .Plain => {
            if (clickable) return Role.Button;
            switch (k) {
                .Row _ => return Role.Group,
                .Col _ => return Role.Group,
                .Stack => return Role.Group,
                .Grid _ => return Role.Grid,
                .Scroll => return Role.ScrollView,
                .List _ => return Role.List,
                .Text => return Role.Label,
                .Button => return Role.Button,
                .Surface _ => return Role.Embed,
                .Spacer => return null,
                .Icon => return null,
            }
        },
    }
}

pub fn a11yClipsChildren(decl: &A11yDeclInput, i: usize): bool {
    return decl.clipsChildren(i) || isScrollOrListKind(decl.kind.buf[i]);
}

pub fn a11yInnerClipRect(shown: &A11yShownInput, i: usize): Rect {
    return if (i >= shown.liveRowLen()) emptyClip() else innerClipBox(shown.style.buf[i], shown.presented.buf[i]).rect;
}

pub fn a11yViewportOpen(shown: &A11yShownInput, i: usize, area: Rect): bool {
    const vp = clipTo(area, a11yInnerClipRect(shown, i));
    return vp.w > 0.0 && vp.h > 0.0;
}

pub fn a11yNodeRect(decl: &A11yDeclInput, shown: &A11yShownInput, i: usize): Rect {
    const raw = shown.presented.buf[i];
    if (!isTextNodeKind(decl.kind.buf[i]) || !isFiniteF32(raw.w) || !isFiniteF32(raw.h)) return raw;
    const pad = shown.style.buf[i].pad;
    const l = nonnegF32(pad.left); const t = nonnegF32(pad.top);
    const r = nonnegF32(pad.right); const b = nonnegF32(pad.bottom);
    return Rect.init(raw.x + l, raw.y + t, nonnegF32(raw.w - l - r), nonnegF32(raw.h - t - b));
}

pub fn a11yLocalArea(
    decl: &A11yDeclInput, shown: &A11yShownInput, i: usize, in_scroll: bool, in_inner_clip: bool,
): Rect {
    if (i >= shown.liveRowLen()) return emptyClip();
    const area = a11yNodeRect(decl, shown, i);
    if (!finiteRect(area) || !(area.w > 0.0 && area.h > 0.0)) return emptyClip();
    if (!in_scroll) {
        const cl = shown.clip.buf[i];
        return if (isNoClip(cl)) area else clipTo(cl, area);
    }
    if (!in_inner_clip) return area;
    let clipped = false;
    let edges = A11yClipEdges{};
    let p = decl.parent.buf[i];
    while (p != NO_NODE) {
        const px: usize = p as usize;
        if (isScrollOrListKind(decl.kind.buf[px])) break;
        if (decl.clipsChildren(px)) {
            if (!clipped) {
                edges = A11yClipEdges.fromRect(area);
                if (edges.empty) return emptyClip();
                clipped = true;
            }
            edges = A11yClipEdges.intersect(edges, A11yClipEdges.fromRect(a11yInnerClipRect(shown, px)));
            if (edges.empty) return emptyClip();
        }
        p = decl.parent.buf[px];
    }
    return if (clipped) edges.toRect() else area;
}

pub fn a11yNodeArea(
    decl: &A11yDeclInput, shown: &A11yShownInput, i: usize, in_scroll: bool, in_inner_clip: bool, clips: &A11yClipStack,
): Rect {
    if (!in_scroll) return a11yLocalArea(decl, shown, i, false, false);
    if (i < clips.overflow_until) return a11yLocalArea(decl, shown, i, true, in_inner_clip);
    if (i >= shown.liveRowLen()) return emptyClip();
    const area = a11yNodeRect(decl, shown, i);
    if (!finiteRect(area) || !(area.w > 0.0 && area.h > 0.0)) return emptyClip();
    if (clips.sp > 0 && clips.frames[clips.sp - 1].has_clip) {
        return A11yClipEdges.intersect(clips.frames[clips.sp - 1].edges, A11yClipEdges.fromRect(area)).toRect();
    }
    return area;
}

pub struct EmittedAncestor { id: Id = NO_KEY, origin: Rect = Rect{} }

pub fn a11yEmittedAncestorOverflow(
    decl: &A11yDeclInput, shown: &A11yShownInput, ids: []const Id, p: u32, origins: &A11yOriginStack,
): EmittedAncestor {
    const has_top = origins.sp > 0;
    const stop_node: u32 = if (has_top) origins.frames[origins.sp - 1].node else NO_NODE;
    const base = origins.overflow_base;
    let cur = p;
    while (cur != NO_NODE) {
        if (has_top && cur == stop_node) {
            const top = origins.frames[origins.sp - 1];
            return EmittedAncestor{ id: top.id, origin: Rect.init(top.x, top.y, 0.0, 0.0) };
        }
        const cu: usize = cur as usize;
        if (cu >= decl.id.len) break;
        const cid = decl.id.buf[cu];
        let found = false;
        let q = ids.len;
        while (q > base) { q -= 1; if (ids[q].eql(cid)) { found = true; break; } }
        if (found) {
            let in_scroll = false;
            let in_inner_clip = false;
            let anc = decl.parent.buf[cu];
            while (anc != NO_NODE) {
                const au: usize = anc as usize;
                if (isScrollOrListKind(decl.kind.buf[au])) { in_scroll = true; break; }
                if (decl.clipsChildren(au)) in_inner_clip = true;
                anc = decl.parent.buf[au];
            }
            const r = a11yLocalArea(decl, shown, cu, in_scroll, in_inner_clip);
            if (r.w > 0.0 && r.h > 0.0) return EmittedAncestor{ id: cid, origin: Rect.init(r.x, r.y, 0.0, 0.0) };
        }
        cur = decl.parent.buf[cu];
    }
    if (has_top) {
        const top = origins.frames[origins.sp - 1];
        return EmittedAncestor{ id: top.id, origin: Rect.init(top.x, top.y, 0.0, 0.0) };
    }
    return EmittedAncestor{ id: NO_KEY, origin: Rect.zero() };
}
