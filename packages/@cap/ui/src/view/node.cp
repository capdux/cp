// Origin: Ported from _ref/blood/pkg/ui/view.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Declarative View slab node model (`ViewDecl`), style interning palette (`StyleIndex`),
// accessibility marks (`ViewMark`), `CanvasCtx` (strokes & triangles), `MemoBook`,
// `ViewSpringBook`, and Wave 1 `EncodeDecl` projection helpers.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import {
    CAP_ROUND, Color, Id, ImageId, LiveAt, NO_CLIP, NO_KEY, NO_NODE, QUAD_OVERLAY, Rect,
    STROKE_ARC, STROKE_BEZIER, STROKE_LINE, STROKE_OVERLAY, StrokeInst, TriInst, absF32,
    clamp01, isFiniteF32, maxF32, minF32, nonnegF32, strokeInst, triInst, triSolid,
} from "../gpu/abi.cp";
import {
    Align, Font, GridTrack, IconSpec, Insets, Justify, Sizing, SpringSpec, Style,
} from "../style.cp";
import {
    CanvasDrift, CanvasRec, PaintAt, PaintRect, PaintTextAt, strokeIsOverlay,
} from "../gpu/paint.cp";
import {
    EncodeDecl, IconAt, ImageAt, Mark, NodeKind, TextSlide,
} from "../gpu/encodePrimitives.cp";
import { KeyBind } from "./events.cp";

// --- Accessibility / Semantic Mark Constants ---

pub const CHECKED: u8 = 1;
pub const EXPANDED: u8 = 2;
pub const SELECTED: u8 = 4;
pub const DISABLED: u8 = 8;
pub const SELECTABLE: u8 = 16;
pub const VIEW_READ_ONLY: u8 = 32;

/// Payload kind for `ViewMark.extra` (`0` is the node's semantic value from `View.describe`).
pub const VIEW_MARK_VALUE: u8 = 0;
pub const VIEW_MARK_RADIO: u8 = 1;
pub const VIEW_MARK_IMAGE: u8 = 2;
pub const VIEW_MARK_LIVE_POLITE: u8 = 3;
pub const VIEW_MARK_CLICK_LABEL: u8 = 4;
pub const VIEW_MARK_RANGE: u8 = 5;
pub const VIEW_MARK_RANGE_ADJ: u8 = 6;
pub const VIEW_MARK_SLIDER: u8 = 7;
pub const VIEW_MARK_TRAVERSAL: u8 = 8;
pub const VIEW_MARK_FOCUS_REQ: u8 = 9;
pub const VIEW_MARK_PANE_TITLE: u8 = 10;
pub const VIEW_MARK_LOCALE: u8 = 11;
pub const VIEW_MARK_LABEL: u8 = 12;

/// Sentinel slot value for uncached style lookup.
pub const NO_SLOT: u32 = 0xFFFF_FFFF;

/// Full semantic/interaction mark stored preorder-sorted by `node` in `ViewDecl.marks`.
pub struct ViewMark {
    node: u32 = 0,
    is_switch: bool = false,
    is_dialog: bool = false,
    is_heading: bool = false,
    multiline_field: bool = false,
    has_field_label: bool = false,
    field_label_at: u32 = 0,
    field_label_len: u32 = 0,
    decorative: bool = false,
    draggable: bool = false,
    input_mask: u16 = 0,
    right_click: u32? = null,
    extra: u8 = 0,
    flags: u8 = 0,
    value_at: u32 = 0,
    value_len: u32 = 0,
    aux0: u32 = 0,
    aux1: u32 = 0,
    aux2: u32 = 0,
}

/// Shared-element transition binding (`View.shared`).
pub struct Share {
    node: u32 = 0,
    tag: Id = NO_KEY,
}

/// Sticky header offset inside a virtual list window (`ListAt`).
pub struct Sticky {
    row: usize = 0,
    y: f32 = 0.0,
}

/// Virtual list window descriptor passed to `View.openList` / `View.list`.
pub struct ListAt {
    first: usize = 0,
    end: usize = 0,
    top: f32 = 0.0,
    total_h: f32 = 0.0,
    sticky: Sticky? = null,
}

/// Hosted native subview placeholder slot (`View.surface`).
pub struct SurfaceAt {
    node: u32 = 0,
    slot_id: u32 = 0,
}

/// Node-indexed triangle mesh primitive emitted by `View.canvas` or `View.tris`.
pub struct TriAt {
    node: u32 = 0,
    tri: TriInst,
    clip: Rect = Rect{},
}

/// Frame timestamp passed to `View.canvas` painters.
pub struct TimeVal {
    ns: u64 = 0,

    static fn fromNs(ns: u64): TimeVal { return TimeVal{ ns: ns }; }
    fn secs(): f64 { return (_.ns as f64) * 1.0e-9; }
    fn ms(): f64 { return (_.ns as f64) * 1.0e-6; }
}

// --- Canvas Drawing Context (`CTX_STROKES = 256`, `CTX_TRIS = 128`) ---

pub const CTX_STROKES: usize = 256;
pub const CTX_TRIS: usize = 128;

/// Stack-friendly immediate drawing buffer passed to `View.canvas` / `View.canvasStatic`.
/// Holds up to `CTX_STROKES` (256) strokes and `CTX_TRIS` (128) triangles; extras increment
/// `dropped` so `layoutLint` catches `CanvasOverflow`.
pub struct CanvasCtx {
    bounds: Rect = Rect{},
    t_ns: u64 = 0,
    clip: Rect = Rect{},
    overlay: bool = false,
    n: usize = 0,
    tri_n: usize = 0,
    dropped: u64 = 0,
    strokes: ManagedVec<StrokeInst>,
    clips: ManagedVec<Rect>,
    drifts: ManagedVec<CanvasDrift>,
    tris: ManagedVec<TriInst>,
    tri_clips: ManagedVec<Rect>,

