// Origin: Ported from _ref/blood/pkg/ui/kit/{accordion,card,divider,select,surface,tabs}.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Shared Kit declarative UI tree, WCAG AA theme/contrast utilities, GPU FrameBuffers emission,
// and Navigation & Container widgets: Surface, Divider, Card, Accordion, Select, Menu, and Tabs.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    Color, CornerRadii, CornerShape, FrameBuffers, Id, ImageId, NO_CLIP, NO_KEY, NO_NODE,
    QUAD_CLIP_INDEX, QUAD_OVERLAY, QUAD_RECT, QUAD_SQUIRCLE, ROOT_KEY, RUN_OVERLAY, Rect, TextAlign, Theme,
    ThemeKind, CAP_ROUND, FACE_MEDIUM, FACE_REGULAR, FACE_SEMIBOLD, STROKE_ARC,
    clamp01, clipRectRounded, clipRectUniform, iconSymbol, imageInst, isFiniteF32,
    linearToSrgbU8, maxF32, minF32, nonnegF32, quad, strokeInst, textRun,
} from "../gpu/abi.cp";
import {
    Align, BoxSpec, Font, GridTrack, IconKind, IconSpec, IconTint, Insets, Size,
    Sizing, Style, StyleId,
} from "../style.cp";

// --- Accessibility Bitmask Constants (Blood `pkg/ui` parity) ---

pub const A11Y_NONE: u8 = 0;
pub const A11Y_DISABLED: u8 = 1;
pub const A11Y_SELECTABLE: u8 = 2;
pub const A11Y_SELECTED: u8 = 4;
pub const A11Y_EXPANDED: u8 = 8;
pub const A11Y_SWITCH: u8 = 16;
pub const A11Y_CHECKED: u8 = 32;
pub const A11Y_DIALOG: u8 = 64;
pub const A11Y_DECORATIVE: u8 = 128;

// --- Keyboard, Drag, Canvas Arc & Text Slide Primitives ---

pub enum KitKeyCode: u8 {
    Escape = 0, Enter = 1, Space = 2, Tab = 3, Left = 4, Right = 5, Up = 6, Down = 7,
    Home = 8, End = 9, PageUp = 10, PageDown = 11, Backspace = 12, Delete = 13,
}

pub struct KitMods {
    shift: bool = false, ctrl: bool = false, alt: bool = false, meta: bool = false,
    static fn none(): KitMods { return KitMods{}; }
    fn eql(other: KitMods): bool {
        return _.shift == other.shift && _.ctrl == other.ctrl && _.alt == other.alt && _.meta == other.meta;
    }
}

pub enum KitDragKind: u8 { Start = 0, Move = 1, End = 2, Cancel = 3 }

pub struct KitDragEvent { kind: KitDragKind = KitDragKind.Start, x: f32 = 0.0, y: f32 = 0.0, rect: Rect = Rect{} }

pub struct KitKeyRoute {
    node_idx: u32 = NO_NODE, owner_id: Id = NO_KEY, focus_scoped: bool = false,
    key_code: KitKeyCode = KitKeyCode.Escape, mods: KitMods = KitMods{}, msg_id: u64 = 0,
}

pub struct KitDragRoute {
    node_idx: u32 = NO_NODE, owner_id: Id = NO_KEY, min_val: f32 = 0.0, max_val: f32 = 1.0,
    step: f32 = 0.0, rtl: bool = false, base_msg_id: u64 = 0,
}

pub struct KitCanvasArc {
    node_idx: u32 = NO_NODE, ink: Color = Color{}, stroke_w: f32 = 2.0, radius: f32 = 6.0,
    start_angle: f32 = 0.0, sweep_angle: f32 = 4.712389, caps: u32 = CAP_ROUND, spin_rad_per_s: f32 = 5.5,
}

pub struct KitTextSlide { dx: f32 = 0.0, dy: f32 = 0.0, fade: f32 = 0.0 }

pub enum KitNodeKind: u8 {
    Row = 0, Col = 1, Stack = 2, Grid = 3, Rect = 4, Spacer = 5,
    Text = 6, Button = 7, Symbol = 8, Image = 9, Canvas = 10, Field = 11,
}

/// Compact POD node record inside `KitTree`. All string payloads live in `KitTree.text_pool`.
pub struct KitNode {
    id: Id = NO_KEY, parent: u32 = NO_NODE, first_child: u32 = NO_NODE, last_child: u32 = NO_NODE,
    next_sibling: u32 = NO_NODE, child_count: u32 = 0, kind: KitNodeKind = KitNodeKind.Col,
    box_spec: BoxSpec = BoxSpec{}, style: StyleId = StyleId{},
    key_off: u32 = 0, key_len: u32 = 0, key_index: u64 = 0, is_indexed: bool = false,
    text_off: u32 = 0, text_len: u32 = 0, label_off: u32 = 0, label_len: u32 = 0,
    desc_off: u32 = 0, desc_len: u32 = 0, a11y_flags: u8 = A11Y_NONE, decorative: bool = false,
    has_msg: bool = false, msg_id: u64 = 0, has_click: bool = false, click_msg: u64 = 0,
    icon_spec: IconSpec = IconSpec{}, image_id: ImageId = ImageId{}, fixed_size: Size = Size{},
    grid_col_a: GridTrack = GridTrack.Auto, grid_col_b: GridTrack = GridTrack.Auto, has_grid_cols: bool = false,
    text_slide: KitTextSlide = KitTextSlide{}, has_slide: bool = false, layout_rect: Rect = Rect{},
}

/// Retained declarative UI tree built by all 25 `@cap/ui/kit` widgets and `a2uiRenderer`.
pub struct KitTree {
    alloc: std.mem.Allocator,
    nodes: ManagedVec<KitNode>,
    styles: ManagedVec<Style>,
    text_pool: OwnedBytes,
    key_routes: ManagedVec<KitKeyRoute>,
    drag_routes: ManagedVec<KitDragRoute>,
    canvas_arcs: ManagedVec<KitCanvasArc>,
    scope_stack: ManagedVec<u32>,
    last_node: u32 = NO_NODE,
    rtl: bool = false,

    static fn init(alloc: std.mem.Allocator): KitTree {
        return KitTree{
            alloc: alloc, nodes: ManagedVec<KitNode>.init(alloc), styles: ManagedVec<Style>.init(alloc),
            text_pool: OwnedBytes.init(alloc), key_routes: ManagedVec<KitKeyRoute>.init(alloc),
            drag_routes: ManagedVec<KitDragRoute>.init(alloc), canvas_arcs: ManagedVec<KitCanvasArc>.init(alloc),
            scope_stack: ManagedVec<u32>.init(alloc), last_node: NO_NODE, rtl: false,
        };
    }

    fn clear(*_) {
        _.nodes.clearRetainingCapacity(); _.styles.clearRetainingCapacity();
        _.text_pool.clearRetainingCapacity(); _.key_routes.clearRetainingCapacity();
        _.drag_routes.clearRetainingCapacity(); _.canvas_arcs.clearRetainingCapacity();
        _.scope_stack.clearRetainingCapacity(); _.last_node = NO_NODE;
    }

