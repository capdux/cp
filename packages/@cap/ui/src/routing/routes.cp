// Origin: Ported from _ref/blood/pkg/ui/routing/routes.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Resident Route Projection (`Bindings<Msg>`, `ScrollRange`, `DisplayedRect`, `FocusedInputRoute`,
// `DisplayedField`, `DisplayedKey`, `FrameData`, `Routing`, `SecondaryHit`), pointer/wheel/key/IME
// event routing, frozen pointer-batch geometry, hover path capture, right-click secondary routing,
// and modal-aware shortcut/focus dispatch. Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { Spring } from "../../../motion/src/index.cp";
import {
    CornerRadii, Id, NO_KEY, NO_NODE, Rect, TextAlign, clipTo, finiteRect, hasClipRadii,
    isFiniteF32, isNoClip, nonnegF32,
} from "../gpu/abi.cp";
import { Font, Overscroll, Style } from "../style.cp";
import { Decl, FOCUS, Hit, KeyBind, Laid, NO_SLOT, NodeKind, Shown, } from "../slab/slab.cp";
import { buttonTextRectIn, contentHLaid, scrollViewportH } from "../slab/layout.cp";
import { Button, FieldBinding, FieldKind, Input, InputFlag, InputMask, SceneInputKind } from "../view/events.cp";
import { KeyIn, KeyKind, Mods } from "../text/editCore.cp";
import { GlyphStop } from "../field/textField.cp";
import {
    RouteMeta, activeModalRange, isButtonKind, isDraggableNode, isInputHandlerNode,
    isRightClickNode, isScrollKind, modalBackdropCover, nodeInDisabledSubtree,
    nodeOccludedByCached, backdropViewport, focusOccluded, FrameSpan, ModalRange,
    findRightClickSlot,
} from "./projectionHit.cp";
import {
    Action, AuthorityFieldRoute, AuthorityRegistry, DisplayedLatch, DragGrip, EditorTarget,
    InputGrip, InputTarget, Lane, Membership, Owner, Pick, PickRow, Presentation, Region,
    RouteTable, Stamp, Submission, Target, admit, dragGripLive, fieldRouteFromTable, firstKeySlot,
    inputGripLive, inputOwnerLive, inputOwnerWants, lookup, lookupControl, pickBelow,
    rectHolds, rectOk,
} from "./authority.cp";
import { DismissOutcome, Ephemera, EphemeraScaleXy, PointerState, clearFocusState, } from "./ephemera.cp";
import { STRETCH_MIN_PULL_PX, RUBBER_BAND_SPRING } from "./overscroll.cp";

// ============================================================================
// Bindings Pool, Action Slots & Secondary Right-Click Hit Records
// ============================================================================

pub enum ActionSlotKind: u8 {
    Primary = 0, Secondary = 1,
}

pub struct ActionSlot {
    key: u64 = 0, msg: u32 = 0, kind: ActionSlotKind = ActionSlotKind.Primary,
    fn eql(other: ActionSlot): bool { return _.key == other.key && _.msg == other.msg && _.kind == other.kind; }
}

pub struct Shortcut {
    binding: KeyBind = KeyBind{},
    target: Target? = null,
}

pub struct SecondaryInputHit {
    pick: Pick = Pick{},
    rect: Rect = Rect{},
    index: usize = 0, self_right_click: Pick? = null,
}

pub enum SecondaryHit {
    Input: SecondaryInputHit,
    Action: Pick,
}

/// One declaration's message data. Paint-only frames share this block.
/// A new declaration cannot reuse a displayed, submitted, or pointer-frozen block.
pub struct Bindings<Msg> {
    msgs: ManagedVec<Msg>, actions: ManagedVec<ActionSlot>, keys: ManagedVec<Shortcut>,
    static fn init(alloc: std.mem.Allocator, cap: usize): Bindings<Msg> ! RaiiColError {
        const min32: usize = if (32 > cap) 32 else cap;
        let b = Bindings<Msg>{
            msgs: ManagedVec<Msg>.init(alloc), actions: ManagedVec<ActionSlot>.init(alloc),
            keys: ManagedVec<Shortcut>.init(alloc),
        };
        let ok = false; defer if (!ok) b.~init();
        if (cap > 0) { b.msgs.reserve(cap)?; b.actions.reserve(cap)?; } b.keys.reserve(min32)?;
        ok = true;
        return b;
    }
    fn clear(*_) {
        _.msgs.clearRetainingCapacity(); _.actions.clearRetainingCapacity(); _.keys.clearRetainingCapacity();
    }
    fn hasRightClick(key_val: u64): bool {
        const acts = _.actions.asSlice(); let i: usize = 0;
        while (i < acts.len) : (i += 1) {
            if (acts[i].kind == ActionSlotKind.Secondary && acts[i].key == key_val) return true;
        }
        return false;
    }
    fn findActionMsg(key_val: u64, kind: ActionSlotKind): u32? {
        const acts = _.actions.asSlice(); let i: usize = 0;
        while (i < acts.len) : (i += 1) { if (acts[i].kind == kind && acts[i].key == key_val) return acts[i].msg; }
        return null;
    }
    fn captureFromDecl(
        *_,
        msgs_src: *ManagedVec<Msg>, decl: &Decl, meta: &RouteMeta, a: &AuthorityRegistry, check_dups: bool,
    ): void ! RaiiColError {
        const old = move _.msgs;
        _.msgs = move msgs_src.*;
        msgs_src.* = move old;
        msgs_src.clearRetainingCapacity();
        _.actions.clearRetainingCapacity(); _.keys.clearRetainingCapacity();
        let i: usize = 0;
        while (i < decl.msg.len) : (i += 1) {
            if (msg_idx := decl.msg.buf[i]) {
                _.actions.push(ActionSlot{ key: decl.id.buf[i].bits, msg: msg_idx, kind: ActionSlotKind.Primary })?;
            }
        }
        const rms = meta.marks.asSlice();
        i = 0;
        while (i < rms.len) : (i += 1) {
            if (msg_idx := rms[i].right_click) {
                const ix: usize = rms[i].node as usize;
                if (ix < decl.id.len) {
                    _.actions.push(ActionSlot{
                        key: decl.id.buf[ix].bits, msg: msg_idx, kind: ActionSlotKind.Secondary,
                    })?;
                }
            }
        }
        const ks = decl.keys.asSlice();
        i = 0;
        while (i < ks.len) : (i += 1) {
            const binding = ks[i];
            const dup = check_dups && firstKeySlot(ks, i, binding.id) != null;
            let target: Target? = null;
            if (!dup) {
                if (r := a.right(binding.id.bits)) {
                    if (r.enabled && r.target.action == Action.Shortcut.toU32()) { target = r.target; } } }
                        _.keys.push(Shortcut{ binding: binding, target: target })?;
        }
    }
    fn deinit(*_) { _.~init(); }
    ~init() { _.msgs.~init(); _.actions.~init(); _.keys.~init(); }
}

/// Fixed 4-slot pool of `Bindings<Msg>` (displayed + submitted + pointer_frame + current)
/// with deterministic RAII teardown of every slot.
pub struct BindingsPool<Msg> {
    slots: [4]Bindings<Msg>,
    static fn init(alloc: std.mem.Allocator, cap: usize): BindingsPool<Msg> ! RaiiColError {
        let b0 = Bindings<Msg>.init(alloc, cap)?;
        let ok0 = false; defer if (!ok0) b0.~init();
        let b1 = Bindings<Msg>.init(alloc, cap)?;
        let ok1 = false; defer if (!ok1) b1.~init();
        let b2 = Bindings<Msg>.init(alloc, cap)?;
        let ok2 = false; defer if (!ok2) b2.~init();
        let b3 = Bindings<Msg>.init(alloc, cap)?;
        ok0 = true; ok1 = true; ok2 = true;
        return BindingsPool<Msg>{ slots: [move b0, move b1, move b2, move b3] };
    }
    fn asSlice(): []const Bindings<Msg> { return _.slots[0..4]; }
    fn atMut(*_, idx: usize): *Bindings<Msg> { return *_.slots[idx]; }
    fn deinit(*_) { _.~init(); }
    ~init() {
        _.slots[0].~init();
        _.slots[1].~init();
        _.slots[2].~init();
        _.slots[3].~init();
    }
}

// ============================================================================
// Confirmed Frame Geometry & Auxiliary Route Records
// ============================================================================