    static fn init(alloc: std.mem.Allocator, bounds: Rect, t_ns: u64): CanvasCtx {
        return CanvasCtx{
            bounds: bounds,
            t_ns: t_ns,
            clip: Rect.zero(),
            overlay: false,
            strokes: ManagedVec<StrokeInst>.init(alloc),
            clips: ManagedVec<Rect>.init(alloc),
            drifts: ManagedVec<CanvasDrift>.init(alloc),
            tris: ManagedVec<TriInst>.init(alloc),
            tri_clips: ManagedVec<Rect>.init(alloc),
        };
    }

    fn setClip(*_, clip: Rect) { _.clip = clip; }
    fn clearClip(*_) { _.clip = Rect.zero(); }
    fn setOverlay(*_, overlay: bool) { _.overlay = overlay; }

    fn pushStroke(*_, st: StrokeInst, drift: CanvasDrift): void ! RaiiColError {
        if (_.n >= CTX_STROKES) {
            _.dropped += 1;
            return;
        }
        const caps = if (_.overlay) (st.meta[2] | STROKE_OVERLAY) else st.meta[2];
        const final_st = StrokeInst{
            ctrl: st.ctrl,
            end_w: st.end_w,
            arc: st.arc,
            ink: st.ink,
            meta: [st.meta[0], st.meta[1], caps, st.meta[3]],
        };
        _.strokes.push(final_st)?;
        _.clips.push(_.clip)?;
        _.drifts.push(drift)?;
        _.n += 1;
    }

    fn line(*_, x0: f32, y0: f32, x1: f32, y1: f32, width: f32, ink: Color): void ! RaiiColError {
        const dx = x1 - x0;
        const dy = y1 - y0;
        const len_pt = @sqrt(dx * dx + dy * dy);
        const mx = (x0 + x1) * 0.5;
        const my = (y0 + y1) * 0.5;
        const st = strokeInst(
            x0, y0, mx, my, x1, y1,
            nonnegF32(width) * 0.5, len_pt, 0.0, 1.0, 0.0, 0.0, 0,
            STROKE_LINE, CAP_ROUND, ink, 1.0, NO_CLIP,
        );
        _.pushStroke(st, CanvasDrift.Still)?;
    }

    fn lineWithDrift(*_, x0: f32, y0: f32, x1: f32, y1: f32, width: f32, ink: Color, drift: CanvasDrift): void ! RaiiColError {
        const dx = x1 - x0;
        const dy = y1 - y0;
        const len_pt = @sqrt(dx * dx + dy * dy);
        const mx = (x0 + x1) * 0.5;
        const my = (y0 + y1) * 0.5;
        const st = strokeInst(
            x0, y0, mx, my, x1, y1,
            nonnegF32(width) * 0.5, len_pt, 0.0, 1.0, 0.0, 0.0, 0,
            STROKE_LINE, CAP_ROUND, ink, 1.0, NO_CLIP,
        );
        _.pushStroke(st, drift)?;
    }

    fn bezier(*_, x0: f32, y0: f32, cx: f32, cy: f32, x1: f32, y1: f32, width: f32, ink: Color): void ! RaiiColError {
        const d0 = @sqrt((cx - x0) * (cx - x0) + (cy - y0) * (cy - y0));
        const d1 = @sqrt((x1 - cx) * (x1 - cx) + (y1 - cy) * (y1 - cy));
        const st = strokeInst(
            x0, y0, cx, cy, x1, y1,
            nonnegF32(width) * 0.5, d0 + d1, 0.0, 1.0, 0.0, 0.0, 0,
            STROKE_BEZIER, CAP_ROUND, ink, 1.0, NO_CLIP,
        );
        _.pushStroke(st, CanvasDrift.Still)?;
    }

    fn arc(*_, cx: f32, cy: f32, radius: f32, a0: f32, a1: f32, width: f32, ink: Color): void ! RaiiColError {
        const r = nonnegF32(radius);
        const len_pt = r * absF32(a1 - a0);
        const st = strokeInst(
            cx, cy, a0, a1, r, 0.0,
            nonnegF32(width) * 0.5, len_pt, 0.0, 1.0, 0.0, 0.0, 0,
            STROKE_ARC, CAP_ROUND, ink, 1.0, NO_CLIP,
        );
        _.pushStroke(st, CanvasDrift.Still)?;
    }

    fn tri(*_, ax: f32, ay: f32, bx: f32, by: f32, cx: f32, cy: f32, ink: Color): void ! RaiiColError {
        if (_.tri_n >= CTX_TRIS) {
            _.dropped += 1;
            return;
        }
        const fl: u32 = if (_.overlay) QUAD_OVERLAY else 0;
        const t = triSolid(ax, ay, bx, by, cx, cy, ink, 1.0, NO_CLIP, fl);
        _.tris.push(t)?;
        _.tri_clips.push(_.clip)?;
        _.tri_n += 1;
    }

    fn triGradient(
        *_, ax: f32, ay: f32, bx: f32, by: f32, cx: f32, cy: f32,
        ink_a: Color, ink_b: Color, ink_c: Color,
    ): void ! RaiiColError {
        if (_.tri_n >= CTX_TRIS) {
            _.dropped += 1;
            return;
        }
        const fl: u32 = if (_.overlay) QUAD_OVERLAY else 0;
        const t = triInst(ax, ay, bx, by, cx, cy, ink_a, ink_b, ink_c, 1.0, NO_CLIP, fl);
        _.tris.push(t)?;
        _.tri_clips.push(_.clip)?;
        _.tri_n += 1;
    }