    fn setRtl(*_, rtl: bool) { _.rtl = rtl; }
    fn isRtl(): bool { return _.rtl; }
    fn nodeCount(): usize { return _.nodes.len; }
    fn styleCount(): usize { return _.styles.len; }
    fn keyRouteCount(): usize { return _.key_routes.len; }
    fn dragRouteCount(): usize { return _.drag_routes.len; }
    fn canvasArcCount(): usize { return _.canvas_arcs.len; }

    fn currentParent(): u32 {
        return if (_.scope_stack.len == 0) NO_NODE else _.scope_stack.asSlice()[_.scope_stack.len - 1];
    }

    fn scopeId(): Id {
        const p = _.currentParent();
        const ns = _.nodes.asSlice();
        return if (p != NO_NODE && (p as usize) < ns.len) ns[p as usize].id else ROOT_KEY;
    }

    fn lastId(): Id {
        const ns = _.nodes.asSlice();
        return if (_.last_node != NO_NODE && (_.last_node as usize) < ns.len) ns[_.last_node as usize].id else NO_KEY;
    }

    fn internText(*_, s: string): [2]u32 {
        if (s.len == 0) return [0, 0];
        const off: u32 = _.text_pool.len as u32;
        _.text_pool.appendSlice(s) catch return [0, 0];
        return [off, s.len as u32];
    }

    fn poolSlice(off: u32, len: u32): string {
        if (len == 0) return "";
        const raw = _.text_pool.asSlice();
        const s: usize = off as usize;
        const e: usize = s + (len as usize);
        return if (e <= raw.len) raw[s..e] else "";
    }

    fn style(*_, st: Style): StyleId {
        const existing = _.styles.asSlice();
        let i: usize = 0;
        while (i < existing.len) : (i += 1) {
            if (existing[i].eql(st)) return StyleId.fromRaw((i + 1) as u32);
        }
        _.styles.push(st) catch return StyleId.none();
        return StyleId.fromRaw(_.styles.len as u32);
    }

    fn getStyle(id: StyleId): Style {
        if (id.isNone()) return Style.plain();
        const idx: usize = (id.rawVal() - 1) as usize;
        const s = _.styles.asSlice();
        return if (idx < s.len) s[idx] else Style.plain();
    }

    fn appendNode(*_, node_in: KitNode): u32 {
        const parent_idx = _.currentParent();
        const idx: u32 = _.nodes.len as u32;
        _.nodes.push(node_in) catch return NO_NODE;
        if (nm := _.nodes.atMut(idx as usize)) nm.parent = parent_idx;
        if (parent_idx != NO_NODE && (parent_idx as usize) < _.nodes.len) {
            let ns = _.nodes.asMutSlice();
            const p = parent_idx as usize;
            if (ns[p].first_child == NO_NODE) {
                ns[p].first_child = idx;
                ns[p].last_child = idx;
            } else {
                const prev_last = ns[p].last_child as usize;
                if (prev_last < ns.len) ns[prev_last].next_sibling = idx;
                ns[p].last_child = idx;
            }
            ns[p].child_count += 1;
        }
        _.last_node = idx;
        return idx;
    }