/// Scroll node's viewport height, maximum travel, overscroll policy, and modal reader visibility.
pub struct ScrollRange {
    key: u64 = 0, height: f32 = 0.0, most: f32 = 0.0, overscroll: Overscroll = Overscroll.None,
    reader_hidden: bool = false,
    fn eql(other: ScrollRange): bool {
        return _.key == other.key
            && _.height == other.height
            && _.most == other.most
            && _.overscroll == other.overscroll
            && _.reader_hidden == other.reader_hidden;
    }
}

/// Computes scroll node `i`'s laid viewport height and max travel.
pub fn laidScrollRange(decl: &Decl, laid: &Laid, i: usize, id: Id): ScrollRange {
    const height = scrollViewportH(decl, i, laid.target.buf[i]);
    const extent = contentHLaid(decl, i, laid.target.asSlice());
    const most: f32 = if (height > 0.0) nonnegF32(extent - height) else 0.0;
    return ScrollRange{
        key: id.bits, height: height, most: most, overscroll: decl.overscroll(i), reader_hidden: false,
    };
}

/// Unclipped presented bounds of one draggable or `View.on_input` node under a confirmed stamp.
pub struct DisplayedRect {
    key: u64 = 0,
    rect: Rect = Rect{},
    fn eql(other: DisplayedRect): bool { return _.key == other.key && _.rect.eql(other.rect); }
}

/// Focused, enabled, non-occluded `View.on_input` node clipped out of the visible viewport.
pub struct FocusedInputRoute {
    target: Target = Target{},
    rect: Rect = Rect{},
    fn eql(other: FocusedInputRoute): bool { return _.target.eql(other.target) && _.rect.eql(other.rect); }
}

/// Confirmed `(node, overlay, occluded)` layer of a `KeyBind` slot or displayed field.
pub struct DisplayedKey {
    node: u32 = NO_NODE, overlay: bool = false, occluded: bool = false,
    fn eql(other: DisplayedKey): bool {
        return _.node == other.node && _.overlay == other.overlay && _.occluded == other.occluded;
    }
}

/// Presented single-line field geometry captured alongside its `AuthorityFieldRoute` stops.
pub struct DisplayedField {
    target: Target = Target{},
    text_rect: Rect = Rect{},
    text_align: TextAlign = TextAlign.Left, slide_dx: f32 = 0.0, wide_field: bool = false, line_w: f32 = 0.0,
    value_len: u32 = 0,
    layer: DisplayedKey = DisplayedKey{},
}

struct OffscreenFieldPair {
    route: AuthorityFieldRoute = AuthorityFieldRoute{},
    layer: DisplayedKey = DisplayedKey{},
}

struct FieldSlidePair { dx: f32 = 0.0, min_w: f32 = 0.0, }
fn frameKeysCap(cap: usize): usize { return if (cap == 0) 0 else (if (32 > cap) 32 else cap); }
fn routingBackdropsCap(cap: usize): usize { return if (cap == 0) 0 else (if (8 > cap / 8) 8 else cap / 8); }

/// Confirmed route sidecar data paired 1:1 with a `RouteTable` stamp across staging/submission/display.
pub struct FrameData {
    block: usize? = null, focus: Target? = null, focused_field: AuthorityFieldRoute? = null,
    focused_field_layer: DisplayedKey? = null, focused_input: FocusedInputRoute? = null, top_modal: u32? = null,
    tabs: ManagedVec<Target>, scrolls: ManagedVec<ScrollRange>, editors: ManagedVec<EditorTarget>,
    fields: ManagedVec<DisplayedField>, drags: ManagedVec<DisplayedRect>, inputs: ManagedVec<DisplayedRect>,
    keys: ManagedVec<DisplayedKey>, occluded: ManagedVec<Id>,
    static fn init(alloc: std.mem.Allocator, cap: usize): FrameData ! RaiiColError {
        let f = FrameData{
            tabs: ManagedVec<Target>.init(alloc), scrolls: ManagedVec<ScrollRange>.init(alloc),
            editors: ManagedVec<EditorTarget>.init(alloc), fields: ManagedVec<DisplayedField>.init(alloc),
            drags: ManagedVec<DisplayedRect>.init(alloc), inputs: ManagedVec<DisplayedRect>.init(alloc),
            keys: ManagedVec<DisplayedKey>.init(alloc), occluded: ManagedVec<Id>.init(alloc),
        };
        let ok = false; defer if (!ok) f.~init();
        if (cap > 0) {
            f.tabs.reserve(cap)?; f.scrolls.reserve(cap)?; f.editors.reserve(cap)?; f.fields.reserve(cap)?;
            f.drags.reserve(cap)?; f.inputs.reserve(cap)?;
            f.keys.reserve(frameKeysCap(cap))?;
            f.occluded.reserve(cap)?;
        }
        ok = true;
        return f;
    }
    fn clear(*_) {
        _.block = null; _.focus = null; _.focused_field = null; _.focused_field_layer = null;
        _.focused_input = null; _.top_modal = null;
        _.tabs.clearRetainingCapacity(); _.scrolls.clearRetainingCapacity(); _.editors.clearRetainingCapacity();
        _.fields.clearRetainingCapacity(); _.drags.clearRetainingCapacity(); _.inputs.clearRetainingCapacity();
        _.keys.clearRetainingCapacity(); _.occluded.clearRetainingCapacity();
    }
    fn isOccluded(id: Id): bool {
        const os = _.occluded.asSlice(); let i: usize = 0;
        while (i < os.len) : (i += 1) { if (os[i].eql(id)) return true; } return false;
    }
    fn deinit(*_) { _.~init(); }
    ~init() {
        _.tabs.~init(); _.scrolls.~init(); _.editors.~init(); _.fields.~init(); _.drags.~init();
        _.inputs.~init(); _.keys.~init(); _.occluded.~init();
    }
}

// ============================================================================
// Pure Route Lookup & Hit Walking Helpers
// ============================================================================

pub fn fieldInList(list: []const DisplayedField, target: Target): DisplayedField? {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (list[i].target.eql(target)) return list[i]; } return null;
}

pub fn scrollInList(list: []const ScrollRange, key_val: u64): ScrollRange? {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (list[i].key == key_val) return list[i]; } return null;
}

pub fn rectInList(list: []const DisplayedRect, key_val: u64): Rect? {
    let i: usize = 0;
    while (i < list.len) : (i += 1) { if (list[i].key == key_val) return list[i].rect; } return null;
}

pub fn hasLiveRoute(table: &RouteTable, lane: Lane, target: Target): bool {
    const rs = table.rows.asSlice(); let i: usize = 0;
    while (i < rs.len) : (i += 1) {
        if (rs[i].lane == lane) {
            if (t := rs[i].target) { if (t.eql(target)) return true; } } } return false;
}

/// Picks the front-most non-secondary region in `lane` strictly below `before`.
pub fn pickPrimaryBelow(table: &RouteTable, lane: Lane, x: f32, y: f32, before: usize): PickRow? {
    let cursor = before;
    while (true) {
        const res = pickBelow(table, lane, x, y, cursor) ?? return null;
        if (lane == Lane.Control && res.pick.target.action == Action.Secondary.toU32()) {
            cursor = res.row_idx;
            continue;
        }
        return res;
    }
}

fn emptyDisplayedLayer(): DisplayedKey {
    return DisplayedKey{ node: NO_NODE, overlay: false, occluded: false };
}

fn fieldDisplayedLayer(shown: &Shown, field: FieldBinding): DisplayedKey {
    const index: usize = field.node as usize;
    if (index >= shown.liveRowLen() || !shown.id.buf[index].eql(field.id)) { return emptyDisplayedLayer(); }
    return DisplayedKey{ node: field.node, overlay: shown.style.buf[index].overlay, occluded: false };
}

/// Returns the confirmed `(node, overlay)` layer of an onscreen or focused offscreen single-line field.
pub fn displayedFieldLayer(frame: &FrameData, target: Target): DisplayedKey {
    if (displayed := fieldInList(frame.fields.asSlice(), target)) return displayed.layer;
    if (offscreen := frame.focused_field) {
        if (offscreen.target.eql(target)) {
            if (offscreen_layer := frame.focused_field_layer) return offscreen_layer;
        }
    }
    return emptyDisplayedLayer();
}

fn fieldSlideInfo(shown: &Shown, node: usize, cursor: *usize): FieldSlidePair {
    const n = shown.field_slides.len;
    if (n == 0) return FieldSlidePair{};
    if (cursor.* > 0 && (cursor.* >= n || (shown.field_slides.buf[cursor.*].node as usize) > node)) { cursor.* = 0; }
    while (cursor.* < n && (shown.field_slides.buf[cursor.*].node as usize) < node) { cursor.* += 1; }
    if (cursor.* < n && (shown.field_slides.buf[cursor.*].node as usize) == node) {
        const sl = shown.field_slides.buf[cursor.*];
        return FieldSlidePair{ dx: sl.dx, min_w: sl.min_w };
    }
    return FieldSlidePair{};
}