    fn deinit(*_) {
        _.strokes.deinit();
        _.clips.deinit();
        _.drifts.deinit();
        _.tris.deinit();
        _.tri_clips.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Style Palette Open-Addressed Deduplication (`StyleIndex`) ---

const STYLE_EMPTY: u32 = 0xFFFF_FFFF;

/// Open-addressed hash index deduplicating `Style` entries inside `ViewDecl.styles`.
pub struct StyleIndex {
    buckets: ManagedVec<u32>,

    static fn init(alloc: std.mem.Allocator): StyleIndex {
        return StyleIndex{ buckets: ManagedVec<u32>.init(alloc) };
    }

    fn clear(*_) {
        let s = _.buckets.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) { s[i] = STYLE_EMPTY; }
    }

    fn ensureCapacity(*_, styles: []const Style, want: usize): void ! RaiiColError {
        const need = want * 2;
        if (need <= _.buckets.len) return;
        let cap: usize = 16;
        while (cap < need) { cap *= 2; }
        _.buckets.clearRetainingCapacity();
        _.buckets.reserve(cap)?;
        let i: usize = 0;
        while (i < cap) : (i += 1) { _.buckets.appendAssumeCapacity(STYLE_EMPTY); }
        const mask = cap - 1;
        let bs = _.buckets.asMutSlice();
        let j: usize = 0;
        while (j < styles.len) : (j += 1) {
            let b: usize = (styles[j].hashBits() as usize) & mask;
            while (bs[b] != STYLE_EMPTY) { b = (b + 1) & mask; }
            bs[b] = j as u32;
        }
    }

    fn find(styles: []const Style, st: Style): u32? {
        const bs = _.buckets.asSlice();
        if (bs.len == 0) return null;
        const mask = bs.len - 1;
        let b: usize = (st.hashBits() as usize) & mask;
        let steps: usize = 0;
        while (steps < bs.len) : (steps += 1) {
            const slot = bs[b];
            if (slot == STYLE_EMPTY) return null;
            if ((slot as usize) < styles.len && styles[slot as usize].eql(st)) return slot;
            b = (b + 1) & mask;
        }
        return null;
    }

    fn insert(*_, styles: []const Style, slot: u32): void ! RaiiColError {
        _.ensureCapacity(styles, styles.len + 1)?;
        let bs = _.buckets.asMutSlice();
        const mask = bs.len - 1;
        let b: usize = (styles[slot as usize].hashBits() as usize) & mask;
        while (bs[b] != STYLE_EMPTY) { b = (b + 1) & mask; }
        bs[b] = slot;
    }

    fn deinit(*_) { _.buckets.deinit(); }
    ~init() { _.deinit(); }
}

// --- Spring Book for `View.spring` ---

/// Enter/exit spring specification token passed to `View.spring`.
pub struct SpringToken {
    enter: SpringSpec = SpringSpec{ stiffness: 300.0, damping: 30.0, mass: 1.0 },
    exit: SpringSpec = SpringSpec{ stiffness: 300.0, damping: 30.0, mass: 1.0 },

    static fn settle(): SpringToken {
        return SpringToken{
            enter: SpringSpec{ stiffness: 320.0, damping: 32.0, mass: 1.0 },
            exit: SpringSpec{ stiffness: 380.0, damping: 36.0, mass: 1.0 },
        };
    }

    static fn snappy(): SpringToken {
        return SpringToken{
            enter: SpringSpec{ stiffness: 520.0, damping: 38.0, mass: 1.0 },
            exit: SpringSpec{ stiffness: 520.0, damping: 38.0, mass: 1.0 },
        };
    }
}

pub enum MotionPref: u8 {
    Normal = 0,
    Reduced = 1,
    Instant = 2,
}

pub struct ViewSpringEntry {
    id: Id = NO_KEY,
    value: f32 = 0.0,
    velocity: f32 = 0.0,
    target: f32 = 0.0,
    last_ns: u64 = 0,
    seen: u64 = 0,
    prev_value: f32 = 0.0,
    prev_velocity: f32 = 0.0,
    prev_target: f32 = 0.0,
    prev_ns: u64 = 0,
    prev_seen: u64 = 0,
}

pub struct SpringScope {
    len: usize = 0,
}

/// Retains scalar springs driven by `View.spring` across draws with probe rollback support.
pub struct ViewSpringBook {
    entries: ManagedVec<ViewSpringEntry>,
    draw: u64 = 0,
    probing: bool = false,
    pref: MotionPref = MotionPref.Normal,

    static fn init(alloc: std.mem.Allocator): ViewSpringBook {
        return ViewSpringBook{ entries: ManagedVec<ViewSpringEntry>.init(alloc) };
    }

    fn begin(*_) {
        _.draw +%= 1;
        if (_.draw == 0) _.draw = 1;
        let s = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            s[i].prev_value = s[i].value;
            s[i].prev_velocity = s[i].velocity;
            s[i].prev_target = s[i].target;
            s[i].prev_ns = s[i].last_ns;
            s[i].prev_seen = s[i].seen;
        }
    }

    fn undo(*_) {
        let s = _.entries.asMutSlice();
        let write: usize = 0;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].prev_seen != 0) {
                s[i].value = s[i].prev_value;
                s[i].velocity = s[i].prev_velocity;
                s[i].target = s[i].prev_target;
                s[i].last_ns = s[i].prev_ns;
                s[i].seen = s[i].prev_seen;
                if (write != i) s[write] = s[i];
                write += 1;
            }
        }
        _.entries.len = write;
    }

    fn prune(*_) {
        const cur = _.draw;
        let s = _.entries.asMutSlice();
        let write: usize = 0;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].seen == cur) {
                if (write != i) s[write] = s[i];
                write += 1;
            }
        }
        _.entries.len = write;
    }

    fn enterScope(): SpringScope { return SpringScope{ len: _.entries.len }; }
    fn leaveScope(*_) {}

    fn rollbackScope(*_, snap: SpringScope) {
        if (_.entries.len > snap.len) _.entries.len = snap.len;
        _.undo();
    }

    fn hasActive(): bool {
        const s = _.entries.asSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (absF32(s[i].value - s[i].target) > 0.001 || absF32(s[i].velocity) > 0.001) return true;
        }
        return false;
    }

    /// Evaluates or advances spring `id` toward `target` at frame timestamp `now_ns`.
    fn at(*_, id: Id, raw_target: f32, token: SpringToken, now_ns: u64): f32 ! RaiiColError {
        const target: f32 = if (isFiniteF32(raw_target)) raw_target else 0.0;
        let s = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (s[i].id.eql(id)) {
                s[i].seen = _.draw;
                if (_.pref != MotionPref.Normal) {
                    s[i].value = target;
                    s[i].velocity = 0.0;
                    s[i].target = target;
                    s[i].last_ns = now_ns;
                    return target;
                }
                const spec = if (target >= s[i].value) token.enter else token.exit;
                if (now_ns > s[i].last_ns && s[i].last_ns > 0) {
                    const dt_raw: f32 = @floatCast(((now_ns - s[i].last_ns) as f64) * 1.0e-9);
                    const dt: f32 = minF32(dt_raw, 0.05);
                    const k: f32 = if (spec.stiffness > 0.0) spec.stiffness else 300.0;
                    const c: f32 = if (spec.damping > 0.0) spec.damping else 30.0;
                    const m: f32 = if (spec.mass > 0.0) spec.mass else 1.0;
                    // Semi-implicit Euler sub-stepped at <= 4ms for deterministic stability
                    let rem = dt;
                    let x = s[i].value;
                    let v = s[i].velocity;
                    while (rem > 0.0) {
                        const h = minF32(rem, 0.004);
                        const accel = (-k * (x - target) - c * v) / m;
                        v += accel * h;
                        x += v * h;
                        rem -= h;
                    }
                    if (absF32(x - target) < 0.001 && absF32(v) < 0.001) {
                        x = target;
                        v = 0.0;
                    }
                    s[i].value = x;
                    s[i].velocity = v;
                }
                s[i].target = target;
                s[i].last_ns = now_ns;
                return s[i].value;
            }
        }
        _.entries.push(ViewSpringEntry{
            id: id,
            value: target,
            velocity: 0.0,
            target: target,
            last_ns: now_ns,
            seen: _.draw,
        })?;
        return target;
    }

    fn deinit(*_) { _.entries.deinit(); }
    ~init() { _.deinit(); }
}