    fn beginNamed(*_, kind: KitNodeKind, key_name: string, box_spec: BoxSpec): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        const idx = _.appendNode(KitNode{
            id: nid, kind: kind, box_spec: box_spec, style: box_spec.style, key_off: ks[0], key_len: ks[1],
        });
        if (idx != NO_NODE) _.scope_stack.push(idx) catch {};
        return idx;
    }

    fn beginIndexed(*_, kind: KitNodeKind, ix: u64, box_spec: BoxSpec): u32 {
        const nid = _.scopeId().index(ix);
        let buf: [24]u8 = [0; 24];
        const ks = _.internText(std.fmt.bufPrint(buf[0..], "{d}", .{ix}) catch "");
        const idx = _.appendNode(KitNode{
            id: nid, kind: kind, box_spec: box_spec, style: box_spec.style,
            key_off: ks[0], key_len: ks[1], key_index: ix, is_indexed: true,
        });
        if (idx != NO_NODE) _.scope_stack.push(idx) catch {};
        return idx;
    }

    fn beginRow(*_, key_name: string, box_spec: BoxSpec): u32 { return _.beginNamed(KitNodeKind.Row, key_name, box_spec); }
    fn beginRowIx(*_, ix: u64, box_spec: BoxSpec): u32 { return _.beginIndexed(KitNodeKind.Row, ix, box_spec); }
    fn beginCol(*_, key_name: string, box_spec: BoxSpec): u32 { return _.beginNamed(KitNodeKind.Col, key_name, box_spec); }
    fn beginColIx(*_, ix: u64, box_spec: BoxSpec): u32 { return _.beginIndexed(KitNodeKind.Col, ix, box_spec); }
    fn beginStack(*_, key_name: string, box_spec: BoxSpec): u32 { return _.beginNamed(KitNodeKind.Stack, key_name, box_spec); }

    fn beginGrid2(*_, key_name: string, box_spec: BoxSpec, col_a: GridTrack, col_b: GridTrack): u32 {
        const idx = _.beginNamed(KitNodeKind.Grid, key_name, box_spec);
        if (idx != NO_NODE) {
            if (n := _.nodes.atMut(idx as usize)) { n.grid_col_a = col_a; n.grid_col_b = col_b; n.has_grid_cols = true; }
        }
        return idx;
    }

    fn end(*_) {
        if (_.scope_stack.len > 0) {
            const popped = _.scope_stack.asSlice()[_.scope_stack.len - 1];
            _.scope_stack.len -= 1;
            _.scope_stack.items = _.scope_stack.buf[0.._.scope_stack.len];
            _.last_node = popped;
        }
    }

    fn rect(*_, key_name: string, box_spec: BoxSpec): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        return _.appendNode(KitNode{ id: nid, kind: KitNodeKind.Rect, box_spec: box_spec, style: box_spec.style, key_off: ks[0], key_len: ks[1] });
    }

    fn spacer(*_, key_name: string, w: Sizing, h: Sizing): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        return _.appendNode(KitNode{ id: nid, kind: KitNodeKind.Spacer, box_spec: BoxSpec{ w: w, h: h }, key_off: ks[0], key_len: ks[1], decorative: true });
    }

    fn text(*_, key_name: string, content: string, st: StyleId): u32 {
        return _.textBox(key_name, content, Sizing.Hug, Sizing.Hug, st);
    }

    fn textBox(*_, key_name: string, content: string, w: Sizing, h: Sizing, st: StyleId): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        const ts = _.internText(content);
        return _.appendNode(KitNode{
            id: nid, kind: KitNodeKind.Text, box_spec: BoxSpec{ style: st, w: w, h: h },
            style: st, key_off: ks[0], key_len: ks[1], text_off: ts[0], text_len: ts[1],
        });
    }

    fn buttonBox(*_, key_name: string, label: string, w: Sizing, h: Sizing, st: StyleId, msg_id: u64): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        const ts = _.internText(label);
        return _.appendNode(KitNode{
            id: nid, kind: KitNodeKind.Button, box_spec: BoxSpec{ style: st, w: w, h: h }, style: st,
            key_off: ks[0], key_len: ks[1], text_off: ts[0], text_len: ts[1],
            label_off: ts[0], label_len: ts[1], has_msg: true, msg_id: msg_id,
        });
    }

    fn buttonStyled(*_, key_name: string, label: string, st: StyleId, msg_id: u64): u32 {
        return _.buttonBox(key_name, label, Sizing.Hug, Sizing.Hug, st, msg_id);
    }

    fn systemSymbol(*_, key_name: string, symbol: string, box_pt: f32, glyph_pt: f32, weight: u8, tint: IconTint): u32 {
        return _.systemSymbolStyled(key_name, symbol, box_pt, glyph_pt, weight, tint, StyleId.none());
    }

    fn systemSymbolStyled(*_, key_name: string, symbol: string, box_pt: f32, glyph_pt: f32, weight: u8, tint: IconTint, st: StyleId): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        const ts = _.internText(symbol);
        const sz = nonnegF32(box_pt);
        return _.appendNode(KitNode{
            id: nid, kind: KitNodeKind.Symbol, box_spec: BoxSpec{ style: st, w: Sizing.fixed(sz), h: Sizing.fixed(sz) },
            style: st, key_off: ks[0], key_len: ks[1], text_off: ts[0], text_len: ts[1],
            icon_spec: IconSpec{ kind: IconKind.Symbol, weight: weight, pt_size: nonnegF32(glyph_pt), tint: tint },
            fixed_size: Size.init(sz, sz),
        });
    }

    fn image(*_, key_name: string, sz: Size, img: ImageId): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        return _.appendNode(KitNode{
            id: nid, kind: KitNodeKind.Image, box_spec: BoxSpec{ w: Sizing.fixed(nonnegF32(sz.w)), h: Sizing.fixed(nonnegF32(sz.h)) },
            key_off: ks[0], key_len: ks[1], image_id: img, fixed_size: sz,
        });
    }

    fn canvasArc(*_, key_name: string, sz: Size, arc_in: KitCanvasArc): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        const idx = _.appendNode(KitNode{
            id: nid, kind: KitNodeKind.Canvas, box_spec: BoxSpec{ w: Sizing.fixed(nonnegF32(sz.w)), h: Sizing.fixed(nonnegF32(sz.h)) },
            key_off: ks[0], key_len: ks[1], fixed_size: sz,
        });
        if (idx != NO_NODE) {
            const aidx = _.canvas_arcs.len;
            _.canvas_arcs.push(arc_in) catch {};
            if (am := _.canvas_arcs.atMut(aidx)) am.node_idx = idx;
        }
        return idx;
    }

    fn fieldNode(*_, key_name: string, label: string, value_text: string, st: StyleId, msg_id: u64): u32 {
        const nid = _.scopeId().child(key_name);
        const ks = _.internText(key_name);
        const ts = _.internText(value_text);
        const ls = _.internText(label);
        return _.appendNode(KitNode{
            id: nid, kind: KitNodeKind.Field, box_spec: BoxSpec{ style: st, w: Sizing.Fill, h: Sizing.fixed(32.0) },
            style: st, key_off: ks[0], key_len: ks[1], text_off: ts[0], text_len: ts[1],
            label_off: ls[0], label_len: ls[1], has_msg: true, msg_id: msg_id,
        });
    }

    fn targetNode(): u32 { return if (_.last_node != NO_NODE) _.last_node else _.currentParent(); }

    fn decorative(*_) {
        const idx = _.targetNode();
        if (idx != NO_NODE) {
            if (n := _.nodes.atMut(idx as usize)) { n.decorative = true; n.a11y_flags = n.a11y_flags | A11Y_DECORATIVE; }
        }
    }

    fn describe(*_, flags: u8, desc: string) {
        const idx = _.targetNode();
        if (idx == NO_NODE) return;
        const ds = _.internText(desc);
        if (n := _.nodes.atMut(idx as usize)) {
            n.a11y_flags = n.a11y_flags | flags;
            if (desc.len > 0) { n.desc_off = ds[0]; n.desc_len = ds[1]; }
        }
    }

    fn describeU64(*_, flags: u8, value: u64) {
        let buf: [24]u8 = [0; 24];
        _.describe(flags, std.fmt.bufPrint(buf[0..], "{d}", .{value}) catch "");
    }

    fn describeLabel(*_, label: string) {
        const idx = _.targetNode();
        if (idx == NO_NODE) return;
        const ls = _.internText(label);
        if (n := _.nodes.atMut(idx as usize)) { n.label_off = ls[0]; n.label_len = ls[1]; }
    }

    fn describeSwitch(*_, checked: bool) {
        _.describe(if (checked) (A11Y_SWITCH | A11Y_CHECKED) else A11Y_SWITCH, if (checked) "on" else "off");
    }

    fn describeDialog(*_) { _.describe(A11Y_DIALOG, "dialog"); }

    fn onClick(*_, msg_id: u64) {
        const idx = _.targetNode();
        if (idx != NO_NODE) {
            if (n := _.nodes.atMut(idx as usize)) { n.has_click = true; n.click_msg = msg_id; }
        }
    }

    fn onKey(*_, code: KitKeyCode, mods: KitMods, msg_id: u64) {
        const idx = _.targetNode();
        if (idx == NO_NODE) return;
        _.key_routes.push(KitKeyRoute{
            node_idx: idx, owner_id: _.nodes.asSlice()[idx as usize].id,
            focus_scoped: true, key_code: code, mods: mods, msg_id: msg_id,
        }) catch {};
    }

    fn keyGlobal(*_, code: KitKeyCode, mods: KitMods, msg_id: u64) {
        const idx = _.currentParent();
        const oid = if (idx != NO_NODE) _.nodes.asSlice()[idx as usize].id else ROOT_KEY;
        _.key_routes.push(KitKeyRoute{
            node_idx: idx, owner_id: oid, focus_scoped: false, key_code: code, mods: mods, msg_id: msg_id,
        }) catch {};
    }

    fn onSliderDrag(*_, min_val: f32, max_val: f32, step: f32, base_msg_id: u64) {
        const idx = _.targetNode();
        if (idx == NO_NODE) return;
        _.drag_routes.push(KitDragRoute{
            node_idx: idx, owner_id: _.nodes.asSlice()[idx as usize].id,
            min_val: min_val, max_val: max_val, step: step, rtl: _.rtl, base_msg_id: base_msg_id,
        }) catch {};
    }

    fn slideText(*_, dx: f32, dy: f32, fade: f32) {
        const idx = _.targetNode();
        if (idx != NO_NODE) {
            if (n := _.nodes.atMut(idx as usize)) { n.text_slide = KitTextSlide{ dx: dx, dy: dy, fade: fade }; n.has_slide = true; }
        }
    }

    // --- Queries & Interaction Dispatch ---

    fn nodeAt(idx: u32): KitNode? {
        const ns = _.nodes.asSlice();
        return if ((idx as usize) < ns.len) ns[idx as usize] else null;
    }
    fn nodeKey(idx: u32): string { if (n := _.nodeAt(idx)) return _.poolSlice(n.key_off, n.key_len); return ""; }
    fn nodeText(idx: u32): string { if (n := _.nodeAt(idx)) return _.poolSlice(n.text_off, n.text_len); return ""; }
    fn nodeLabel(idx: u32): string { if (n := _.nodeAt(idx)) return _.poolSlice(n.label_off, n.label_len); return ""; }
    fn nodeDesc(idx: u32): string { if (n := _.nodeAt(idx)) return _.poolSlice(n.desc_off, n.desc_len); return ""; }

    fn findById(target: Id): u32? {
        const ns = _.nodes.asSlice();
        let i: usize = 0;
        while (i < ns.len) : (i += 1) { if (ns[i].id.eql(target)) return i as u32; }
        return null;
    }

    /// Finds a node by slash-separated key path (e.g. `"confirm/panel/title"` or `"sel/menu/1/item"`).
    fn findByPath(path: string): u32? {
        if (path.len == 0) return null;
        let cur_parent: u32 = NO_NODE;
        let pos: usize = 0;
        const ns = _.nodes.asSlice();
        while (pos < path.len) {
            let end_pos = pos;
            while (end_pos < path.len && path[end_pos] != '/') : (end_pos += 1) {}
            const seg = path[pos..end_pos];
            let found: u32 = NO_NODE;
            if (cur_parent == NO_NODE) {
                let i: usize = 0;
                while (i < ns.len) : (i += 1) {
                    if (ns[i].parent == NO_NODE && std.mem.eql(u8, _.poolSlice(ns[i].key_off, ns[i].key_len), seg)) {
                        found = i as u32;
                        break;
                    }
                }
            } else {
                let child = ns[cur_parent as usize].first_child;
                while (child != NO_NODE) {
                    const cn = ns[child as usize];
                    if (std.mem.eql(u8, _.poolSlice(cn.key_off, cn.key_len), seg)) { found = child; break; }
                    child = cn.next_sibling;
                }
            }
            if (found == NO_NODE) return null;
            cur_parent = found;
            pos = if (end_pos < path.len) end_pos + 1 else path.len;
        }
        return cur_parent;
    }

    fn dispatchClick(node_idx: u32): u64? {
        if (n := _.nodeAt(node_idx)) {
            if ((n.a11y_flags & A11Y_DISABLED) != 0) return null;
            if (n.has_msg) return n.msg_id;
            if (n.has_click) return n.click_msg;
        }
        return null;
    }

    fn dispatchKey(focused_id: Id, code: KitKeyCode, mods: KitMods): u64? {
        const routes = _.key_routes.asSlice();
        let i: usize = routes.len;
        while (i > 0) {
            i -= 1;
            const r = routes[i];
            if (r.focus_scoped && r.owner_id.eql(focused_id) && r.key_code == code && r.mods.eql(mods)) return r.msg_id;
        }
        i = routes.len;
        while (i > 0) {
            i -= 1;
            const r = routes[i];
            if (!r.focus_scoped && r.key_code == code && r.mods.eql(mods)) return r.msg_id;
        }
        return null;
    }

    // --- Deterministic Layout & Direct GPU FrameBuffers Emission ---

    fn measureNode(idx: u32, avail_w: f32, avail_h: f32): Size {
        const ns = _.nodes.asSlice();
        if ((idx as usize) >= ns.len) return Size{};
        const n = ns[idx as usize];
        const st = _.getStyle(n.style);
        const pad = if (n.box_spec.pad.specified) n.box_spec.pad else st.pad;
        const pad_x = pad.left + pad.right;
        const pad_y = pad.top + pad.bottom;
        let iw: f32 = 0.0;
        let ih: f32 = 0.0;
        if (n.kind == KitNodeKind.Text || n.kind == KitNodeKind.Button || n.kind == KitNodeKind.Field) {
            const pt = maxF32(st.font.effectivePt(), 11.0);
            iw = (n.text_len as f32) * pt * 0.56 + pad_x;
            ih = pt * 1.4 + pad_y;
        } else if (n.kind == KitNodeKind.Symbol || n.kind == KitNodeKind.Image || n.kind == KitNodeKind.Canvas) {
            iw = n.fixed_size.w + pad_x;
            ih = n.fixed_size.h + pad_y;
        } else {
            let sw: f32 = 0.0; let sh: f32 = 0.0; let mw: f32 = 0.0; let mh: f32 = 0.0; let cnt: u32 = 0;
            let ch = n.first_child;
            while (ch != NO_NODE) {
                const cs = _.measureNode(ch, maxF32(avail_w - pad_x, 0.0), maxF32(avail_h - pad_y, 0.0));
                sw += cs.w; sh += cs.h;
                if (cs.w > mw) mw = cs.w;
                if (cs.h > mh) mh = cs.h;
                cnt += 1;
                ch = ns[ch as usize].next_sibling;
            }
            const gt: f32 = if (cnt > 1) nonnegF32(n.box_spec.gap) * ((cnt - 1) as f32) else 0.0;
            if (n.kind == KitNodeKind.Row || n.kind == KitNodeKind.Grid) { iw = sw + gt + pad_x; ih = mh + pad_y; }
            else if (n.kind == KitNodeKind.Col) { iw = mw + pad_x; ih = sh + gt + pad_y; }
            else { iw = mw + pad_x; ih = mh + pad_y; }
        }
        let w: f32 = switch (n.box_spec.w) { .Fixed pt => nonnegF32(pt), .Fill => avail_w, .Hug => iw };
        let h: f32 = switch (n.box_spec.h) { .Fixed pt => nonnegF32(pt), .Fill => avail_h, .Hug => ih };
        if (n.box_spec.min_w > 0.0 && w < n.box_spec.min_w) w = n.box_spec.min_w;
        if (n.box_spec.max_w > 0.0 && w > n.box_spec.max_w) w = n.box_spec.max_w;
        if (n.box_spec.min_h > 0.0 && h < n.box_spec.min_h) h = n.box_spec.min_h;
        if (n.box_spec.max_h > 0.0 && h > n.box_spec.max_h) h = n.box_spec.max_h;
        return Size.init(w, h);
    }

    fn layoutSubtree(*_, idx: u32, bounds: Rect) {
        if ((idx as usize) >= _.nodes.len) return;
        if (nm := _.nodes.atMut(idx as usize)) nm.layout_rect = bounds;
        const n = _.nodes.asSlice()[idx as usize];
        if (n.first_child == NO_NODE) return;
        const st = _.getStyle(n.style);
        const pad = if (n.box_spec.pad.specified) n.box_spec.pad else st.pad;
        const inner = Rect{
            x: bounds.x + pad.left, y: bounds.y + pad.top,
            w: maxF32(bounds.w - pad.left - pad.right, 0.0), h: maxF32(bounds.h - pad.top - pad.bottom, 0.0),
        };
        const gap = nonnegF32(n.box_spec.gap);
        const total_gap: f32 = if (n.child_count > 1) gap * ((n.child_count - 1) as f32) else 0.0;

        if (n.kind == KitNodeKind.Stack) {
            let ch = n.first_child;
            while (ch != NO_NODE) {
                const cs = _.measureNode(ch, inner.w, inner.h);
                _.layoutSubtree(ch, Rect.init(inner.x, inner.y, cs.w, cs.h));
                ch = _.nodes.asSlice()[ch as usize].next_sibling;
            }
            return;
        }
        if (n.kind == KitNodeKind.Grid && n.has_grid_cols) {
            const avail = maxF32(inner.w - total_gap, 0.0);
            let c0: f32 = 0.0; let c1: f32 = 0.0; let fr_sum: f32 = 0.0;
            switch (n.grid_col_a) { .Fr f => fr_sum += f, .Fixed pt => c0 = nonnegF32(pt), .Auto => {} }
            switch (n.grid_col_b) { .Fr f => fr_sum += f, .Fixed pt => c1 = nonnegF32(pt), .Auto => {} }
            const rem = maxF32(avail - c0 - c1, 0.0);
            if (fr_sum > 0.0) {
                switch (n.grid_col_a) { .Fr f => c0 = rem * (f / fr_sum), else => {} }
                switch (n.grid_col_b) { .Fr f => c1 = rem * (f / fr_sum), else => {} }
            }
            let ch = n.first_child; let ci: u32 = 0; let cx = inner.x;
            while (ch != NO_NODE) {
                const cw = if (ci == 0) c0 else c1;
                _.layoutSubtree(ch, Rect.init(cx, inner.y, cw, inner.h));
                cx += cw + gap; ci += 1;
                ch = _.nodes.asSlice()[ch as usize].next_sibling;
            }
            return;
        }

        const is_row = n.kind == KitNodeKind.Row;
        let fixed_sum: f32 = 0.0; let fill_count: u32 = 0;
        let ch = n.first_child;
        while (ch != NO_NODE) {
            const cn = _.nodes.asSlice()[ch as usize];
            switch (if (is_row) cn.box_spec.w else cn.box_spec.h) {
                .Fill => fill_count += 1,
                else => {
                    const ms = _.measureNode(ch, inner.w, inner.h);
                    fixed_sum += if (is_row) ms.w else ms.h;
                },
            }
            ch = cn.next_sibling;
        }
        const avail_main = maxF32((if (is_row) inner.w else inner.h) - total_gap - fixed_sum, 0.0);
        const fill_share: f32 = if (fill_count > 0) avail_main / (fill_count as f32) else 0.0;
        let cursor: f32 = if (is_row) inner.x else inner.y;
        ch = n.first_child;
        while (ch != NO_NODE) {
            const cn = _.nodes.asSlice()[ch as usize];
            const ms = _.measureNode(ch, inner.w, inner.h);
            const span: f32 = switch (if (is_row) cn.box_spec.w else cn.box_spec.h) {
                .Fill => fill_share, else => if (is_row) ms.w else ms.h,
            };
            const ca = if (is_row) inner.h else inner.w;
            const cs = if (is_row) ms.h else ms.w;
            const co: f32 = switch (n.box_spec.align_mode) {
                .Center => maxF32((ca - cs) * 0.5, 0.0), .End => maxF32(ca - cs, 0.0), else => 0.0,
            };
            _.layoutSubtree(ch, if (is_row) Rect.init(cursor, inner.y + co, span, cs) else Rect.init(inner.x + co, cursor, cs, span));
            cursor += span + gap;
            ch = cn.next_sibling;
        }
    }

    fn layout(*_, viewport: Rect) {
        let i: usize = 0; let cy = viewport.y;
        while (i < _.nodes.len) : (i += 1) {
            if (_.nodes.asSlice()[i].parent == NO_NODE) {
                const st = _.getStyle(_.nodes.asSlice()[i].style);
                if (st.overlay) {
                    _.layoutSubtree(i as u32, viewport);
                } else {
                    const ms = _.measureNode(i as u32, viewport.w, maxF32(viewport.bottom() - cy, 0.0));
                    _.layoutSubtree(i as u32, Rect.init(viewport.x, cy, ms.w, ms.h));
                    cy += ms.h;
                }
            }
        }
    }

    /// Encodes all visible nodes into `@cap/ui`'s GPU `FrameBuffers`.
    fn emitFrame(out_fb: *FrameBuffers, viewport: Rect): void ! RaiiColError {
        const ns = _.nodes.asSlice();
        let i: usize = 0;
        while (i < ns.len) : (i += 1) {
            const n = ns[i];
            const r = n.layout_rect;
            if (!(r.w > 0.0 && r.h > 0.0)) continue;
            const st = _.getStyle(n.style);
            if (!(st.opacity > 0.0)) continue;

            let clip_ix: u32 = NO_CLIP;
            if (st.clip_children) {
                const cr = if (rad := st.radii) clipRectRounded(r, rad.tl, rad.tr, rad.br, rad.bl) else clipRectUniform(r, st.radius);
                clip_ix = out_fb.clip_index.intern(*out_fb.clips, cr);
            }
            let flags: u32 = QUAD_RECT;
            if (st.overlay) flags = flags | QUAD_OVERLAY;
            if (st.corners == CornerShape.Squircle || st.squircle) flags = flags | QUAD_SQUIRCLE;
            if (clip_ix != NO_CLIP) flags = flags | QUAD_CLIP_INDEX;

            if (bg := st.bg) {
                if (bg.a > 0.0 || st.border_w > 0.0) {
                    const bcol = st.border orelse Color.clear();
                    const radius: f32 = switch (st.corners) {
                        .Capsule => minF32(r.w, r.h) * 0.5, .Circle => minF32(r.w, r.h) * 0.5,
                        .Sharp => 0.0, else => st.radius,
                    };
                    out_fb.quads.push(quad(r, viewport, QUAD_RECT, flags, radius, st.border_w, bg, bcol, st.shadow_blur, st.shadow_dy, st.shadow_alpha, st.opacity))?;
                }
            }

            if ((n.kind == KitNodeKind.Text || n.kind == KitNodeKind.Button || n.kind == KitNodeKind.Field) && n.text_len > 0) {
                const txt = _.poolSlice(n.text_off, n.text_len);
                const t_off: u32 = out_fb.text.len as u32;
                out_fb.text.appendSlice(txt)?;
                const ink = st.color orelse Color.fromRgb(0xf4f4f5, 1.0);
                const ta = st.text_align orelse st.font.text_align;
                let abits: u8 = switch (ta) { .Left => 0, .Center => 1, .Right => 2 };
                if (st.overlay) abits = abits | RUN_OVERLAY;
                const alpha_u8: u8 = (@round(clamp01(ink.a * st.opacity) * 255.0)) as u8;
                out_fb.runs.push(textRun(
                    r, viewport, t_off, txt.len as u32, st.font.effectivePt(), st.font.face, abits,
                    linearToSrgbU8(ink.r), linearToSrgbU8(ink.g), linearToSrgbU8(ink.b), alpha_u8,
                ))?;
            } else if (n.kind == KitNodeKind.Symbol && n.text_len > 0) {
                const sym = _.poolSlice(n.text_off, n.text_len);
                const s_off: u32 = out_fb.text.len as u32;
                out_fb.text.appendSlice(sym)?;
                const tint_c = switch (n.icon_spec.tint) { .ColorVal c => c, else => st.color orelse Color.fromRgb(0xf4f4f5, 1.0) };
                const alpha_u8: u8 = (@round(clamp01(tint_c.a * st.opacity) * 255.0)) as u8;
                out_fb.icons.push(iconSymbol(
                    r, viewport, s_off, sym.len as u32, n.icon_spec.pt_size, n.icon_spec.weight, st.overlay,
                    linearToSrgbU8(tint_c.r), linearToSrgbU8(tint_c.g), linearToSrgbU8(tint_c.b), alpha_u8,
                ))?;
            } else if (n.kind == KitNodeKind.Image && !n.image_id.isNone()) {
                out_fb.images.push(imageInst(r, viewport, n.image_id, if (st.overlay) QUAD_OVERLAY else 0, st.opacity))?;
            }
        }
        const arcs = _.canvas_arcs.asSlice();
        let a: usize = 0;
        while (a < arcs.len) : (a += 1) {
            const arc = arcs[a];
            if ((arc.node_idx as usize) >= ns.len) continue;
            const r = ns[arc.node_idx as usize].layout_rect;
            out_fb.strokes.push(strokeInst(
                r.x + r.w * 0.5, r.y + r.h * 0.5, arc.radius, arc.start_angle, arc.sweep_angle, arc.spin_rad_per_s,
                arc.stroke_w * 0.5, arc.radius * arc.sweep_angle, 0.0, 1.0, 0.75, 0.0, 0,
                STROKE_ARC, arc.caps, arc.ink, 1.0, NO_CLIP,
            ))?;
        }
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        _.scope_stack.deinit(); _.canvas_arcs.deinit(); _.drag_routes.deinit();
        _.key_routes.deinit(); _.text_pool.deinit(); _.styles.deinit(); _.nodes.deinit();
    }
}