fn fieldTextAlign(st: Style, font: Font): TextAlign { if (ta := st.text_align) return ta; return font.text_align; }
fn fieldLineWidth(decl: &Decl, laid: &Laid, f: FieldBinding, stops: []const GlyphStop): f32 {
    if (f.stop_count > 0) {
        const last: usize = (f.first_stop as usize) + (f.stop_count as usize) - 1;
        if (last < stops.len && isFiniteF32(stops[last].x) && stops[last].x >= 0.0) { return stops[last].x; } }
            const i: usize = f.node as usize;
    if (i < laid.line.len && i < decl.len()) return nonnegF32(laid.line.buf[i]);
    return 0.0;
}

fn findDeclNode(d: &Decl, m: &Membership, use_m_index: bool, id: Id): u32? {
    if (!(use_m_index && m.ids.len == d.len() && !m.index.duplicates)) return d.find(id);
    if (ix := m.index.find(m.ids.asSlice(), id)) {
        if (ix < d.len() && d.id.buf[ix].eql(id)) return ix as u32;
        return d.find(id);
    }
    return null;
}

fn isOcclusionTarget(d: &Decl, meta: &RouteMeta, i: usize, focus: Id): bool {
    return isButtonKind(d.kind.buf[i])
        || d.msg.buf[i] != null
        || isDraggableNode(meta, i)
        || isInputHandlerNode(meta, i)
        || isRightClickNode(meta, i)
        || (!focus.isNone() && d.id.buf[i].eql(focus));
}

fn collectModalBackdrops(d: &Decl, s: &Shown, out: *ManagedVec<u32>): u32? ! RaiiColError {
    out.clearRetainingCapacity();
    if (!d.has_overlay || d.len() == 0 || d.len() != (s.exiting_from as usize)) return null;
    const vp = backdropViewport(s); const has_vp = !isNoClip(vp); const d_len = d.len();
    const s_live = s.liveRowLen();
    const n: usize = if (d_len < s_live) d_len else s_live;
    let top: u32? = null; let m: usize = 0;
    while (m < n) : (m += 1) {
        if (cover := modalBackdropCover(d, s, m)) {
            out.push(m as u32)?;
            if (has_vp && clipTo(cover, vp).eql(vp)) top = m as u32;
        }
    }
    return top;
}

fn focusedOffscreenField(
    window: u64, m: &Membership, d: &Decl, meta: &RouteMeta, shown: &Shown, fields: []const FieldBinding,
): OffscreenFieldPair? {
    const d_len = d.len(); const s_live = shown.liveRowLen();
    const n: usize = if (d_len < s_live) d_len else s_live;
    let idx: usize = 0;
    while (idx < fields.len) : (idx += 1) {
        const f = fields[idx];
        if (f.kind != FieldKind.SingleLine || f.read_only) continue;
        const i: usize = f.node as usize;
        if (i >= n || i >= shown.state.len || !shown.id.buf[i].eql(f.id)) continue;
        if ((shown.state.buf[i] & FOCUS) == 0) continue;
        if (!isFiniteF32(shown.alpha.buf[i]) || !(shown.alpha.buf[i] > 0.0)) return null;
        const at = shown.presented.buf[i];
        if (!finiteRect(at) || !(at.w > 0.0 && at.h > 0.0)) return null;
        const clipped = clipTo(shown.clip.buf[i], at);
        if (clipped.w > 0.0 && clipped.h > 0.0) return null;
        if (nodeInDisabledSubtree(d, meta, i) || focusOccluded(d, shown, f.id)) return null;
        const probe = Hit{
            id: f.id, node: f.node, at: Rect.zero(), kind: NodeKind.Button,
            overlay: false, blocks: false, clip: Rect.zero(), clip_radii: CornerRadii{},
        };
        if (target := m.projected(probe)) {
            if (target.window == window && target.action == Action.Field.toU32()) {
                const route = AuthorityFieldRoute{
                    target: target, kind: f.kind, text_rev: f.text_rev, first_stop: 0, stop_count: 0,
                };
                return OffscreenFieldPair{ route: route, layer: fieldDisplayedLayer(shown, f) };
            }
        }
        return null;
    }
    return null;
}

fn focusedOffscreenInput(
    window: u64, m: &Membership, d: &Decl, meta: &RouteMeta, shown: &Shown,
    focus: Id, use_m_index: bool,
): FocusedInputRoute? {
    if (focus.isNone() || !d.has_routes) return null;
    const n = d.len();
    const ix = findDeclNode(d, m, use_m_index, focus) ?? return null;
    const i: usize = ix as usize;
    if (i >= n || i >= shown.liveRowLen()) return null;
    if (!shown.id.buf[i].eql(focus) || isScrollKind(d.kind.buf[i]) || !isInputHandlerNode(meta, i)) return null;
    if (!isFiniteF32(shown.alpha.buf[i]) || !(shown.alpha.buf[i] > 0.0)) return null;
    const at = shown.presented.buf[i];
    if (!finiteRect(at) || !(at.w > 0.0 && at.h > 0.0)) return null;
    const clipped = clipTo(shown.clip.buf[i], at);
    if (clipped.w > 0.0 && clipped.h > 0.0) return null;
    if (nodeInDisabledSubtree(d, meta, i) || focusOccluded(d, shown, focus)) return null;
    const probe = Hit{
        id: focus, node: ix, at: Rect.zero(), kind: NodeKind.Button,
        overlay: false, blocks: false, clip: Rect.zero(), clip_radii: CornerRadii{},
    };
    if (target := m.projected(probe)) {
        if (target.window == window
            && (target.action == Action.Press.toU32() || target.action == Action.Field.toU32())) {
            return FocusedInputRoute{ target: target, rect: at };
        }
    }
    return null;
}

/// Freezes enclosing `View.on_input` handlers at `(x, y)` before the first callback.
pub fn collectHoverPath(
    path: *ManagedVec<InputTarget>, routes: &RouteTable, frame: &FrameData, displayed: &RouteTable,
    a: &AuthorityRegistry, m: &Membership,
    x: f32, y: f32,
): void ! RaiiColError {
    path.clearRetainingCapacity();
    if (frame.inputs.len == 0) return;
    const top_res = pickPrimaryBelow(routes, Lane.Control, x, y, routes.rows.len) ?? return;
    if (admit(a, top_res.pick) == null) return;
    const frozen = !routes.stamp.eql(displayed.stamp);
    if (frozen && !hasLiveRoute(displayed, Lane.Control, top_res.pick.target)) return;
    let child = top_res.pick.target.owner; let i = top_res.row_idx + 1;
    while (i > 0) {
        i -= 1;
        const area = routes.rows.buf[i];
        if (t := area.target) {
            if (area.lane != Lane.Control || !m.isMemberInputHandler(t.owner) || !m.inSubtree(child, t.owner)) continue;
            if (rectInList(frame.inputs.asSlice(), t.owner.key) == null) continue;
            if (admit(a, Pick{ stamp: routes.stamp, target: t }) == null) return;
            if (frozen && !hasLiveRoute(displayed, Lane.Control, t)) return;
            path.push(InputTarget{ owner: t.owner, window: t.window, epoch: t.epoch })?;
            if (path.len == frame.inputs.len) return;
            child = t.owner;
        } else { if (rectOk(area) && rectHolds(area, x, y)) return; }
    }
}

// ============================================================================
// Resident `Routing` Projection Engine
// ============================================================================

pub enum RouteWalk: u8 {
    PrimaryOnly = 0, IncludeSecondary = 1,
}

pub struct InputPickResult {
    pick: Pick = Pick{},
    rect: Rect = Rect{},
    row_idx: usize = 0,
}

pub struct ScrollPickResult {
    range: ScrollRange = ScrollRange{},
    row_idx: usize = 0,
}