// --- Subtree Memoization Book (`MemoBook`) ---

pub struct MemoSpan {
    slot: usize = 0,
    start_node: usize = 0,
    end_node: usize = 0,
}

pub struct MemoRecording {
    slot: usize = 0,
    start_node: usize = 0,
    start_bytes: usize = 0,
    start_marks: usize = 0,
    start_keys: usize = 0,
    start_msgs: usize = 0,
}

pub struct MemoEntry {
    id: Id = NO_KEY,
    rev: u64 = 0,
    ready: bool = false,
    seen: u64 = 0,
    node_count: usize = 0,
    msg_start: usize = 0,
    msg_len: usize = 0,
}

pub struct MemoHandle {
    slot: usize = 0,
    depth: usize = 0,
}

/// Tracks keyed subtree memo entries (`View.beginMemo` / `colRev` / `rowRev`).
pub struct MemoBook<Msg> {
    entries: ManagedVec<MemoEntry>,
    cached_msgs: ManagedVec<Msg>,
    stack: ManagedVec<usize>,
    spans: ManagedVec<MemoSpan>,
    recording: MemoRecording? = null,
    draw: u64 = 1,
    active: usize = 0,

    static fn init(alloc: std.mem.Allocator): MemoBook<Msg> {
        return MemoBook<Msg>{
            entries: ManagedVec<MemoEntry>.init(alloc),
            cached_msgs: ManagedVec<Msg>.init(alloc),
            stack: ManagedVec<usize>.init(alloc),
            spans: ManagedVec<MemoSpan>.init(alloc),
            recording: null,
            draw: 1,
            active: 0,
        };
    }

    fn advance(*_) {
        _.stack.clearRetainingCapacity();
        _.spans.clearRetainingCapacity();
        _.recording = null;
        if (_.entries.len > 0 && _.active < _.entries.len) {
            const cur = _.draw;
            let es = _.entries.asMutSlice();
            let write: usize = 0;
            let read: usize = 0;
            while (read < es.len) : (read += 1) {
                if (es[read].seen == cur) {
                    if (write != read) es[write] = es[read];
                    write += 1;
                }
            }
            _.entries.len = write;
            if (write == 0) _.cached_msgs.clearRetainingCapacity();
        }
        _.draw +%= 1;
        if (_.draw == 0) {
            let es = _.entries.asMutSlice();
            let i: usize = 0;
            while (i < es.len) : (i += 1) { es[i].seen = 0; }
            _.draw = 1;
        }
        _.active = 0;
    }