// ============================================================================
// Shared Kit Theme & WCAG AA Button Contrast Helpers (`surface.blood`, `button.blood`)
// ============================================================================

/// Semantic severity tone shared by `callout`, `toast`, `meter`, and `toastStack`.
pub enum FeedbackTone: u8 { Info = 0, Ok = 1, Warn = 2, Danger = 3 }

pub fn kitTheme(theme: ThemeKind): Theme { return Theme.forKind(theme); }

pub fn kitStatusColor(theme: ThemeKind, kind: FeedbackTone): Color {
    const rgb: u32 = if (theme == ThemeKind.Dark) switch (kind) {
        .Info => 0x93baed, .Ok => 0x7ccd8e, .Warn => 0xe0ae57, .Danger => 0xfb9890,
    } else switch (kind) {
        .Info => 0x215da5, .Ok => 0x206b38, .Warn => 0x7e4f04, .Danger => 0x8e3e3a,
    };
    return Color.fromRgb(rgb, 1.0);
}

const BUTTON_HOVER_ALPHA: f32 = 0.07;
const BUTTON_PRESSED_ALPHA: f32 = 0.14;
const BUTTON_AA_CONTRAST: f64 = 4.5;

fn finiteRgb(c: Color): bool { return isFiniteF32(c.r) && isFiniteF32(c.g) && isFiniteF32(c.b); }