/// Resident routing pipeline owning staged/submitted/displayed `FrameData`, overlay layering,
/// pointer-batch freeze snapshots, and hover path scratch.
pub struct Routing {
    window: u64 = 0, revision: u64 = 0, routes_hash: u64 = 0, prepared: Stamp? = null, current: usize? = null,
    overlays: ManagedVec<Region>, scratch: RouteTable, staged: FrameData, submitted: FrameData,
    displayed: FrameData, pointer_routes: RouteTable, pointer_frame: FrameData, pointer_frozen: bool = false,
    hover_path: ManagedVec<InputTarget>, published_path: ManagedVec<InputTarget>,
    preserve_pointer: bool = false, backdrops: ManagedVec<u32>,
    static fn init(alloc: std.mem.Allocator, window: u64, cap: usize): Routing ! RaiiColError {
        let scratch = RouteTable.init(alloc, window, cap * 2, cap * 8)?;
        let ok_s = false; defer if (!ok_s) scratch.~init();
        let ptr_rt = RouteTable.init(alloc, window, 0, 0)?;
        let ok_pr = false; defer if (!ok_pr) ptr_rt.~init();
        let ptr_fr = FrameData.init(alloc, 0)?;
        let ok_pf = false; defer if (!ok_pf) ptr_fr.~init();
        let staged = FrameData.init(alloc, cap)?;
        let ok_st = false; defer if (!ok_st) staged.~init();
        let submitted = FrameData.init(alloc, cap)?;
        let ok_su = false; defer if (!ok_su) submitted.~init();
        let displayed = FrameData.init(alloc, cap)?;
        let ok_di = false; defer if (!ok_di) displayed.~init();
        let r = Routing{
            window: window, overlays: ManagedVec<Region>.init(alloc), scratch: move scratch,
            staged: move staged, submitted: move submitted, displayed: move displayed,
            pointer_routes: move ptr_rt, pointer_frame: move ptr_fr,
            hover_path: ManagedVec<InputTarget>.init(alloc),
            published_path: ManagedVec<InputTarget>.init(alloc), backdrops: ManagedVec<u32>.init(alloc),
        };
        ok_s = true; ok_pr = true; ok_pf = true; ok_st = true; ok_su = true; ok_di = true;
        let ok = false; defer if (!ok) r.~init();
        if (cap > 0) { r.overlays.reserve(cap * 2)?; r.backdrops.reserve(routingBackdropsCap(cap))?; } ok = true;
        return r;
    }

    /// Snapshots `src` and `displayed` once before the first mid-batch route step.
    fn freezePointer(*_, src: &RouteTable): void ! RaiiColError {
        if (_.pointer_frozen) return;
        _.pointer_routes.copyFrom(src)?;
        _.pointer_frame.block = _.displayed.block;
        _.pointer_frame.scrolls.clearRetainingCapacity();
        _.pointer_frame.scrolls.appendSlice(_.displayed.scrolls.asSlice())?;
        _.pointer_frame.fields.clearRetainingCapacity();
        _.pointer_frame.fields.appendSlice(_.displayed.fields.asSlice())?;
        _.pointer_frame.drags.clearRetainingCapacity();
        _.pointer_frame.drags.appendSlice(_.displayed.drags.asSlice())?;
        _.pointer_frame.inputs.clearRetainingCapacity();
        _.pointer_frame.inputs.appendSlice(_.displayed.inputs.asSlice())?;
        _.pointer_frozen = true;
    }
    fn unfreezePointer(*_) { _.pointer_frozen = false; }
    fn addRegion(*_, overlay: bool, area: Region): void ! RaiiColError {
        if (overlay) { _.overlays.push(area)?; } else { _.scratch.rows.push(area)?; } }  fn pushField( *_,
            target: Target, decl: &Decl, laid: &Laid, shown: &Shown, fields: []const FieldBinding,
            editors: []const EditorTarget, stops: []const GlyphStop, slide: *usize, ): void ! RaiiColError {
        let idx: usize = 0;
        while (idx < fields.len) : (idx += 1) {
            const f = fields[idx];
            if (f.id.bits != target.owner.key) continue;
            if (f.read_only) return;
            const first_stop: u32 = _.scratch.stops.len as u32;
            const first: usize = f.first_stop as usize;
            const end_k: usize = first + (f.stop_count as usize);
            let k = first;
            while (k < end_k && k < stops.len) : (k += 1) { _.scratch.stops.push(stops[k])?; }
            _.scratch.fields.push(AuthorityFieldRoute{
                target: target, kind: f.kind, text_rev: f.text_rev, first_stop: first_stop,
                stop_count: f.stop_count,
            })?;
            if (f.kind == FieldKind.SingleLine) {
                const i: usize = f.node as usize;
                const at = if (i < shown.presented.len) shown.presented.buf[i] else Rect.zero();
                const st = if (i < shown.style.len) shown.style.buf[i] else decl.styleOf(i);
                const text_rect = buttonTextRectIn(at, st.pad, laid.isCellMedium());
                const font = if (i < decl.font.len) decl.font.buf[i] else Font.body();
                const sl = fieldSlideInfo(shown, i, slide);
                _.staged.fields.push(DisplayedField{
                    target: target, text_rect: text_rect, text_align: fieldTextAlign(st, font), slide_dx: sl.dx,
                    wide_field: sl.min_w > text_rect.w, line_w: fieldLineWidth(decl, laid, f, stops),
                    value_len: f.value_len, layer: fieldDisplayedLayer(shown, f),
                })?;
            }
            let ei: usize = 0;
            while (ei < editors.len) : (ei += 1) {
                if (editors[ei].field.eql(f.id)) { _.staged.editors.push(editors[ei])?; break; } } return;
        }
    }
    fn pushRegion(
        *_,
        h: Hit, m: &Membership, decl: &Decl, laid: &Laid, shown: &Shown, meta: &RouteMeta,
        fields: []const FieldBinding, editors: []const EditorTarget, stops: []const GlyphStop, slide: *usize,
    ): void ! RaiiColError {
        const rect = h.at;
        const rad_arr: [4]f32 = [h.clip_radii.tl, h.clip_radii.tr, h.clip_radii.br, h.clip_radii.bl];
        let area = Region{ x: rect.x, y: rect.y, w: rect.w, h: rect.h, target: null };
        if (hasClipRadii(rad_arr)) {
            area.clip_x = h.clip.x; area.clip_y = h.clip.y; area.clip_w = h.clip.w; area.clip_h = h.clip.h;
            area.r_tl = h.clip_radii.tl; area.r_tr = h.clip_radii.tr; area.r_br = h.clip_radii.br;
            area.r_bl = h.clip_radii.bl;
        }
        const node_ix: usize = h.node as usize;
        const cards = shown.cards(); let ck: usize = 0;
        while (ck < cards.len) : (ck += 1) {
            if (!cards[ck].isStretch() && node_ix >= cards[ck].start_row && node_ix < cards[ck].end_row) {
                const root = cards[ck].start_row; const b = shown.presented.buf[root];
                area.degrees = shown.style.buf[root].rotation;
                area.pivot_x = b.x + b.w * shown.style.buf[root].anchor_x;
                area.pivot_y = b.y + b.h * shown.style.buf[root].anchor_y;
                break;
            }
        }
        if (h.blocks) _.addRegion(h.overlay, area)?;
        const is_btn = isButtonKind(h.kind); const is_scr = isScrollKind(h.kind);
        if (!is_btn && !is_scr) return;
        const target = m.projected(h) ?? return;
        if (target.window != _.window) return;
        let reg = area;
        reg.lane = if (is_scr) Lane.Scroll else Lane.Control;
        reg.target = target;
        _.addRegion(h.overlay, reg)?;
        if (is_btn && target.action != Action.Secondary.toU32()) { _.staged.tabs.push(target)?; } if (is_scr) {
            _.staged.scrolls.push(laidScrollRange(decl, laid, node_ix, h.id))?;
        } else if (target.action == Action.Field.toU32()) {
            _.pushField(target, decl, laid, shown, fields, editors, stops, slide)?;
        } else if (isDraggableNode(meta, node_ix)) {
            const at = if (node_ix < shown.presented.len) shown.presented.buf[node_ix] else h.at;
            _.staged.drags.push(DisplayedRect{ key: target.owner.key, rect: at })?;
        }
        if (!is_scr && isInputHandlerNode(meta, node_ix)) {
            const at = if (node_ix < shown.presented.len) shown.presented.buf[node_ix] else h.at;
            _.staged.inputs.push(DisplayedRect{ key: target.owner.key, rect: at })?;
        }
    }