    fn findOrCreate(*_, id: Id, rev: u64): usize ! RaiiColError {
        let es = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < es.len) : (i += 1) {
            if (es[i].id.eql(id)) {
                if (es[i].seen != _.draw) {
                    es[i].seen = _.draw;
                    _.active += 1;
                }
                if (es[i].rev != rev) {
                    es[i].rev = rev;
                    es[i].ready = false;
                    es[i].msg_len = 0;
                }
                return i;
            }
        }
        _.entries.push(MemoEntry{ id: id, rev: rev, ready: false, seen: _.draw })?;
        _.active += 1;
        return _.entries.len - 1;
    }

    fn invalidateFrom(*_, node_floor: usize) {
        if (rec := _.recording) {
            if (node_floor < rec.start_node) {
                if (rec.slot < _.entries.len) _.entries.asMutSlice()[rec.slot].ready = false;
                _.recording = null;
            }
        }
        const sp = _.spans.asSlice();
        let i: usize = 0;
        while (i < sp.len) : (i += 1) {
            if (node_floor >= sp[i].start_node && node_floor < sp[i].end_node) {
                if (sp[i].slot < _.entries.len) _.entries.asMutSlice()[sp[i].slot].ready = false;
            }
        }
    }

    fn deinit(*_) {
        _.entries.deinit();
        _.cached_msgs.deinit();
        _.stack.deinit();
        _.spans.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Flat Retained Declaration Slab (`ViewDecl`) ---

/// Phase 1 flat Structure-of-Arrays declaration emitted by `View<Msg>`.
pub struct ViewDecl {
    id: ManagedVec<Id>,
    kind: ManagedVec<NodeKind>,
    w: ManagedVec<Sizing>,
    h: ManagedVec<Sizing>,
    gap: ManagedVec<f32>,
    parent: ManagedVec<u32>,
    end_idx: ManagedVec<u32>,
    style: ManagedVec<u32>,
    justify: ManagedVec<Justify>,
    min_w: ManagedVec<f32>,
    max_w: ManagedVec<f32>,
    min_h: ManagedVec<f32>,
    max_h: ManagedVec<f32>,
    snap: ManagedVec<bool>,
    pad: ManagedVec<Insets>,
    msg: ManagedVec<u32?>,
    text_at: ManagedVec<u32>,
    text_len: ManagedVec<u32>,
    font: ManagedVec<Font>,
    bytes: OwnedBytes,
    tracks: ManagedVec<GridTrack>,
    lists: ManagedVec<ListAt>,
    shares: ManagedVec<Share>,
    marks: ManagedVec<ViewMark>,
    slides: ManagedVec<TextSlide>,
    styles: ManagedVec<Style>,
    palette: StyleIndex,
    canvases: ManagedVec<CanvasRec>,
    strokes: ManagedVec<StrokeInst>,
    canvas_clip: ManagedVec<Rect>,
    drift: ManagedVec<CanvasDrift>,
    tris: ManagedVec<TriAt>,
    images: ManagedVec<ImageAt>,
    icons: ManagedVec<IconAt>,
    surfaces: ManagedVec<SurfaceAt>,
    paints: ManagedVec<PaintAt>,
    paint_texts: ManagedVec<PaintTextAt>,
    live_boxes: ManagedVec<LiveAt>,
    keys: ManagedVec<KeyBind>,
    sprung: ManagedVec<u32>,
    has_routes: bool = false,
    has_overlay: bool = false,

    static fn init(alloc: std.mem.Allocator, cap: usize): ViewDecl ! RaiiColError {
        let d = ViewDecl.empty(alloc);
        if (cap > 0) {
            d.id.reserve(cap)?;
            d.kind.reserve(cap)?;
            d.w.reserve(cap)?;
            d.h.reserve(cap)?;
            d.gap.reserve(cap)?;
            d.parent.reserve(cap)?;
            d.end_idx.reserve(cap)?;
            d.style.reserve(cap)?;
            d.justify.reserve(cap)?;
            d.min_w.reserve(cap)?;
            d.max_w.reserve(cap)?;
            d.min_h.reserve(cap)?;
            d.max_h.reserve(cap)?;
            d.snap.reserve(cap)?;
            d.pad.reserve(cap)?;
            d.msg.reserve(cap)?;
            d.text_at.reserve(cap)?;
            d.text_len.reserve(cap)?;
            d.font.reserve(cap)?;
        }
        // Slot 0 is always `Style.plain()`
        d.styles.push(Style.plain())?;
        d.palette.insert(d.styles.asSlice(), 0)?;
        return d;
    }

    static fn empty(alloc: std.mem.Allocator): ViewDecl {
        return ViewDecl{
            id: ManagedVec<Id>.init(alloc),
            kind: ManagedVec<NodeKind>.init(alloc),
            w: ManagedVec<Sizing>.init(alloc),
            h: ManagedVec<Sizing>.init(alloc),
            gap: ManagedVec<f32>.init(alloc),
            parent: ManagedVec<u32>.init(alloc),
            end_idx: ManagedVec<u32>.init(alloc),
            style: ManagedVec<u32>.init(alloc),
            justify: ManagedVec<Justify>.init(alloc),
            min_w: ManagedVec<f32>.init(alloc),
            max_w: ManagedVec<f32>.init(alloc),
            min_h: ManagedVec<f32>.init(alloc),
            max_h: ManagedVec<f32>.init(alloc),
            snap: ManagedVec<bool>.init(alloc),
            pad: ManagedVec<Insets>.init(alloc),
            msg: ManagedVec<u32?>.init(alloc),
            text_at: ManagedVec<u32>.init(alloc),
            text_len: ManagedVec<u32>.init(alloc),
            font: ManagedVec<Font>.init(alloc),
            bytes: OwnedBytes.init(alloc),
            tracks: ManagedVec<GridTrack>.init(alloc),
            lists: ManagedVec<ListAt>.init(alloc),
            shares: ManagedVec<Share>.init(alloc),
            marks: ManagedVec<ViewMark>.init(alloc),
            slides: ManagedVec<TextSlide>.init(alloc),
            styles: ManagedVec<Style>.init(alloc),
            palette: StyleIndex.init(alloc),
            canvases: ManagedVec<CanvasRec>.init(alloc),
            strokes: ManagedVec<StrokeInst>.init(alloc),
            canvas_clip: ManagedVec<Rect>.init(alloc),
            drift: ManagedVec<CanvasDrift>.init(alloc),
            tris: ManagedVec<TriAt>.init(alloc),
            images: ManagedVec<ImageAt>.init(alloc),
            icons: ManagedVec<IconAt>.init(alloc),
            surfaces: ManagedVec<SurfaceAt>.init(alloc),
            paints: ManagedVec<PaintAt>.init(alloc),
            paint_texts: ManagedVec<PaintTextAt>.init(alloc),
            live_boxes: ManagedVec<LiveAt>.init(alloc),
            keys: ManagedVec<KeyBind>.init(alloc),
            sprung: ManagedVec<u32>.init(alloc),
        };
    }

    fn len(): usize { return _.id.len; }

    fn clear(*_): void ! RaiiColError {
        _.id.clearRetainingCapacity();
        _.kind.clearRetainingCapacity();
        _.w.clearRetainingCapacity();
        _.h.clearRetainingCapacity();
        _.gap.clearRetainingCapacity();
        _.parent.clearRetainingCapacity();
        _.end_idx.clearRetainingCapacity();
        _.style.clearRetainingCapacity();
        _.justify.clearRetainingCapacity();
        _.min_w.clearRetainingCapacity();
        _.max_w.clearRetainingCapacity();
        _.min_h.clearRetainingCapacity();
        _.max_h.clearRetainingCapacity();
        _.snap.clearRetainingCapacity();
        _.pad.clearRetainingCapacity();
        _.msg.clearRetainingCapacity();
        _.text_at.clearRetainingCapacity();
        _.text_len.clearRetainingCapacity();
        _.font.clearRetainingCapacity();
        _.bytes.clearRetainingCapacity();
        _.tracks.clearRetainingCapacity();
        _.lists.clearRetainingCapacity();
        _.shares.clearRetainingCapacity();
        _.marks.clearRetainingCapacity();
        _.slides.clearRetainingCapacity();
        _.styles.clearRetainingCapacity();
        _.palette.clear();
        _.styles.push(Style.plain())?;
        _.palette.insert(_.styles.asSlice(), 0)?;
        _.canvases.clearRetainingCapacity();
        _.strokes.clearRetainingCapacity();
        _.canvas_clip.clearRetainingCapacity();
        _.drift.clearRetainingCapacity();
        _.tris.clearRetainingCapacity();
        _.images.clearRetainingCapacity();
        _.icons.clearRetainingCapacity();
        _.surfaces.clearRetainingCapacity();
        _.paints.clearRetainingCapacity();
        _.paint_texts.clearRetainingCapacity();
        _.live_boxes.clearRetainingCapacity();
        _.keys.clearRetainingCapacity();
        _.sprung.clearRetainingCapacity();
        _.has_routes = false;
        _.has_overlay = false;
    }

    fn find(target: Id): u32? {
        if (target.isNone()) return null;
        const ids = _.id.asSlice();
        let i: usize = 0;
        while (i < ids.len) : (i += 1) {
            if (ids[i].eql(target)) return i as u32;
        }
        return null;
    }

    fn textOf(node: usize): []const u8 {
        if (node >= _.text_at.len || node >= _.text_len.len) return "";
        const off: usize = _.text_at.asSlice()[node] as usize;
        const n: usize = _.text_len.asSlice()[node] as usize;
        const b = _.bytes.asSlice();
        if (off > b.len || n > b.len - off) return "";
        return b[off .. off + n];
    }

    fn styleOf(node: usize): Style {
        if (node >= _.style.len) return Style.plain();
        const slot: usize = _.style.asSlice()[node] as usize;
        return if (slot < _.styles.len) _.styles.asSlice()[slot] else Style.plain();
    }

    fn internStyle(*_, hint: u32, st: Style): u32 ! RaiiColError {
        if (hint != NO_SLOT && (hint as usize) < _.styles.len) {
            if (_.styles.asSlice()[hint as usize].eql(st)) return hint;
        }
        if (st.overlay) _.has_overlay = true;
        if (found := _.palette.find(_.styles.asSlice(), st)) {
            return found;
        }
        const slot: u32 = _.styles.len as u32;
        _.styles.push(st)?;
        _.palette.insert(_.styles.asSlice(), slot)?;
        return slot;
    }

    /// Projects this `ViewDecl` into Wave 1 `EncodeDecl` for `gpu/encode.cp` (`encodeGpu` / `encodeGpuBands`).
    fn syncEncodeDecl(out: *EncodeDecl): void ! RaiiColError {
        out.clear();
        const n = _.len();
        let i: usize = 0;
        while (i < n) : (i += 1) {
            out.id.push(_.id.asSlice()[i])?;
            out.kind.push(_.kind.asSlice()[i])?;
            out.parent.push(_.parent.asSlice()[i])?;
            out.end_idx.push(_.end_idx.asSlice()[i])?;
            out.msg.push(_.msg.asSlice()[i])?;
            out.text_at.push(_.text_at.asSlice()[i])?;
            out.text_len.push(_.text_len.asSlice()[i])?;
            out.font.push(_.font.asSlice()[i])?;
        }
        out.bytes.appendSlice(_.bytes.asSlice())?;
        const ms = _.marks.asSlice();
        i = 0;
        while (i < ms.len) : (i += 1) {
            const m = ms[i];
            const enc_extra: u8 = if (m.extra == VIEW_MARK_LOCALE) 1 else 0;
            const enc_flags: u8 = if ((m.flags & VIEW_READ_ONLY) != 0) 1 else 0;
            out.marks.push(Mark{
                node: m.node,
                extra: enc_extra,
                flags: enc_flags,
                multiline_field: m.multiline_field,
                has_field_label: m.has_field_label,
                value_at: m.value_at,
                value_len: m.value_len,
            })?;
        }
        const sl = _.slides.asSlice();
        i = 0;
        while (i < sl.len) : (i += 1) { out.slides.push(sl[i])?; }
        const lb = _.live_boxes.asSlice();
        i = 0;
        while (i < lb.len) : (i += 1) { out.live_boxes.push(lb[i])?; }
        const pts = _.paints.asSlice();
        i = 0;
        while (i < pts.len) : (i += 1) { out.paints.push(pts[i])?; }
        const ptx = _.paint_texts.asSlice();
        i = 0;
        while (i < ptx.len) : (i += 1) { out.paint_texts.push(ptx[i])?; }
        const imgs = _.images.asSlice();
        i = 0;
        while (i < imgs.len) : (i += 1) { out.images.push(imgs[i])?; }
        const ics = _.icons.asSlice();
        i = 0;
        while (i < ics.len) : (i += 1) { out.icons.push(ics[i])?; }
        out.tris_len_hint = _.tris.len;
        out.strokes_len_hint = _.strokes.len;
        out.has_routes = _.has_routes;
    }

    fn deinit(*_) {
        _.id.deinit(); _.kind.deinit(); _.w.deinit(); _.h.deinit(); _.gap.deinit();
        _.parent.deinit(); _.end_idx.deinit(); _.style.deinit(); _.justify.deinit();
        _.min_w.deinit(); _.max_w.deinit(); _.min_h.deinit(); _.max_h.deinit();
        _.snap.deinit(); _.pad.deinit(); _.msg.deinit(); _.text_at.deinit();
        _.text_len.deinit(); _.font.deinit(); _.bytes.deinit(); _.tracks.deinit();
        _.lists.deinit(); _.shares.deinit(); _.marks.deinit(); _.slides.deinit();
        _.styles.deinit(); _.palette.deinit(); _.canvases.deinit(); _.strokes.deinit();
        _.canvas_clip.deinit(); _.drift.deinit(); _.tris.deinit(); _.images.deinit();
        _.icons.deinit(); _.surfaces.deinit(); _.paints.deinit(); _.paint_texts.deinit();
        _.live_boxes.deinit(); _.keys.deinit(); _.sprung.deinit();
    }
    ~init() { _.deinit(); }
}

// --- Preorder Mark Binary Search & Query Helpers ---

pub enum ViewMarkQuery {
    Draggable,
    InputHandler,
    Flag: u8,
}

/// Lower bound of `target` in preorder-sorted `d.marks`.
pub fn markLowerBound(d: &ViewDecl, target: u32): usize {
    const ms = d.marks.asSlice();
    let lo: usize = 0;
    let hi: usize = ms.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (ms[mid].node < target) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

pub fn hasNodeMark(d: &ViewDecl, node: usize, q: ViewMarkQuery): bool {
    const ms = d.marks.asSlice();
    if (ms.len == 0 || node > 0xFFFF_FFFF) return false;
    const target: u32 = node as u32;
    let i = markLowerBound(d, target);
    while (i < ms.len && ms[i].node == target) : (i += 1) {
        switch (q) {
            .Draggable => { if (ms[i].draggable) return true; },
            .InputHandler => { if (ms[i].input_mask != 0) return true; },
            .Flag mask => { if ((ms[i].flags & mask) != 0) return true; },
        }
    }
    return false;
}

pub fn isDraggableNode(d: &ViewDecl, node: usize): bool {
    return hasNodeMark(d, node, ViewMarkQuery.Draggable);
}

pub fn isInputHandlerNode(d: &ViewDecl, node: usize): bool {
    return hasNodeMark(d, node, ViewMarkQuery.InputHandler);
}

pub fn nodeInputMask(d: &ViewDecl, node: usize): u16 {
    const ms = d.marks.asSlice();
    if (ms.len == 0 || node > 0xFFFF_FFFF) return 0;
    const target: u32 = node as u32;
    let i = markLowerBound(d, target);
    while (i < ms.len && ms[i].node == target) : (i += 1) {
        if (ms[i].input_mask != 0) return ms[i].input_mask;
    }
    return 0;
}

pub fn findRightClickSlot(d: &ViewDecl, node: u32): u32? {
    const ms = d.marks.asSlice();
    if (ms.len == 0) return null;
    let i = markLowerBound(d, node);
    while (i < ms.len && ms[i].node == node) : (i += 1) {
        if (slot := ms[i].right_click) return slot;
    }
    return null;
}

pub fn isRightClickNode(d: &ViewDecl, node: usize): bool {
    return node <= 0xFFFF_FFFF && findRightClickSlot(d, node as u32) != null;
}

pub struct ViewFieldFlags {
    multiline: bool = false,
    is_field: bool = false,
    read_only: bool = false,
}

pub fn viewFieldFlags(d: &ViewDecl, node: usize): ViewFieldFlags {
    let out = ViewFieldFlags{};
    const ms = d.marks.asSlice();
    if (ms.len == 0 || node > 0xFFFF_FFFF) return out;
    const target: u32 = node as u32;
    let i = markLowerBound(d, target);
    while (i < ms.len && ms[i].node == target) : (i += 1) {
        if (ms[i].has_field_label) out.is_field = true;
        if (ms[i].multiline_field) out.multiline = true;
        if ((ms[i].flags & VIEW_READ_ONLY) != 0) out.read_only = true;
    }
    return out;
}

pub fn isViewMultilineField(d: &ViewDecl, node: usize): bool {
    return viewFieldFlags(d, node).multiline;
}

/// Inserts `m` into `d.marks` preserving non-decreasing `node` preorder.
pub fn insertMarkSorted(d: *ViewDecl, m: ViewMark): void ! RaiiColError {
    const n = d.marks.len;
    if (n == 0 || d.marks.asSlice()[n - 1].node <= m.node) {
        d.marks.push(m)?;
        return;
    }
    let lo: usize = 0;
    let hi: usize = n;
    const ms = d.marks.asSlice();
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (ms[mid].node <= m.node) { lo = mid + 1; } else { hi = mid; }
    }
    d.marks.push(m)?;
    let mut_ms = d.marks.asMutSlice();
    let k: usize = n;
    while (k > lo) {
        mut_ms[k] = mut_ms[k - 1];
        k -= 1;
    }
    mut_ms[lo] = m;
}

/// True when `node` or any ancestor carries `Style.overlay`.
pub fn declNodeOverlay(d: &ViewDecl, node: usize): bool {
    if (!d.has_overlay) return false;
    const bound = d.len();
    let cur = node;
    let steps: usize = 0;
    while (steps < bound && cur < d.style.len && cur < d.parent.len) : (steps += 1) {
        const slot: usize = d.style.asSlice()[cur] as usize;
        if (slot >= d.styles.len) return false;
        if (d.styles.asSlice()[slot].overlay) return true;
        const p = d.parent.asSlice()[cur];
        if (p == NO_NODE) return false;
        cur = p as usize;
    }
    return false;
}

/// Sanitizes `Insets` via `nonnegF32`.
pub fn sanitizeInsets(pad: Insets): Insets {
    return Insets{
        left: nonnegF32(pad.left),
        top: nonnegF32(pad.top),
        right: nonnegF32(pad.right),
        bottom: nonnegF32(pad.bottom),
        specified: true,
    };
}

fn isDriftActive(d: CanvasDrift): bool {
    switch (d) { .Still => return false, else => return true, }
}

pub fn isScrollNodeKind(k: NodeKind): bool {
    switch (k) { .Scroll => return true, else => return false, }
}

pub fn isButtonNodeKind(k: NodeKind): bool {
    switch (k) { .Button => return true, else => return false, }
}

pub fn isTextNodeKind(k: NodeKind): bool {
    switch (k) { .Text => return true, else => return false, }
}

/// Commits the strokes, triangles, drift flags, overlay flag, and dropped count from `c` into `d`.
/// Mixed base and overlay strokes on a non-overlay node split into a base `CanvasRec` and an
/// overlay `CanvasRec`, keeping `dropped` on the base record.
pub fn canvasFinish(d: *ViewDecl, node: u32, start_idx: u32, c: &CanvasCtx): void ! RaiiColError {
    const node_ix: usize = node as usize;
    const before = d.strokes.len;
    if (node_ix >= d.len() || node_ix >= d.parent.len || node_ix >= d.style.len || (start_idx as usize) > before) {
        return;
    }
    const stroke_n = if (c.n < CTX_STROKES) c.n else CTX_STROKES;
    const tri_n = if (c.tri_n < CTX_TRIS) c.tri_n else CTX_TRIS;
    let has_base = false;
    let has_ov = false;
    const cs = c.strokes.asSlice();
    const cclips = c.clips.asSlice();
    const cdrifts = c.drifts.asSlice();
    let i: usize = 0;
    while (i < stroke_n) : (i += 1) {
        if (strokeIsOverlay(cs[i])) { has_ov = true; } else { has_base = true; }
    }
    const ctris = c.tris.asSlice();
    const ctclips = c.tri_clips.asSlice();
    i = 0;
    while (i < tri_n) : (i += 1) {
        d.tris.push(TriAt{ node: node, tri: ctris[i], clip: ctclips[i] })?;
    }
    const node_ov = declNodeOverlay(d, node_ix);
    const dropped: u32 = if (c.dropped > 4294967295) 4294967295 else (c.dropped as u32);
    if (!node_ov && (start_idx as usize) == before && has_base && has_ov) {
        let base_drifts = false;
        i = 0;
        while (i < stroke_n) : (i += 1) {
            if (!strokeIsOverlay(cs[i])) {
                d.strokes.push(cs[i])?;
                d.canvas_clip.push(cclips[i])?;
                d.drift.push(cdrifts[i])?;
                if (isDriftActive(cdrifts[i])) base_drifts = true;
            }
        }
        const mid: u32 = d.strokes.len as u32;
        d.canvases.push(CanvasRec{
            node: node, start_idx: start_idx, end_idx: mid,
            live: true, drifts: base_drifts, overlay: false, dropped: dropped,
        })?;
        let ov_drifts = false;
        i = 0;
        while (i < stroke_n) : (i += 1) {
            if (strokeIsOverlay(cs[i])) {
                d.strokes.push(cs[i])?;
                d.canvas_clip.push(cclips[i])?;
                d.drift.push(cdrifts[i])?;
                if (isDriftActive(cdrifts[i])) ov_drifts = true;
            }
        }
        d.canvases.push(CanvasRec{
            node: node, start_idx: mid, end_idx: d.strokes.len as u32,
            live: true, drifts: ov_drifts, overlay: true, dropped: 0,
        })?;
        return;
    }
    let drifts = false;
    i = 0;
    while (i < stroke_n) : (i += 1) {
        d.strokes.push(cs[i])?;
        d.canvas_clip.push(cclips[i])?;
        d.drift.push(cdrifts[i])?;
        if (isDriftActive(cdrifts[i])) drifts = true;
    }
    const overlay = node_ov || has_ov || (stroke_n == 0 && c.overlay);
    d.canvases.push(CanvasRec{
        node: node, start_idx: start_idx, end_idx: d.strokes.len as u32,
        live: true, drifts: drifts, overlay: overlay, dropped: dropped,
    })?;
}

/// Splices a child `ViewDecl` (produced inside `viewScope`) into `parent` with remapped indices.
pub fn spliceChildDecl(
    alloc: std.mem.Allocator,
    parent: *ViewDecl,
    child: &ViewDecl,
    parent_top: u32,
    msg_base: u32,
): u32 ! RaiiColError {
    const node_base: u32 = parent.len() as u32;
    const byte_base: u32 = parent.bytes.len as u32;
    let style_map = ManagedVec<u32>.init(alloc);
    let si: usize = 0;
    while (si < child.styles.len) : (si += 1) {
        const mapped = parent.internStyle(NO_SLOT, child.styles.asSlice()[si])?;
        style_map.push(mapped)?;
    }
    parent.bytes.appendSlice(child.bytes.asSlice())?;
    const cn = child.len();
    let ni: usize = 0;
    while (ni < cn) : (ni += 1) {
        const cp = child.parent.asSlice()[ni];
        const new_parent: u32 = if (cp == NO_NODE) parent_top else (cp + node_base);
        const new_end: u32 = child.end_idx.asSlice()[ni] + node_base;
        const c_slot: usize = child.style.asSlice()[ni] as usize;
        const new_style: u32 = if (c_slot < style_map.len) style_map.asSlice()[c_slot] else 0;
        let new_msg: u32? = null;
        if (m := child.msg.asSlice()[ni]) new_msg = m + msg_base;
        parent.id.push(child.id.asSlice()[ni])?;
        parent.kind.push(child.kind.asSlice()[ni])?;
        parent.w.push(child.w.asSlice()[ni])?;
        parent.h.push(child.h.asSlice()[ni])?;
        parent.gap.push(child.gap.asSlice()[ni])?;
        parent.parent.push(new_parent)?;
        parent.end_idx.push(new_end)?;
        parent.style.push(new_style)?;
        parent.justify.push(child.justify.asSlice()[ni])?;
        parent.min_w.push(child.min_w.asSlice()[ni])?;
        parent.max_w.push(child.max_w.asSlice()[ni])?;
        parent.min_h.push(child.min_h.asSlice()[ni])?;
        parent.max_h.push(child.max_h.asSlice()[ni])?;
        parent.snap.push(child.snap.asSlice()[ni])?;
        parent.pad.push(child.pad.asSlice()[ni])?;
        parent.msg.push(new_msg)?;
        parent.text_at.push(child.text_at.asSlice()[ni] + byte_base)?;
        parent.text_len.push(child.text_len.asSlice()[ni])?;
        parent.font.push(child.font.asSlice()[ni])?;
    }
    let mki: usize = 0;
    while (mki < child.marks.len) : (mki += 1) {
        let mk = child.marks.asSlice()[mki];
        mk.node += node_base;
        if (mk.value_len > 0) mk.value_at += byte_base;
        if (mk.has_field_label && mk.field_label_len > 0) mk.field_label_at += byte_base;
        if (rc := mk.right_click) mk.right_click = rc + msg_base;
        insertMarkSorted(parent, mk)?;
    }
    let ki: usize = 0;
    while (ki < child.keys.len) : (ki += 1) {
        let kb = child.keys.asSlice()[ki];
        kb.msg += msg_base;
        parent.keys.push(kb)?;
    }
    if (child.has_routes) parent.has_routes = true;
    return if (cn > 0) (node_base + ((cn - 1) as u32)) else NO_NODE;
}