pub fn kitRelativeLuminance(c: Color): f64 {
    return 0.2126 * (clamp01(c.r) as f64) + 0.7152 * (clamp01(c.g) as f64) + 0.0722 * (clamp01(c.b) as f64);
}

pub fn kitContrastRatio(a: Color, b: Color): f64 {
    const la = kitRelativeLuminance(a);
    const lb = kitRelativeLuminance(b);
    const hi = if (la >= lb) la else lb;
    const lo = if (la <= lb) la else lb;
    return (hi + 0.05) / (lo + 0.05);
}

pub struct ButtonFillStates { hover_bg: Color? = null, pressed_bg: Color? = null }

/// Returns explicit `(hover_bg, pressed_bg)` contrast shifts for a non-clear button fill in sRGB,
/// flipping poles when opaque `(bg, fg)` falls below WCAG AA (4.5:1) and the opposite pole improves contrast.
pub fn kitButtonFillStates(bg: Color, fg: Color): ButtonFillStates {
    if (!(bg.a > 0.0)) return ButtonFillStates{};
    const white = Color{ r: 1.0, g: 1.0, b: 1.0, a: 1.0 };
    const black = Color{ r: 0.0, g: 0.0, b: 0.0, a: 1.0 };
    const prefer_light = finiteRgb(bg) && kitRelativeLuminance(bg) < 0.25;
    const primary = if (prefer_light) white else black;
    const hover = Color.overSrgb(bg, primary, BUTTON_HOVER_ALPHA);
    const pressed = Color.overSrgb(bg, primary, BUTTON_PRESSED_ALPHA);
    if (bg.a >= 0.999 && fg.a >= 0.999 && finiteRgb(bg) && finiteRgb(fg)) {
        const h_cr = kitContrastRatio(hover, fg);
        const p_cr = kitContrastRatio(pressed, fg);
        const cur_min = if (h_cr <= p_cr) h_cr else p_cr;
        if (cur_min < BUTTON_AA_CONTRAST) {
            const alt = if (prefer_light) black else white;
            const alt_hover = Color.overSrgb(bg, alt, BUTTON_HOVER_ALPHA);
            const alt_pressed = Color.overSrgb(bg, alt, BUTTON_PRESSED_ALPHA);
            const ah_cr = kitContrastRatio(alt_hover, fg);
            const ap_cr = kitContrastRatio(alt_pressed, fg);
            const alt_min = if (ah_cr <= ap_cr) ah_cr else ap_cr;
            if (alt_min > cur_min) return ButtonFillStates{ hover_bg: alt_hover, pressed_bg: alt_pressed };
        }
    }
    return ButtonFillStates{ hover_bg: hover, pressed_bg: pressed };
}