    /// Stages the frame's routes, prepares `latch`, and optionally returns the hover pick at `(px, py)`.
    fn prepareAt(
        *_,
        latch: *DisplayedLatch, m: &Membership, d: &Decl, laid: &Laid, shown: &Shown, meta: &RouteMeta,
        hits: []const Hit, fields: []const FieldBinding, editors: []const EditorTarget, stops: []const GlyphStop,
        pick_hover: bool, px: f32, py: f32, focus: Id, use_m_index: bool,
    ): Pick? ! RaiiColError {
        _.revision += 1;
        const stamp = Stamp{ window: _.window, rev: _.revision };
        _.scratch.stamp = stamp;
        _.staged.clear();
        _.staged.block = _.current;
        _.overlays.clearRetainingCapacity(); _.backdrops.clearRetainingCapacity();
        const live = shown.liveRowLen();
        const aligned = d.len() == (shown.exiting_from as usize);
        const top_modal: u32? = if (aligned && d.has_overlay) (collectModalBackdrops(d, shown, *_.backdrops)?) else null;
        let span = FrameSpan{};
        const check_scroll_modal = _.backdrops.len > 0 || (!aligned && d.has_overlay);
        let scroll_modal: ModalRange? = null; let slide: usize = 0;
        let hi: usize = 0;
        while (hi < hits.len) : (hi += 1) {
            const h = hits[hi]; const prev_scrolls = _.staged.scrolls.len;
            _.pushRegion(h, m, d, laid, shown, meta, fields, editors, stops, *slide)?;
            if (check_scroll_modal && _.staged.scrolls.len > prev_scrolls) {
                let modal = ModalRange{};
                if (mr := scroll_modal) {
                    modal = mr;
                } else { modal = activeModalRange(d, shown); scroll_modal = modal; }
                if (modal.depth > 0) {
                    const ix: usize = h.node as usize;
                    const hidden = !aligned || ix < modal.start || ix >= modal.end
                        || !d.id.buf[ix].eql(h.id) || !shown.id.buf[ix].eql(h.id)
                        || nodeOccludedByCached(d, shown, ix, _.backdrops.asSlice(), *span);
                    _.staged.scrolls.buf[prev_scrolls].reader_hidden = hidden;
                }
            }
        }
        _.hover_path.clearRetainingCapacity(); _.published_path.clearRetainingCapacity();
        if (_.staged.inputs.len > 0) {
            _.hover_path.reserve(_.staged.inputs.len)?; _.published_path.reserve(_.staged.inputs.len)?;
        }
        if (off := focusedOffscreenField(_.window, m, d, meta, shown, fields)) {
            _.staged.focused_field = off.route; _.staged.focused_field_layer = off.layer;
        }
        _.staged.focused_input = focusedOffscreenInput(_.window, m, d, meta, shown, focus, use_m_index);
        if (_.current != null && d.keys.len > 0 && aligned) {
            _.staged.top_modal = top_modal;
            const ks = d.keys.asSlice(); let ki: usize = 0;
            while (ki < ks.len) : (ki += 1) {
                const k = ks[ki]; const is_owned = !k.owner.isNone();
                const ref_id = if (is_owned) k.owner else k.scope;
                let node: u32 = NO_NODE; let overlay = false; let occluded = false;
                if (!ref_id.isNone()) {
                    if (ix := findDeclNode(d, m, use_m_index, ref_id)) {
                        const u: usize = ix as usize;
                        if (u < live && shown.id.buf[u].eql(ref_id)) {
                            const visible = !is_owned || (
                                isFiniteF32(shown.alpha.buf[u]) && shown.alpha.buf[u] > 0.0
                                && finiteRect(shown.presented.buf[u])
                                && shown.presented.buf[u].w > 0.0 && shown.presented.buf[u].h > 0.0
                            );
                            if (visible) {
                                node = ix;
                                overlay = shown.style.buf[u].overlay;
                                if (!is_owned && _.backdrops.len > 0
                                    && nodeOccludedByCached(d, shown, u, _.backdrops.asSlice(), *span))
                                    { occluded = true; } } } } if (!is_owned && node == NO_NODE) occluded = true;
                }
                _.staged.keys.push(DisplayedKey{ node: node, overlay: overlay, occluded: occluded })?;
            }
        }
        if (aligned && _.backdrops.len > 0) {
            const bds = _.backdrops.asSlice(); let i: usize = 0;
            while (i < d.len()) : (i += 1) {
                if (isOcclusionTarget(d, meta, i, focus)) {
                    const unaligned = i >= live || !shown.id.buf[i].eql(d.id.buf[i]);
                    if (unaligned || nodeOccludedByCached(d, shown, i, bds, *span)) {
                        _.staged.occluded.push(d.id.buf[i])?;
                    }
                }
            }
            const ks = d.keys.asSlice();
            i = 0;
            while (i < ks.len) : (i += 1) {
                const k = ks[i];
                if (k.owner.isNone()) continue;
                if (ix := findDeclNode(d, m, use_m_index, k.owner)) {
                    const u: usize = ix as usize;
                    if (u < live && shown.id.buf[u].eql(k.owner)
                        && !isOcclusionTarget(d, meta, u, focus)
                        && nodeOccludedByCached(d, shown, u, bds, *span))
                    { if (!_.staged.isOccluded(k.owner)) _.staged.occluded.push(k.owner)?; }
                }
            }
        }
        _.scratch.rows.appendSlice(_.overlays.asSlice())?;
        let hover: Pick? = null;
        if (pick_hover) {
            if (pr := pickPrimaryBelow(&_.scratch, Lane.Control, px, py, _.scratch.rows.len)) { hover = pr.pick; } }
                if (!latch.prepare(*_.scratch)) {
            _.scratch.rows.clearRetainingCapacity();
            _.scratch.fields.clearRetainingCapacity();
            _.scratch.stops.clearRetainingCapacity();
            _.staged.clear();
            _.prepared = null;
            return null;
        }
        _.prepared = stamp;
        return hover;
    }
    fn prepare(
        *_,
        latch: *DisplayedLatch, m: &Membership, d: &Decl, laid: &Laid, shown: &Shown, meta: &RouteMeta,
        hits: []const Hit, fields: []const FieldBinding, editors: []const EditorTarget, stops: []const GlyphStop,
    ): bool ! RaiiColError {
        * = _.prepareAt(latch, m, d, laid, shown, meta, hits, fields, editors, stops, false, 0.0, 0.0, NO_KEY, false)?;
        return _.prepared != null;
    }
    fn submit(*_, latch: *DisplayedLatch, receipt: Submission): bool {
        if (prep := _.prepared) {
            if (!prep.eql(receipt.stamp)) return false;
        } else { return false; }
        if (!latch.submit(receipt)) return false;
        const old = move _.submitted;
        _.submitted = move _.staged; _.staged = move old;
        _.staged.clear();
        _.prepared = null;
        return true;
    }
    fn confirm(*_, latch: *DisplayedLatch, receipt: Submission, result: Presentation): bool {
        if (!latch.confirm(receipt, result)) return false;
        if (result == Presentation.Displayed) {
            const old = move _.displayed;
            _.displayed = move _.submitted; _.submitted = move old;
        }
        _.submitted.clear();
        return true;
    }
    fn clearProvisionalFocus(*_) { _.staged.focus = null; _.submitted.focus = null; }
    fn stagedHasTab(target: Target): bool {
        const ts = _.staged.tabs.asSlice(); let i: usize = 0;
        while (i < ts.len) : (i += 1) { if (ts[i].eql(target)) return true; } return false;
    }

    /// Auto mode publishes on return from presentation using synthetic submission receipts.
    fn publish(*_, latch: *DisplayedLatch) {
        const stamp = _.prepared ?? return;
        const receipt = Submission{ stamp: stamp, device_gen: 0, fence: stamp.rev };
        if (_.submit(latch, receipt)) { * = _.confirm(latch, receipt, Presentation.Displayed); }
    }

    // ── Query & Hit-Testing Methods Over Confirmed / Frozen Routes ─────────
    fn pointerRoutesLen(latch: &DisplayedLatch): usize {
        return if (_.pointer_frozen) _.pointer_routes.rows.len else latch.visible.rows.len;
    }
    fn control(latch: &DisplayedLatch, a: &AuthorityRegistry, id: Id): Pick? {
        const p = lookupControl(&latch.visible, id.bits) ?? return null;
        if (p.target.action == Action.Secondary.toU32()) return null;
        return if (admit(a, p) != null) p else null;
    }
    fn scrollRangeOf(latch: &DisplayedLatch, a: &AuthorityRegistry, id: Id): ScrollRange? {
        if (id.isNone()) return null;
        const p = lookup(&latch.visible, id.bits, Lane.Scroll) ?? return null;
        if (admit(a, p) == null) return null;
        return scrollInList(_.displayed.scrolls.asSlice(), id.bits);
    }
    fn scrollRangeFor(key_val: u64): ScrollRange? {
        return if (_.pointer_frozen) scrollInList(_.pointer_frame.scrolls.asSlice(), key_val)
            else scrollInList(_.displayed.scrolls.asSlice(), key_val);
    }
    fn dragRectFor(key_val: u64): Rect? {
        return if (_.pointer_frozen) rectInList(_.pointer_frame.drags.asSlice(), key_val)
            else rectInList(_.displayed.drags.asSlice(), key_val);
    }
    fn inputRectFor(key_val: u64): Rect? {
        return if (_.pointer_frozen) rectInList(_.pointer_frame.inputs.asSlice(), key_val)
            else rectInList(_.displayed.inputs.asSlice(), key_val);
    }
    fn displayedInputRectFor(key_val: u64): Rect? { return rectInList(_.displayed.inputs.asSlice(), key_val); }
    fn pointerDisplayedField(target: Target): DisplayedField? {
        return if (_.pointer_frozen) fieldInList(_.pointer_frame.fields.asSlice(), target)
            else fieldInList(_.displayed.fields.asSlice(), target);
    }
    fn hasInputHandlers(): bool {
        if (_.displayed.focused_input != null) return true;
        return if (_.pointer_frozen) (_.pointer_frame.inputs.len > 0) else (_.displayed.inputs.len > 0);
    }