// ============================================================================
// Widget 1 & 2: Surface & Divider (`surface.blood`, `divider.blood`)
// ============================================================================

pub enum DividerOrientation: u8 { Horizontal = 0, Vertical = 1 }

fn emitDivider(v: *KitTree, key_name: string, w: Sizing, h: Sizing, theme: ThemeKind) {
    const line = kitTheme(theme).subtle.withAlpha(0.22);
    const st = v.style(Style.plain().withBg(line).withCorners(CornerShape.Sharp));
    * = v.beginCol(key_name, BoxSpec{ w: w, h: h, style: st });
    v.decorative();
    v.end();
}

pub fn dividerH(v: *KitTree, key_name: string, theme: ThemeKind) { emitDivider(v, key_name, Sizing.Fill, Sizing.fixed(1.0), theme); }
pub fn dividerV(v: *KitTree, key_name: string, theme: ThemeKind) { emitDivider(v, key_name, Sizing.fixed(1.0), Sizing.Fill, theme); }

pub fn dividerOriented(v: *KitTree, key_name: string, orientation: DividerOrientation, theme: ThemeKind) {
    switch (orientation) {
        .Horizontal => dividerH(v, key_name, theme),
        .Vertical => dividerV(v, key_name, theme),
    }
}

pub fn sectionHeading(v: *KitTree, key_name: string, title: string, theme: ThemeKind) {
    const st = v.style(Style.plain().withFont(Font.sized(11.5, FACE_MEDIUM)).withColor(kitTheme(theme).muted));
    * = v.text(key_name, title, st);
}

pub fn cardBegin(v: *KitTree, key_name: string, pad: f32, gap: f32, radius: f32, theme: ThemeKind) {
    const r = nonnegF32(radius);
    const corners: CornerShape = if (r > 0.0) CornerShape.Rounded else CornerShape.Sharp;
    const st = v.style(Style.plain().withBg(kitTheme(theme).surface).withRadius(r).withCorners(corners).withPadAll(pad));
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Hug, gap: gap, style: st });
}
pub fn cardEnd(v: *KitTree) { v.end(); }

pub fn panelBegin(v: *KitTree, key_name: string, pad: f32, gap: f32, theme: ThemeKind) {
    const st = v.style(Style.plain().withBg(kitTheme(theme).surface).withCorners(CornerShape.Sharp).withPadAll(pad));
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Fill, gap: gap, style: st });
}
pub fn panelEnd(v: *KitTree) { v.end(); }