    /// Picks the front-most admitted control or scroll container at `(x, y)`.
    fn pickAt(latch: &DisplayedLatch, a: &AuthorityRegistry, lane: Lane, x: f32, y: f32): Pick? {
        if (!_.pointer_frozen) {
            const res = pickPrimaryBelow(&latch.visible, lane, x, y, latch.visible.rows.len) ?? return null;
            return if (admit(a, res.pick) != null) res.pick else null;
        }
        const res = pickPrimaryBelow(&_.pointer_routes, lane, x, y, _.pointer_routes.rows.len) ?? return null;
        if (admit(a, res.pick) == null) return null;
        return if (hasLiveRoute(&latch.visible, lane, res.pick.target)) res.pick else null;
    }

    /// Resolves confirmed field route for focused `id` (including offscreen focused fields).
    fn fieldRouteFor(latch: &DisplayedLatch, a: &AuthorityRegistry, eph: &Ephemera, id: Id): AuthorityFieldRoute? {
        if (!id.eql(eph.focus)) return null;
        if (p := lookupControl(&latch.visible, id.bits)) {
            if (admit(a, p) != null) return fieldRouteFromTable(&latch.visible, p);
            return null;
        }
        const fr = _.displayed.focused_field ?? return null;
        if (fr.target.owner.key != id.bits) return null;
        if (admit(a, Pick{ stamp: latch.visible.stamp, target: fr.target }) == null) return null;
        return fr;
    }
    fn pointerFieldRouteFor(latch: &DisplayedLatch, a: &AuthorityRegistry, eph: &Ephemera, id: Id): AuthorityFieldRoute? {
        if (!id.eql(eph.focus)) return null;
        if (!_.pointer_frozen) {
            const p = _.control(latch, a, id) ?? return null;
            return fieldRouteFromTable(&latch.visible, p);
        }
        const p = lookupControl(&_.pointer_routes, id.bits) ?? return null;
        if (admit(a, p) == null) return null;
        const fr = fieldRouteFromTable(&_.pointer_routes, p);
        return fr;
    }
    fn nextAdmittedControl(
        latch: &DisplayedLatch, a: &AuthorityRegistry, x: f32, y: f32, before: usize, walk: RouteWalk,
    ): PickRow? {
        let hit: PickRow? = null;
        if (walk == RouteWalk.PrimaryOnly) {
            hit = if (_.pointer_frozen) pickPrimaryBelow(&_.pointer_routes, Lane.Control, x, y, before)
                else pickPrimaryBelow(&latch.visible, Lane.Control, x, y, before);
        } else {
            hit = if (_.pointer_frozen) pickBelow(&_.pointer_routes, Lane.Control, x, y, before)
                else pickBelow(&latch.visible, Lane.Control, x, y, before);
        }
        const pr = hit ?? return null;
        if (admit(a, pr.pick) == null) return null;
        if (_.pointer_frozen && !hasLiveRoute(&latch.visible, Lane.Control, pr.pick.target)) return null;
        return pr;
    }

    /// Walks front-to-back strictly below `before` to find an admitted `View.on_input` target matching `mask`.
    fn pickInputBelow(
        latch: &DisplayedLatch, a: &AuthorityRegistry, m: &Membership, x: f32, y: f32, before: usize,
        mask: InputMask,
    ): InputPickResult? {
        let cursor = before;
        while (true) {
            const pr = _.nextAdmittedControl(latch, a, x, y, cursor, RouteWalk.PrimaryOnly) ?? return null;
            if (m.memberWantsInput(pr.pick.target.owner, mask)) {
                if (rect := _.inputRectFor(pr.pick.target.owner.key)) {
                    return InputPickResult{ pick: pr.pick, rect: rect, row_idx: pr.row_idx };
                }
            }
            cursor = pr.row_idx;
        }
    }

    /// Front-most admitted scroll range at `(x, y)`.
    fn scrollRangeAt(latch: &DisplayedLatch, a: &AuthorityRegistry, x: f32, y: f32): ScrollRange? {
        const picked = _.pickAt(latch, a, Lane.Scroll, x, y) ?? return null;
        return _.scrollRangeFor(picked.target.owner.key);
    }

    /// Next enclosing admitted scroll range at `(x, y)` strictly below `before` (stops on blockers).
    fn scrollRangeBelow(
        latch: &DisplayedLatch, a: &AuthorityRegistry, x: f32, y: f32, before: usize,
    ): ScrollPickResult? {
        let cursor = before;
        while (true) {
            const hit = if (_.pointer_frozen) pickBelow(&_.pointer_routes, Lane.Scroll, x, y, cursor)
                else pickBelow(&latch.visible, Lane.Scroll, x, y, cursor);
            const pr = hit ?? return null;
            if (admit(a, pr.pick) == null) return null;
            if (_.pointer_frozen && !hasLiveRoute(&latch.visible, Lane.Scroll, pr.pick.target)) {
                cursor = pr.row_idx;
                continue;
            }
            if (s := _.scrollRangeFor(pr.pick.target.owner.key)) {
                return ScrollPickResult{ range: s, row_idx: pr.row_idx };
            }
            cursor = pr.row_idx;
        }
    }

    /// Captures enclosing `View.on_input` hover paths for pointer dispatch.
    fn captureHoverPath(
        *_,
        latch: &DisplayedLatch, a: &AuthorityRegistry, m: &Membership, x: f32, y: f32,
    ): void ! RaiiColError {
        if (_.pointer_frozen) {
            collectHoverPath(*_.published_path, &latch.visible, &_.displayed, &latch.visible, a, m, x, y)?;
            collectHoverPath(*_.hover_path, &_.pointer_routes, &_.pointer_frame, &latch.visible, a, m, x, y)?;
        } else { collectHoverPath(*_.hover_path, &latch.visible, &_.displayed, &latch.visible, a, m, x, y)?; }
    }

    /// Refreshes `eph.input_focused_rect` from confirmed routes or optional live `shown`.
    fn refreshInputFocusedRect(
        latch: &DisplayedLatch, a: &AuthorityRegistry, m: &Membership, decl: &Decl, shown: &Shown, eph: *Ephemera,
        allow_shown: bool,
    ) {
        const cur = eph.input_focused ?? return;
        if (!inputOwnerLive(a, m, cur)) return;
        if (p := _.control(latch, a, Id{ bits: cur.owner.key })) {
            if (p.target.owner.eql(cur.owner) && p.target.window == cur.window && p.target.epoch == cur.epoch) {
                if (r := _.displayedInputRectFor(cur.owner.key)) { eph.input_focused_rect = r; return; } } }
                    if (fi := _.displayed.focused_input) {
            if (fi.target.owner.eql(cur.owner) && fi.target.window == cur.window && fi.target.epoch == cur.epoch) {
                eph.input_focused_rect = fi.rect;
                return;
            }
        }
        if (allow_shown) {
            if (node := decl.find(Id{ bits: cur.owner.key })) {
                const i: usize = node as usize;
                if (i < shown.id.len && i < shown.presented.len && shown.id.buf[i].bits == cur.owner.key
                    && i < decl.owner_gen.len && decl.owner_gen.buf[i] == cur.owner.gen) {
                    const at = shown.presented.buf[i];
                    if (finiteRect(at) && at.w > 0.0 && at.h > 0.0) { eph.input_focused_rect = at; } } } } } 
                        fn deinit(*_) { _.~init(); } ~init() {
        _.overlays.~init(); _.scratch.~init(); _.staged.~init(); _.submitted.~init(); _.displayed.~init();
        _.pointer_routes.~init(); _.pointer_frame.~init(); _.hover_path.~init(); _.published_path.~init();
        _.backdrops.~init();
    }
}

// ============================================================================
// Secondary Right-Click Picking & Unified Pointer / Wheel / Key / IME Router
// ============================================================================

/// Walks front-to-back below `before` to resolve a right-click into either a `View.on_input`
/// handler (with optional `self_right_click` fallback) or a direct secondary action pick.
pub fn pickRightButtonBelow(
    comptime Msg: type,
    routing: &Routing, latch: &DisplayedLatch, a: &AuthorityRegistry, m: &Membership,
    bindings: []const Bindings<Msg>, x: f32, y: f32, before: usize,
): SecondaryHit? {
    const block_opt: usize? = if (!m.has_right_click) null
        else if (routing.pointer_frozen) routing.pointer_frame.block
        else routing.displayed.block;
    let cursor = before;
    while (true) {
        const pr = routing.nextAdmittedControl(latch, a, x, y, cursor, RouteWalk.IncludeSecondary) ?? return null;
        let self_rc: Pick? = null;
        if (b_idx := block_opt) {
            if (b_idx < bindings.len && m.memberHasRightClick(pr.pick.target.owner)
                && bindings[b_idx].hasRightClick(pr.pick.target.owner.key)) { self_rc = pr.pick; } }
                if (pr.pick.target.action == Action.Secondary.toU32()) {
            if (rc_pick := self_rc) return SecondaryHit{ .Action = rc_pick };
            return null;
        }
        if (m.memberWantsInput(pr.pick.target.owner, InputMask.of(InputFlag.Down))) {
            if (rect := routing.inputRectFor(pr.pick.target.owner.key)) {
                return SecondaryHit{
                    .Input = SecondaryInputHit{
                        pick: pr.pick, rect: rect, index: pr.row_idx, self_right_click: self_rc,
                    },
                };
            }
        }
        if (rc_pick := self_rc) return SecondaryHit{ .Action = rc_pick };
        cursor = pr.row_idx;
    }
}

/// Kind of routed outcome returned by the unified Pointer/Wheel/Key/IME router.
pub enum RouteOutcomeKind: u8 {
    Ignored = 0, PopupDismissed = 1, HoverChanged = 2, PressStarted = 3, ClickActivated = 4, SecondaryActivated = 5,
    DragStarted = 6, DragMoved = 7, DragEnded = 8, ScrollMoved = 9, OverscrollPulled = 10, FocusChanged = 11,
    ShortcutFired = 12, KeyRoutedToField = 13, KeyRoutedToInput = 14, ImePreeditUpdated = 15, ImeCommitted = 16,
}

/// Deterministic event routing outcome produced by `routeInput`.
pub struct RouteOutcome {
    kind: RouteOutcomeKind = RouteOutcomeKind.Ignored, target_id: Id = NO_KEY, msg_slot: u32? = null,
    dismiss: DismissOutcome = DismissOutcome{},
    need_paint: bool = false,
}

/// Matches a `(key_code, mods)` keyboard chord against confirmed non-occluded shortcuts in `routing.displayed`.
pub fn matchConfirmedShortcut(
    comptime Msg: type,
    routing: &Routing, a: &AuthorityRegistry,
    bindings: []const Bindings<Msg>, key_code: u32, mods: u16, focus_id: Id,
): u32? {
    const b_idx = routing.displayed.block ?? return null;
    if (b_idx >= bindings.len) return null;
    const scs = bindings[b_idx].keys.asSlice();
    const dkeys = routing.displayed.keys.asSlice();
    let i: usize = 0;
    while (i < scs.len) : (i += 1) {
        const sc = scs[i];
        if (sc.binding.key_code != key_code || sc.binding.mods != mods) continue;
        const target = sc.target ?? continue;
        const right = a.right(target.owner.key) ?? continue;
        if (!right.enabled || !right.target.eql(target)) continue;
        if (i < dkeys.len && dkeys[i].occluded) continue;
        if (!sc.binding.owner.isNone()) {
            if (!sc.binding.owner.eql(focus_id)) continue;
            if (routing.displayed.isOccluded(sc.binding.owner)) continue;
        }
        return sc.binding.msg;
    }
    return null;
}

fn encodeKeyCode(k: KeyIn): u32 { return ((@intFromEnum(k.kind) as u32) << 24) | (k.code & 0x00FF_FFFF); }
fn encodeModsBits(m: Mods): u16 {
    let bits: u16 = 0;
    if (m.cmd) bits |= 1;
    if (m.shift) bits |= 2;
    if (m.opt) bits |= 4;
    if (m.ctrl) bits |= 8;
    return bits;
}

/// Steps keyboard Tab/Shift+Tab focus order across `routing.displayed.tabs` (live-admitted, non-occluded).
pub fn stepDisplayedTabFocus(
    routing: &Routing, a: &AuthorityRegistry, eph: *Ephemera, reverse: bool,
): Id {
    const tabs = routing.displayed.tabs.asSlice();
    if (tabs.len == 0) return NO_KEY;
    let cur_idx: usize? = null; let i: usize = 0;
    while (i < tabs.len) : (i += 1) {
        if (tabs[i].owner.key == eph.focus.bits) { cur_idx = i; break; } } let step: usize = 0;
    while (step < tabs.len) : (step += 1) {
        let next_i: usize = 0;
        if (ci := cur_idx) {
            next_i = if (reverse) ((ci + tabs.len - 1 - step) % tabs.len) else ((ci + 1 + step) % tabs.len);
        } else { next_i = if (reverse) (tabs.len - 1 - step) else step; }
        const t = tabs[next_i];
        const cand_id = Id{ bits: t.owner.key };
        if (routing.displayed.isOccluded(cand_id)) continue;
        const right = a.right(t.owner.key) ?? continue;
        if (!right.enabled || !right.target.eql(t)) continue;
        * = eph.focusTo(cand_id);
        eph.focus_owner = t.owner;
        return cand_id;
    }
    return NO_KEY;
}