// ============================================================================
// Widget 3: Tone-Driven Card (`card.blood`)
// ============================================================================

const CARD_RADIUS: f32 = 8.0;
const CARD_PAD: f32 = 16.0;
const CARD_GAP: f32 = 10.0;

pub enum CardTone: u8 { Default = 0, Elevated = 1, Outlined = 2, Subtle = 3 }

fn cardStyle(v: *KitTree, tone: CardTone, theme: ThemeKind): StyleId {
    const t = kitTheme(theme);
    const base = Style.plain().withRadius(CARD_RADIUS).withCorners(CornerShape.Rounded).withPadAll(CARD_PAD);
    switch (tone) {
        .Default => return v.style(base.withBg(t.surface).withBorder(1.0, t.subtle.withAlpha(0.22))),
        .Elevated => {
            const bg = if (theme == ThemeKind.Dark) Color.mixSrgb(t.surface, t.border, 0.5) else t.bg;
            let framed = base.withBg(bg).withBorder(1.0, t.subtle.withAlpha(0.28));
            framed.shadow_blur = 12.0;
            framed.shadow_dy = 4.0;
            framed.shadow_alpha = if (theme == ThemeKind.Dark) 0.36 else 0.14;
            return v.style(framed);
        },
        .Outlined => return v.style(base.withBg(Color.clear()).withBorder(1.0, t.border)),
        .Subtle => return v.style(base.withBg(t.border.withAlpha(0.35))),
    }
}

pub fn cardTonedBegin(v: *KitTree, key_name: string, tone: CardTone, theme: ThemeKind) {
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Hug, gap: CARD_GAP, style: cardStyle(v, tone, theme) });
}
pub fn cardTonedEnd(v: *KitTree) { v.end(); }

fn emitCardHeader(v: *KitTree, title: string, subtitle: string, theme: ThemeKind) {
    if (title.len == 0 && subtitle.len == 0) return;
    const t = kitTheme(theme);
    * = v.beginCol("header", BoxSpec{ h: Sizing.Hug, gap: 2.0 });
    if (title.len > 0) * = v.text("title", title, v.style(Style.plain().withFont(Font.sized(14.0, FACE_SEMIBOLD)).withColor(t.text)));
    if (subtitle.len > 0) * = v.text("subtitle", subtitle, v.style(Style.plain().withFont(Font.sized(12.0, FACE_REGULAR)).withColor(t.muted)));
    v.end();
}

pub fn cardTitledBegin(v: *KitTree, key_name: string, title: string, subtitle: string, tone: CardTone, theme: ThemeKind) {
    cardTonedBegin(v, key_name, tone, theme);
    emitCardHeader(v, title, subtitle, theme);
}
pub fn cardTitledEnd(v: *KitTree) { v.end(); }

// ============================================================================
// Widget 4: Accordion (`accordion.blood` + `skeleton.blood` accordion chrome)
// ============================================================================

pub const ACCORDION_MAX_SECTIONS: u64 = 64;
pub enum AccordionMode: u8 { Single = 0, Multiple = 1 }

fn accordionLimit(count: u64): u64 { return if (count < ACCORDION_MAX_SECTIONS) count else ACCORDION_MAX_SECTIONS; }

fn accordionValidMask(count: u64): u64 {
    const n = accordionLimit(count);
    if (n >= ACCORDION_MAX_SECTIONS) return std.math.maxInt(u64);
    return (@as(u64, 1) << (n as u6)) - 1;
}

/// Pure, zero-allocation headless FSM for up to 64 accordion sections.
pub struct AccordionState {
    mask: u64 = 0, count: u64 = 0, mode: AccordionMode = AccordionMode.Single, collapsible: bool = true,

    static fn init(count: u64, mode: AccordionMode, collapsible: bool): AccordionState {
        return AccordionState{ mask: 0, count: accordionLimit(count), mode: mode, collapsible: collapsible };
    }

    fn isOpen(index: u64): bool {
        if (index >= accordionLimit(_.count)) return false;
        return (_.mask & (@as(u64, 1) << (index as u6))) != 0;
    }

    fn openCount(): u64 { return @popCount(_.mask & accordionValidMask(_.count)) as u64; }

    fn open(*_, index: u64): bool {
        const limit = accordionLimit(_.count);
        if (index >= limit) return false;
        const active = _.mask & accordionValidMask(limit);
        const bit: u64 = @as(u64, 1) << (index as u6);
        const next: u64 = switch (_.mode) { .Single => bit, .Multiple => active | bit };
        const changed = next != active;
        _.mask = next;
        return changed;
    }

    fn close(*_, index: u64): bool {
        const limit = accordionLimit(_.count);
        if (index >= limit) return false;
        const valid = accordionValidMask(limit);
        const active = _.mask & valid;
        const bit: u64 = @as(u64, 1) << (index as u6);
        if ((active & bit) == 0) { _.mask = active; return false; }
        if (!_.collapsible && (@popCount(active) as u64) <= 1) { _.mask = active; return false; }
        _.mask = active & (valid ^ bit);
        return true;
    }

    fn toggle(*_, index: u64): bool {
        if (index >= accordionLimit(_.count)) return false;
        return if (_.isOpen(index)) _.close(index) else _.open(index);
    }

    fn collapseAll(*_): bool {
        const active = _.mask & accordionValidMask(_.count);
        if (active == 0) { _.mask = 0; return false; }
        const next: u64 = if (_.collapsible) 0 else (@as(u64, 1) << (@ctz(active) as u6));
        const changed = next != active;
        _.mask = next;
        return changed;
    }
}

pub fn accordionBegin(v: *KitTree, key_name: string, title: string, expanded: bool, theme: ThemeKind, on_toggle_msg: u64): bool {
    const t = kitTheme(theme);
    const border = t.subtle.withAlpha(0.30);
    const outer_st = v.style(Style{ pad: Insets.all(1.0), radius: 6.0, border_w: 1.0, border: border });
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Hug, style: outer_st });
    * = v.beginStack("header", BoxSpec{ h: Sizing.fixed(36.0) });
    const action_id = v.scopeId().child("action");
    const states = kitButtonFillStates(t.surface, t.text);
    const action_st = v.style(Style{
        pad: Insets{ left: 12.0, top: 8.0, right: 32.0, bottom: 8.0 },
        radii: if (expanded) CornerRadii.init(5.0, 5.0, 0.0, 0.0) else CornerRadii.init(5.0, 5.0, 5.0, 5.0),
        bg: t.surface, hover_bg: states.hover_bg, pressed_bg: states.pressed_bg,
        color: t.text, font: Font.sized(13.0, FACE_MEDIUM), focus_for: action_id,
    });
    * = v.buttonBox("action", title, Sizing.Fill, Sizing.Fill, action_st, on_toggle_msg);
    v.describe(if (expanded) A11Y_EXPANDED else A11Y_NONE, "");

    const ornament_st = v.style(Style{ pad: Insets{ left: 0.0, top: 0.0, right: 10.0, bottom: 0.0 } });
    * = v.beginRow("ornament", BoxSpec{ h: Sizing.Fill, align_mode: Align.Center, style: ornament_st });
    v.decorative();
    * = v.spacer("lead", Sizing.Fill, Sizing.Fill);
    * = v.systemSymbol("chev", if (expanded) "chevron.down" else "chevron.right", 14.0, 11.0, 1, IconTint.color(t.muted));
    v.end();
    v.end();

    if (expanded) {
        const body_st = v.style(Style{ pad: Insets.xy(12.0, 10.0), radii: CornerRadii.init(0.0, 0.0, 5.0, 5.0), bg: t.bg });
        * = v.beginCol("body", BoxSpec{ h: Sizing.Hug, gap: 4.0, style: body_st });
        return true;
    }
    v.end();
    return false;
}