/// Unified Pointer / Wheel / Key / IME event router over `(routing, latch, a, m, eph, bindings)`.
pub fn routeInput(
    comptime Msg: type,
    routing: &Routing, latch: &DisplayedLatch, a: &AuthorityRegistry, m: &Membership, eph: *Ephemera,
    bindings: []const Bindings<Msg>, ev: Input, serial: u64, spring_opt: Spring?,
): RouteOutcome {
    * = eph.followPointer(ev, serial);
    switch (ev.kind) {
        .Move => {
            eph.pointer_x = ev.x; eph.pointer_y = ev.y;
            if (dg := eph.drag) {
                if (dragGripLive(a, m, dg)) {
                    return RouteOutcome{
                        kind: RouteOutcomeKind.DragMoved,
                        target_id: Id{ bits: dg.owner.key },
                        need_paint: true,
                    };
                }
                eph.drag = null;
            }
            const next_hover: Id = if (p := routing.pickAt(latch, a, Lane.Control, ev.x, ev.y)) Id{ bits: p.target.owner.key } else NO_KEY;
            if (eph.hoverTo(next_hover)) {
                return RouteOutcome{ kind: RouteOutcomeKind.HoverChanged, target_id: next_hover, need_paint: true, };
            }
            return RouteOutcome{};
        },
        .Leave, .Cancel => {
            eph.pointer_x = -1.0; eph.pointer_y = -1.0;
            const cleared_hover = eph.hoverTo(NO_KEY);
            const cleared_press = if (ev.kind == SceneInputKind.Cancel) eph.pressTo(NO_KEY) else false;
            return RouteOutcome{
                kind: if (cleared_hover || cleared_press) RouteOutcomeKind.HoverChanged else RouteOutcomeKind.Ignored,
                need_paint: cleared_hover || cleared_press,
            };
        },
        .Down => {
            eph.pointer_x = ev.x; eph.pointer_y = ev.y;
            // Popup stack click-outside dismissal runs before dispatching behind the popup.
            if (eph.popupCount() > 0) {
                const dismiss = eph.dismissOnOutsidePointer(ev.x, ev.y);
                if (dismiss.dismissed_count > 0 || dismiss.consumed_event) {
                    return RouteOutcome{
                        kind: RouteOutcomeKind.PopupDismissed, target_id: dismiss.top_dismissed,
                        dismiss: dismiss, need_paint: true,
                    };
                }
            }
            if (ev.button == Button.Right) {
                if (sh := pickRightButtonBelow(Msg, routing, latch, a, m, bindings, ev.x, ev.y, routing.pointerRoutesLen(latch))) {
                    switch (sh) {
                        .Action rc_pick => {
                            let msg_slot: u32? = null;
                            if (b_idx := routing.displayed.block) {
                                if (b_idx < bindings.len) {
                                    msg_slot = bindings[b_idx].findActionMsg(rc_pick.target.owner.key, ActionSlotKind.Secondary);
                                }
                            }
                            return RouteOutcome{
                                kind: RouteOutcomeKind.SecondaryActivated,
                                target_id: Id{ bits: rc_pick.target.owner.key },
                                msg_slot: msg_slot, need_paint: true,
                            };
                        },
                        .Input ih => {
                            return RouteOutcome{
                                kind: RouteOutcomeKind.PressStarted,
                                target_id: Id{ bits: ih.pick.target.owner.key },
                                need_paint: true,
                            };
                        },
                    }
                }
                return RouteOutcome{};
            }
            if (picked := routing.pickAt(latch, a, Lane.Control, ev.x, ev.y)) {
                const cid = Id{ bits: picked.target.owner.key };
                * = eph.pressTo(cid);
                eph.grip = picked; eph.grip_serial = serial;
                if (picked.target.action == Action.Field.toU32()) {
                    * = eph.focusTo(cid);
                    eph.focus_owner = picked.target.owner; eph.pointer_focus = true;
                }
                if (m.isMemberDraggable(picked.target.owner)) {
                    if (dr := routing.dragRectFor(picked.target.owner.key)) {
                        eph.drag = DragGrip{
                            owner: picked.target.owner, window: picked.target.window,
                            epoch: picked.target.epoch, rect: dr, start_x: ev.x, start_y: ev.y,
                        };
                        return RouteOutcome{ kind: RouteOutcomeKind.DragStarted, target_id: cid, need_paint: true, };
                    }
                }
                return RouteOutcome{ kind: RouteOutcomeKind.PressStarted, target_id: cid, need_paint: true };
            }
            return RouteOutcome{};
        },
        .Up => {
            eph.pointer_x = ev.x; eph.pointer_y = ev.y;
            if (dg := eph.drag) {
                eph.drag = null;
                * = eph.pressTo(NO_KEY);
                return RouteOutcome{
                    kind: RouteOutcomeKind.DragEnded,
                    target_id: Id{ bits: dg.owner.key },
                    need_paint: true,
                };
            }
            const held = eph.grip;
            * = eph.pressTo(NO_KEY);
            if (grip := held) {
                if (admit(a, grip) != null) {
                    if (up_pick := routing.pickAt(latch, a, Lane.Control, ev.x, ev.y)) {
                        if (up_pick.target.owner.eql(grip.target.owner)) {
                            let msg_slot: u32? = null;
                            if (b_idx := routing.displayed.block) {
                                if (b_idx < bindings.len) {
                                    msg_slot = bindings[b_idx].findActionMsg(grip.target.owner.key, ActionSlotKind.Primary);
                                }
                            }
                            return RouteOutcome{
                                kind: RouteOutcomeKind.ClickActivated,
                                target_id: Id{ bits: grip.target.owner.key },
                                msg_slot: msg_slot, need_paint: true,
                            };
                        }
                    }
                }
            }
            return RouteOutcome{};
        },
        .Wheel => {
            let cursor = routing.pointerRoutesLen(latch);
            while (true) {
                const sr_res = routing.scrollRangeBelow(latch, a, ev.x, ev.y, cursor) ?? break;
                const sr = sr_res.range;
                const sid = Id{ bits: sr.key };
                let moved = false;
                if (ev.precise) {
                    if (ev.dy != 0.0 && eph.pan(sid, ev.dy, sr.most, sr.height, ev.time_ns, spring_opt)) moved = true;
                    if (ev.dx != 0.0 && eph.panX(sid, ev.dx, sr.most, sr.height, ev.time_ns, spring_opt)) moved = true;
                } else {
                    if (ev.dy != 0.0 && eph.scrollBy(sid, ev.dy, sr.most, ev.time_ns)) moved = true;
                    if (ev.dx != 0.0 && eph.scrollByX(sid, ev.dx, sr.most, ev.time_ns)) moved = true;
                }
                if (moved) {
                    return RouteOutcome{ kind: RouteOutcomeKind.ScrollMoved, target_id: sid, need_paint: true };
                }
                if (sr.overscroll == Overscroll.Stretch && sr.height > 0.0) {
                    let pulled = false;
                    if (ev.dy != 0.0 && (@abs(ev.dy) * eph.pixel_scale) >= STRETCH_MIN_PULL_PX) {
                        if (eph.stretchPull(sid, ev.dy, sr.height, ev.time_ns)) pulled = true;
                    }
                    if (ev.dx != 0.0 && (@abs(ev.dx) * eph.pixel_scale) >= STRETCH_MIN_PULL_PX) {
                        if (eph.stretchXPull(sid, ev.dx, sr.height, ev.time_ns)) pulled = true;
                    }
                    if (pulled) {
                        return RouteOutcome{
                            kind: RouteOutcomeKind.OverscrollPulled, target_id: sid, need_paint: true,
                        };
                    }
                }
                cursor = sr_res.row_idx;
            }
            return RouteOutcome{};
        },
        .Key => {
            // 1. Escape dismisses the topmost ephemera popup/menu before shortcuts or focus.
            if (ev.key.kind == KeyKind.Escape && eph.popupCount() > 0) {
                const dismiss = eph.dismissOnEscape();
                if (dismiss.dismissed_count > 0 || dismiss.consumed_event) {
                    return RouteOutcome{
                        kind: RouteOutcomeKind.PopupDismissed, target_id: dismiss.top_dismissed,
                        dismiss: dismiss, need_paint: true,
                    };
                }
            }
            // 2. Tab traversal across confirmed, admitted, non-occluded tab stops.
            if (ev.key.kind == KeyKind.Tab && !ev.mods.cmd && !ev.mods.ctrl && !ev.mods.opt) {
                const next_f = stepDisplayedTabFocus(routing, a, eph, ev.mods.shift);
                if (!next_f.isNone()) {
                    return RouteOutcome{ kind: RouteOutcomeKind.FocusChanged, target_id: next_f, need_paint: true, };
                }
            }
            // 3. Confirmed keyboard shortcuts (respecting modal backdrop occlusion).
            const kcode = encodeKeyCode(ev.key); const mbits = encodeModsBits(ev.mods);
            if (sc_msg := matchConfirmedShortcut(Msg, routing, a, bindings, kcode, mbits, eph.focus)) {
                return RouteOutcome{
                    kind: RouteOutcomeKind.ShortcutFired, target_id: eph.focus, msg_slot: sc_msg,
                    need_paint: true,
                };
            }
            // 4. Focused single-line/multi-line field (onscreen or clipped offscreen).
            if (!eph.focus.isNone()) {
                if (fr := routing.fieldRouteFor(latch, a, eph, eph.focus)) {
                    return RouteOutcome{
                        kind: RouteOutcomeKind.KeyRoutedToField,
                        target_id: Id{ bits: fr.target.owner.key },
                        need_paint: true,
                    };
                }
            }
            // 5. Focused `View.on_input` handler (onscreen or offscreen).
            if (fi := eph.input_focused) {
                if (inputOwnerLive(a, m, fi)) {
                    return RouteOutcome{
                        kind: RouteOutcomeKind.KeyRoutedToInput,
                        target_id: Id{ bits: fi.owner.key },
                        need_paint: true,
                    };
                }
            }
            if (off_in := routing.displayed.focused_input) {
                const t = InputTarget{ owner: off_in.target.owner, window: off_in.target.window, epoch: off_in.target.epoch };
                if (inputOwnerLive(a, m, t)) {
                    return RouteOutcome{
                        kind: RouteOutcomeKind.KeyRoutedToInput,
                        target_id: Id{ bits: t.owner.key },
                        need_paint: true,
                    };
                }
            }
            return RouteOutcome{};
        },
        .Composing => {
            if (eph.focus.isNone()) return RouteOutcome{};
            if (routing.fieldRouteFor(latch, a, eph, eph.focus) == null) return RouteOutcome{};
            const c_u32: u32 = ev.caret as u32;
            const changed = eph.setPreedit(eph.focus, ev.text, c_u32, c_u32) catch false;
            return RouteOutcome{
                kind: RouteOutcomeKind.ImePreeditUpdated, target_id: eph.focus, need_paint: changed,
            };
        },
        .Text => {
            if (eph.focus.isNone()) return RouteOutcome{};
            if (routing.fieldRouteFor(latch, a, eph, eph.focus) == null) return RouteOutcome{};
            * = eph.takeCommitPreedit(eph.focus);
            return RouteOutcome{ kind: RouteOutcomeKind.ImeCommitted, target_id: eph.focus, need_paint: true };
        },
        else => return RouteOutcome{},
    }
}