pub fn accordionEnd(v: *KitTree) { v.end(); v.end(); }

pub fn accordionSectionBegin(v: *KitTree, key_name: string, title: string, index: u64, state: AccordionState, theme: ThemeKind, on_toggle_msg: u64): bool {
    return accordionBegin(v, key_name, title, state.isOpen(index), theme, on_toggle_msg);
}

// ============================================================================
// Widget 5: Select & Standalone Option Menu (`select.blood`)
// ============================================================================

const SELECT_RADIUS: f32 = 6.0;

pub fn optionMenu(v: *KitTree, key_name: string, labels: []const string, selected: u64?, theme: ThemeKind, pick_base_msg: u64) {
    if (labels.len == 0) return;
    const t = kitTheme(theme);
    const menu_st = v.style(Style{
        pad: Insets.all(4.0), radius: SELECT_RADIUS, border_w: 1.0, bg: t.surface,
        border: t.subtle.withAlpha(0.35), shadow_blur: 10.0, shadow_dy: 4.0,
        shadow_alpha: 0.22, overlay: true, blocks_input: false,
    });
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Hug, gap: 2.0, style: menu_st });
    let i: usize = 0;
    while (i < labels.len) : (i += 1) {
        const i64_u: u64 = i as u64;
        let is_sel = false;
        if (ix := selected) { is_sel = ix == i64_u; }
        * = v.beginRowIx(i64_u, BoxSpec{ h: Sizing.fixed(28.0) });
        const id = v.scopeId().child("item");
        const item_st = v.style(Style{
            font: Font.sized(13.0, if (is_sel) FACE_MEDIUM else FACE_REGULAR),
            pad: Insets.xy(8.0, 5.0), radius: SELECT_RADIUS - 2.0,
            bg: if (is_sel) t.border else Color.clear(), color: t.text, focus_for: id,
        });
        * = v.buttonBox("item", labels[i], Sizing.Fill, Sizing.Fill, item_st, pick_base_msg + i64_u);
        v.describe(if (is_sel) (A11Y_SELECTABLE | A11Y_SELECTED) else A11Y_SELECTABLE, "");
        v.end();
    }
    v.end();
}

pub fn menu(v: *KitTree, key_name: string, labels: []const string, theme: ThemeKind, pick_base_msg: u64) {
    optionMenu(v, key_name, labels, null, theme, pick_base_msg);
}

pub fn select(v: *KitTree, key_name: string, placeholder: string, options: []const string, selected: u64?, open: bool, theme: ThemeKind, on_toggle_msg: u64, pick_base_msg: u64) {
    const t = kitTheme(theme);
    let has_sel = false;
    let display_text = placeholder;
    if (ix := selected) {
        if (ix < (options.len as u64)) { has_sel = true; display_text = options[ix as usize]; }
    }
    * = v.beginCol(key_name, BoxSpec{ h: Sizing.Hug, gap: 4.0 });
    * = v.beginStack("trigger", BoxSpec{ h: Sizing.fixed(34.0) });
    const action_id = v.scopeId().child("action");
    const fg = if (has_sel) t.text else t.muted;
    const states = kitButtonFillStates(t.bg, fg);
    const action_st = v.style(Style{
        pad: Insets{ left: 10.0, top: 8.0, right: 28.0, bottom: 8.0 }, radius: SELECT_RADIUS,
        border_w: 1.0, bg: t.bg, hover_bg: states.hover_bg, pressed_bg: states.pressed_bg,
        border: t.subtle.withAlpha(0.35), color: fg, focus_for: action_id,
    });
    * = v.buttonBox("action", display_text, Sizing.Fill, Sizing.Fill, action_st, on_toggle_msg);
    v.describe(if (open && options.len > 0) A11Y_EXPANDED else A11Y_NONE, "");

    const ornament_st = v.style(Style{ pad: Insets{ left: 0.0, top: 0.0, right: 8.0, bottom: 0.0 } });
    * = v.beginRow("ornament", BoxSpec{ h: Sizing.Fill, align_mode: Align.Center, style: ornament_st });
    v.decorative();
    * = v.spacer("lead", Sizing.Fill, Sizing.Fill);
    * = v.systemSymbol("chev", if (open && options.len > 0) "chevron.up" else "chevron.down", 14.0, 11.0, 1, IconTint.color(t.muted));
    v.end();
    v.end();
    if (open) optionMenu(v, "menu", options, selected, theme, pick_base_msg);
    v.end();
}

// ============================================================================
// Widget 6: Tabs (`tabs.blood`)
// ============================================================================

pub enum TabVariant: u8 { Underline = 0, Pill = 1 }

pub fn tabs(v: *KitTree, key_name: string, labels: []const string, active: u64, variant: TabVariant, theme: ThemeKind, pick_base_msg: u64) {
    if (labels.len == 0) return;
    const t = kitTheme(theme);
    const underline = variant == TabVariant.Underline;
    * = v.beginCol(key_name, BoxSpec{ w: if (underline) Sizing.Fill else Sizing.Hug, h: Sizing.Hug });
    * = v.beginRow("items", BoxSpec{ w: Sizing.Hug, h: Sizing.Hug, gap: 4.0, align_mode: if (underline) Align.End else Align.Center });
    let i: usize = 0;
    while (i < labels.len) : (i += 1) {
        const i64_u: u64 = i as u64;
        const selected = i64_u == active;
        const ink = if (selected) t.text else t.muted;
        * = v.beginColIx(i64_u, BoxSpec{ w: Sizing.Hug, h: Sizing.Hug });
        const owner = v.scopeId().child("tab");
        const bg = if (!underline && selected) t.accent.withAlpha(0.14) else Color.clear();
        const states = kitButtonFillStates(bg, ink);
        const tab_st = v.style(Style{
            pad: if (underline) Insets.xy(12.0, 8.0) else Insets.xy(12.0, 6.0),
            radius: if (underline) 0.0 else 6.0, bg: bg, hover_bg: states.hover_bg,
            pressed_bg: states.pressed_bg, color: ink, focus_for: owner,
        });
        * = v.buttonStyled("tab", labels[i], tab_st, pick_base_msg + i64_u);
        v.describe(if (selected) (A11Y_SELECTABLE | A11Y_SELECTED) else A11Y_SELECTABLE, "");
        if (underline) {
            const ind_st = v.style(Style{ bg: if (selected) t.accent else Color.clear() });
            * = v.beginCol("indicator", BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(2.0), style: ind_st });
            v.decorative();
            v.end();
        }
        v.end();
    }
    v.end();
    if (underline) {
        const rule_st = v.style(Style{ bg: t.subtle.withAlpha(0.25) });
        * = v.beginCol("rule", BoxSpec{ w: Sizing.Fill, h: Sizing.fixed(1.0), style: rule_st });
        v.decorative();
        v.end();
    }
    v.end();
}
