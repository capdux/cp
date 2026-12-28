// Origin: Ported from _ref/blood/pkg/ui/{rev.blood,choice.blood,app.blood,memo.blood,live_box.blood,ui.blood} (MIT, anomalyco/blood, commit 302a713fa5f2)
// Top-level runtime helpers: geometry & hierarchical identity facades (`ui.blood`),
// revision-stamped containers & dependency stamping (`rev.blood`), discrete choice descriptors
// (`choice.blood`), `Effect<Msg>` & reusable FIFO `Cmds<Msg>` command sink (`app.blood`),
// checked `MemoGroup` & subtree memo coordination (`memo.blood`), and paint-only `LiveBox`
// bindings (`live_box.blood`). 100% Pure Safe CP Strict-RAII.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Token } from "../../../motion/src/index.cp";
import {
    Color, Id, LiveAt, MAX_LAYOUT_F32, NO_KEY, NO_NODE, ROOT_KEY, Rect, TextAlign,
    clamp01, finiteRect, isFiniteF32, key, maxF32, minF32, nonnegF32, utf8IsLead,
} from "../gpu/abi.cp";
import {
    Align, Font, Insets, Justify, Size, Sizing, Style,
} from "../style.cp";
import { MotionPref, Prop } from "../motion/track.cp";
import { Decl, NodeKind } from "../slab/slab.cp";
import { MemoBook, MemoContext, MemoStart, OpenMemo, Recording } from "../slab/memo.cp";
import { AuthorityChange } from "../routing/authority.cp";
import { TokenTheme } from "../tokens/theme.cp";

// ============================================================================
// Geometry & Hierarchical Identity Helpers (ported from ui.blood)
// ============================================================================

/// Main axis for containers and linted layouts.
pub enum Axis: u8 {
    Row = 0,
    Col = 1,

    fn eql(other: Axis): bool { return _ == other; }

    fn flip(): Axis {
        return if (_ == Axis.Row) Axis.Col else Axis.Row;
    }
}

/// Pair of rectangles carved from a parent rectangle (`splitLeft` / `splitTop`).
pub struct RectPair {
    first: Rect = Rect{},
    rest: Rect = Rect{},
}

/// Internal span-carving result `(head, used, rest)` matching `ui.blood:split_span`.
pub struct SpanSplit {
    head: f32 = 0.0,
    used: f32 = 0.0,
    rest: f32 = 0.0,
}

/// Carves `want` followed by `gap` from `total`, clamping against `total` and non-negatives.
pub fn splitSpan(total: f32, want: f32, gap: f32): SpanSplit {
    const span: f32 = nonnegF32(total);
    const head_raw: f32 = nonnegF32(want);
    const head: f32 = if (head_raw > span) span else head_raw;
    const used_raw: f32 = head + nonnegF32(gap);
    const used: f32 = if (used_raw > span) span else used_raw;
    return SpanSplit{ head: head, used: used, rest: span - used };
}

/// Returns `true` when `(x, y)` lies inside half-open `[r.x, r.x + r.w) x [r.y, r.y + r.h)`.
pub fn rectContainsF64(r: Rect, x: f32, y: f32): bool {
    if (!finiteRect(r) || !isFiniteF32(x) || !isFiniteF32(y)) return false;
    if (!(r.w > 0.0 && r.h > 0.0)) return false;
    const xf: f64 = x as f64;
    const yf: f64 = y as f64;
    const rx: f64 = r.x as f64;
    const ry: f64 = r.y as f64;
    return x >= r.x && xf < rx + (r.w as f64)
        && y >= r.y && yf < ry + (r.h as f64);
}

/// Translates `r` by `(dx, dy)` without changing its size.
pub fn rectOffset(r: Rect, dx: f32, dy: f32): Rect {
    return Rect{ x: r.x + dx, y: r.y + dy, w: r.w, h: r.h };
}

/// Shrinks `r` by `px` horizontally and `py` vertically on both sides, clamping dimensions at 0.
pub fn rectInsetXY(r: Rect, px: f32, py: f32): Rect {
    const ix: f32 = if (isFiniteF32(px)) px else 0.0;
    const iy: f32 = if (isFiniteF32(py)) py else 0.0;
    const rw: f32 = nonnegF32(r.w);
    const rh: f32 = nonnegF32(r.h);
    const nx: f32 = r.x + ix;
    const ny: f32 = r.y + iy;
    return Rect{
        x: if (isFiniteF32(nx)) nx else 0.0,
        y: if (isFiniteF32(ny)) ny else 0.0,
        w: nonnegF32(rw - 2.0 * ix),
        h: nonnegF32(rh - 2.0 * iy),
    };
}

/// Shrinks `r` uniformly by `pad` on all four sides.
pub fn rectInset(r: Rect, pad: f32): Rect {
    return rectInsetXY(r, pad, pad);
}

/// Copy of `r` with width set to `w` (clamped at 0).
pub fn rectWithW(r: Rect, w: f32): Rect {
    return Rect{ x: r.x, y: r.y, w: nonnegF32(w), h: r.h };
}

/// Copy of `r` with height set to `h` (clamped at 0).
pub fn rectWithH(r: Rect, h: f32): Rect {
    return Rect{ x: r.x, y: r.y, w: r.w, h: nonnegF32(h) };
}

/// Carves a leading strip of width `w` followed by `gap` from `r`.
pub fn rectSplitLeft(r: Rect, w: f32, gap: f32): RectPair {
    const sp = splitSpan(r.w, w, gap);
    return RectPair{
        first: Rect{ x: r.x, y: r.y, w: sp.head, h: r.h },
        rest: Rect{ x: r.x + sp.used, y: r.y, w: sp.rest, h: r.h },
    };
}

/// Carves a top strip of height `h` followed by `gap` from `r`.
pub fn rectSplitTop(r: Rect, h: f32, gap: f32): RectPair {
    const sp = splitSpan(r.h, h, gap);
    return RectPair{
        first: Rect{ x: r.x, y: r.y, w: r.w, h: sp.head },
        rest: Rect{ x: r.x, y: r.y + sp.used, w: r.w, h: sp.rest },
    };
}

/// Axis-aligned intersection of `a` and `b`, clamping width and height at `0.0` when disjoint.
pub fn rectIntersect(a: Rect, b: Rect): Rect {
    const x0 = maxF32(a.x, b.x);
    const y0 = maxF32(a.y, b.y);
    const x1 = minF32(a.x + a.w, b.x + b.w);
    const y1 = minF32(a.y + a.h, b.y + b.h);
    return Rect.init(x0, y0, maxF32(x1 - x0, 0.0), maxF32(y1 - y0, 0.0));
}

/// Nearest whole coordinate, with half units rounded away from zero in `f64`.
pub fn snappedEdge(v: f32): i64 {
    if (!(v == v)) return 0;
    const d: f64 = if (v < 0.0) ((v as f64) - 0.5) else ((v as f64) + 0.5);
    if (d <= -9.223372036854774e18) return -9223372036854774784;
    if (d >= 9.223372036854774e18) return 9223372036854774784;
    return d as i64;
}

const SPLITMIX_GAMMA: u64 = 0x9E37_79B9_7F4A_7C15;
const FNV_BASIS: u64 = 14695981039346656037;
const FNV_PRIME: u64 = 1099511628211;

/// Standard SplitMix64 bit-avalanche finalizer.
@inline
pub fn splitmixMix(x_in: u64): u64 {
    let z = x_in;
    z = (z ^ (z >> 30)) *% 0xBF58_476D_1CE4_E5B9;
    z = (z ^ (z >> 27)) *% 0x94D0_49BB_1331_11EB;
    return z ^ (z >> 31);
}

@inline
fn splitmix64(x: u64): u64 {
    return splitmixMix(x +% SPLITMIX_GAMMA);
}

@inline
fn loadU32Le(b: []const u8, off: usize): u32 {
    const b0: u32 = b[off] as u32;
    const b1: u32 = (b[off + 1] as u32) << 8;
    const b2: u32 = (b[off + 2] as u32) << 16;
    const b3: u32 = (b[off + 3] as u32) << 24;
    return b0 | b1 | b2 | b3;
}

@inline
fn loadU64Le(b: []const u8, off: usize): u64 {
    const lo: u64 = loadU32Le(b, off) as u64;
    const hi: u64 = loadU32Le(b, off + 4) as u64;
    return lo | (hi << 32);
}

/// 128-bit wyhash fold (`mul_hi ^ wrapping_mul`) matching `ui.blood:ui_wy_fold`.
@inline
pub fn uiWyFold(a: u64, b: u64, n: u64): u64 {
    const x: u64 = a ^ 0xA076_1D64_78BD_642F;
    const y: u64 = (b ^ n) ^ 0xA076_1D64_78BD_642F;
    const wide: u128 = (x as u128) * (y as u128);
    const lo: u64 = wide as u64;
    const hi: u64 = (wide >> 64) as u64;
    return hi ^ lo;
}

/// Zero-allocation byte-slice hash matching `ui.blood:ui_hash_bytes_slice`.
pub fn uiHashBytesSlice(b: []const u8): u64 {
    const n: usize = b.len;
    const n64: u64 = n as u64;
    if (n >= 8) {
        if (n <= 16) {
            return uiWyFold(loadU64Le(b, 0), loadU64Le(b, n - 8), n64);
        }
        let h: u64 = uiWyFold(loadU64Le(b, 0), loadU64Le(b, 8), n64);
        let at: usize = 16;
        while (at <= n - 8) : (at += 8) {
            h = uiWyFold(h ^ loadU64Le(b, at), at as u64, n64);
        }
        if (at < n) {
            h = uiWyFold(h ^ loadU64Le(b, n - 8), at as u64, n64);
        }
        return h;
    }
    if (n >= 4) {
        const k0: u32 = loadU32Le(b, 0);
        const k1: u32 = loadU32Le(b, n - 4);
        const hi: u64 = k1 as u64;
        return (hi << 32) ^ ((k0 as u64) +% hi +% n64);
    }
    if (n == 0) return 0;
    const c0: u64 = b[0] as u64;
    const c1: u64 = (b[n >> 1] as u64) << 8;
    const c2: u64 = (b[n - 1] as u64) << 16;
    return c0 | c1 | c2 | (n64 << 24);
}

fn avalancheId(tag: u64, h: u64): u64 {
    return splitmixMix((h ^ (tag *% SPLITMIX_GAMMA)) +% SPLITMIX_GAMMA);
}

fn stepKeyId(parent: Id, local_hash: u64): Id {
    const bits: u64 = std.math.rotl(u64, parent.bits, 13) ^ local_hash;
    return Id{ bits: if (bits == 0) 1 else bits };
}

/// Derives a named child key under `parent` from a byte slice (domain tag 1).
pub fn idChildBytes(parent: Id, name: []const u8): Id {
    return stepKeyId(parent, avalancheId(1, uiHashBytesSlice(name)));
}

/// Derives an indexed child key under `parent` (domain tag 2, disjoint from `idChildBytes`).
pub fn idIndex(parent: Id, at: u64): Id {
    return stepKeyId(parent, avalancheId(2, at));
}

/// Shorthand for a top-level named key (`ROOT_KEY.child(name)`).
pub fn keyOf(name: []const u8): Id {
    return idChildBytes(ROOT_KEY, name);
}

// ============================================================================
// Revision-Stamped Values & Dependency Stamping (ported from rev.blood)
// ============================================================================

let g_rev_stamp_counter: std.atomic.Value(u64) = std.atomic.Value(u64).init(1);

/// Mints a globally unique nonzero 64-bit revision stamp (skipping `0` on wraparound).
pub fn nextRevStamp(): u64 {
    while (true) {
        const s = g_rev_stamp_counter.fetchAdd(1, .monotonic);
        if (s != 0) return s;
    }
}

/// Wraps an owned value with a nonzero monotonic 64-bit revision stamp (8-byte overhead).
/// Mutating through `set`, `replace`, `setIfChanged`, or `beginEdit` always assigns a fresh
/// stamp so `View.memo` and dirty checks stay sound in O(1) without hashing large structures.
pub struct Rev<T> {
    value: T,
    rev_stamp: u64 = 1,

    static fn init(move value: T): Rev<T> {
        return Rev<T>{ value: move value, rev_stamp: nextRevStamp() };
    }

    /// Returns the nonzero revision stamp of this container.
    @inline
    fn stamp(): u64 { return _.rev_stamp; }

    /// Borrows the contained value immutably (requires mutable/addressable receiver).
    @inline
    fn getRef(*_): &T { return &_.value; }

    /// Returns a copy of the contained value (for POD/Copy `T`).
    @inline
    fn get(): T { return _.value; }

    /// Alias for `get()` for explicit copy call sites.
    @inline
    fn getCopy(): T { return _.value; }

    /// Bumps the revision stamp *before* exposing mutable access so an early error cannot leave
    /// a stale stamp after partial mutation.
    @inline
    fn beginEdit(*_): *T {
        _.rev_stamp = nextRevStamp();
        return *_.value;
    }

    /// Replaces the contained value and assigns a fresh revision stamp.
    fn set(*_, move next_val: T) {
        _.rev_stamp = nextRevStamp();
        _.value = move next_val;
    }

    /// Swaps in `next_val`, assigns a fresh stamp, and returns the previous value.
    fn replace(*_, move next_val: T): T {
        _.rev_stamp = nextRevStamp();
        const prev = move _.value;
        _.value = move next_val;
        return move prev;
    }

    /// Replaces the contained value and bumps the stamp only when `changed` is true.
    fn setIf(*_, changed: bool, move next_val: T): bool {
        if (!changed) return false;
        _.rev_stamp = nextRevStamp();
        _.value = move next_val;
        return true;
    }

    /// Replaces a scalar/POD value and bumps the stamp only when `next_val != _.value`.
    fn setIfChangedScalar(*_, next_val: T): bool {
        if (_.value == next_val) return false;
        _.rev_stamp = nextRevStamp();
        _.value = next_val;
        return true;
    }

    /// Consumes the wrapper and returns the owned inner value.
    fn intoInner(move _): T {
        return move _.value;
    }
}

/// Convenience constructor for `Rev<T>`.
pub fn makeRev(comptime T: type, move value: T): Rev<T> {
    return Rev<T>.init(move value);
}

/// Combines two 64-bit memo stamps with SplitMix64 mixing on `a` before combining with `b` and
/// finalizing: bijective in each operand when the other is fixed, asymmetric for `a != b`.
@inline
pub fn stampMix(a: u64, b: u64): u64 {
    return splitmix64(splitmix64(a) ^ (b *% 0xBF58_476D_1CE4_E5B9));
}

/// Computes FNV-1a over `bytes` starting from `seed`, mixed with `bytes.len`.
pub fn stampBytes(bytes: []const u8, seed: u64): u64 {
    let h: u64 = seed ^ FNV_BASIS;
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        h = (h ^ (bytes[i] as u64)) *% FNV_PRIME;
    }
    return stampMix(h, bytes.len as u64);
}

pub const STAMP_UNIT: u64 = 0x53D0_7C4B_9E2F_1A63;
pub const STAMP_STR: u64 = 0x6C8E_2B91_40D5_F7A3;
pub const STAMP_BYTES: u64 = 0x91F4_3A6D_27C8_05E7;
pub const STAMP_NONE: u64 = 0x2A7D_E195_B3F0_6C48;
pub const STAMP_SOME: u64 = 0xF083_5C29_D641_8EA4;
pub const STAMP_TUP2: u64 = 0x4B19_C763_0E8A_D2F5;
pub const STAMP_TUP3: u64 = 0xA62E_0F84_9D31_7BC6;
pub const STAMP_TUP4: u64 = 0x7D40_5A92_C1E6_38BF;
pub const STAMP_COLOR: u64 = 0xC395_81E7_620A_FD54;
pub const STAMP_SIZE: u64 = 0x1E68_B4D3_F925_70AC;
pub const STAMP_RECT: u64 = 0x83A1_0CD6_49F2_E5B7;
pub const STAMP_INSETS: u64 = 0xD7B2_49E5_0A68_3C1F;
pub const STAMP_SIZING: u64 = 0x0F5C_3E81_B6D9_2A74;
pub const STAMP_FONT: u64 = 0x5A92_C704_E3B1_6D08;
pub const STAMP_THEME: u64 = 0xE2C4_9D38_71B5_0F6A;
pub const STAMP_MEMO2: u64 = 0xBE54_66CF_34E9_0C6C;
pub const STAMP_MEMO3: u64 = 0xC0AC_29B7_C97C_50DD;

/// Minimal UI color palette theme (matching `ui.Theme` in `rev.blood`).
pub struct UiTheme {
    bg: Color = Color{},
    surface: Color = Color{},
    border: Color = Color{},
    text: Color = Color{},
    muted: Color = Color{},
    subtle: Color = Color{},
    accent: Color = Color{},

    fn eql(other: UiTheme): bool {
        return _.bg.eql(other.bg)
            && _.surface.eql(other.surface)
            && _.border.eql(other.border)
            && _.text.eql(other.text)
            && _.muted.eql(other.muted)
            && _.subtle.eql(other.subtle)
            && _.accent.eql(other.accent);
    }
}

@inline pub fn stampBool(v: bool): u64 { return if (v) 1 else 0; }
@inline pub fn stampU8(v: u8): u64 { return v as u64; }
@inline pub fn stampU16(v: u16): u64 { return v as u64; }
@inline pub fn stampU32(v: u32): u64 { return v as u64; }
@inline pub fn stampU64(v: u64): u64 { return v; }
@inline pub fn stampI32(v: i32): u64 { const bits: u32 = @bitCast(v); return bits as u64; }
@inline pub fn stampI64(v: i64): u64 { return @bitCast(v); }
@inline pub fn stampF32(v: f32): u64 { const bits: u32 = @bitCast(v); return bits as u64; }
@inline pub fn stampF64(v: f64): u64 { return @bitCast(v); }
@inline pub fn stampStr(v: []const u8): u64 { return stampBytes(v, STAMP_STR); }
@inline pub fn stampSlice(v: []const u8): u64 { return stampBytes(v, STAMP_BYTES); }
@inline pub fn stampId(v: Id): u64 { return v.bits; }

pub fn stampOpt(v: u64?): u64 {
    if (x := v) return stampMix(STAMP_SOME, x);
    return STAMP_NONE;
}

pub fn stampTuple2(a: u64, b: u64): u64 {
    return stampMix(stampMix(STAMP_TUP2, a), b);
}

pub fn stampTuple3(a: u64, b: u64, c: u64): u64 {
    return stampMix(stampMix(stampMix(STAMP_TUP3, a), b), c);
}

pub fn stampTuple4(a: u64, b: u64, c: u64, d: u64): u64 {
    return stampMix(stampMix(stampMix(stampMix(STAMP_TUP4, a), b), c), d);
}

pub fn stampColor(v: Color): u64 {
    let h = stampMix(STAMP_COLOR, stampF32(v.r));
    h = stampMix(h, stampF32(v.g));
    h = stampMix(h, stampF32(v.b));
    return stampMix(h, stampF32(v.a));
}

pub fn stampSize(v: Size): u64 {
    return stampMix(stampMix(STAMP_SIZE, stampF32(v.w)), stampF32(v.h));
}

pub fn stampRect(v: Rect): u64 {
    let h = stampMix(STAMP_RECT, stampF32(v.x));
    h = stampMix(h, stampF32(v.y));
    h = stampMix(h, stampF32(v.w));
    return stampMix(h, stampF32(v.h));
}

pub fn stampInsets(v: Insets): u64 {
    let h = stampMix(STAMP_INSETS, stampF32(v.left));
    h = stampMix(h, stampF32(v.top));
    h = stampMix(h, stampF32(v.right));
    h = stampMix(h, stampF32(v.bottom));
    return stampMix(h, stampBool(v.specified));
}

pub fn stampSizing(v: Sizing): u64 {
    switch (v) {
        .Fixed pt => return stampMix(stampMix(STAMP_SIZING, 0), stampF32(pt)),
        .Fill => return stampMix(STAMP_SIZING, 1),
        .Hug => return stampMix(STAMP_SIZING, 2),
    }
}

pub fn stampAlign(v: Align): u64 {
    switch (v) {
        .Start => return 0,
        .Center => return 1,
        .End => return 2,
        .Baseline => return 3,
    }
}

pub fn stampJustify(v: Justify): u64 {
    switch (v) {
        .Start => return 0,
        .Center => return 1,
        .End => return 2,
        .SpaceBetween => return 3,
        .SpaceAround => return 4,
        .SpaceEvenly => return 5,
    }
}

pub fn stampTextAlign(v: TextAlign): u64 {
    switch (v) {
        .Left => return 0,
        .Center => return 1,
        .Right => return 2,
    }
}

pub fn stampMotionPref(v: MotionPref): u64 {
    switch (v) {
        .Full => return 0,
        .Reduced => return 1,
        .Instant => return 2,
    }
}

pub fn stampTokenTheme(v: TokenTheme): u64 {
    return if (v == TokenTheme.Light) 1 else 0;
}

pub fn stampFont(v: Font): u64 {
    let h = stampMix(STAMP_FONT, stampF32(v.scale));
    h = stampMix(h, v.face as u64);
    h = stampMix(h, stampF32(v.size_pt));
    h = stampMix(h, stampTextAlign(v.text_align));
    h = stampMix(h, stampBool(v.explicit_face));
    h = stampMix(h, stampF32(v.line_height));
    h = stampMix(h, stampBool(v.trim_line_height));
    h = stampMix(h, stampBool(v.tabular_digits));
    return stampMix(h, stampF32(v.letter_spacing));
}

pub fn stampUiTheme(v: UiTheme): u64 {
    let h = stampMix(STAMP_THEME, stampColor(v.bg));
    h = stampMix(h, stampColor(v.surface));
    h = stampMix(h, stampColor(v.border));
    h = stampMix(h, stampColor(v.text));
    h = stampMix(h, stampColor(v.muted));
    h = stampMix(h, stampColor(v.subtle));
    return stampMix(h, stampColor(v.accent));
}

/// Fluent incremental 64-bit dependency stamp accumulator for multi-field memo keys.
pub struct StampBuilder {
    acc: u64 = STAMP_UNIT,

    static fn init(): StampBuilder { return StampBuilder{ acc: STAMP_UNIT }; }
    static fn withSeed(seed: u64): StampBuilder { return StampBuilder{ acc: seed }; }

    fn mix(*_, val: u64) { _.acc = stampMix(_.acc, val); }
    fn mixBool(*_, v: bool) { _.mix(stampBool(v)); }
    fn mixU64(*_, v: u64) { _.mix(v); }
    fn mixI64(*_, v: i64) { _.mix(stampI64(v)); }
    fn mixF32(*_, v: f32) { _.mix(stampF32(v)); }
    fn mixStr(*_, v: []const u8) { _.mix(stampStr(v)); }
    fn mixId(*_, v: Id) { _.mix(v.bits); }
    fn mixColor(*_, v: Color) { _.mix(stampColor(v)); }
    fn mixRect(*_, v: Rect) { _.mix(stampRect(v)); }
    fn mixFont(*_, v: Font) { _.mix(stampFont(v)); }
    fn finish(): u64 { return _.acc; }
}

// ============================================================================
// Discrete Choice Helpers (ported from choice.blood)
// ============================================================================

/// One labeled discrete choice option for segmented controls, radios, tabs, and selects.
pub struct ChoiceEntry {
    index: usize = 0,
    label: []const u8 = "",
    enabled: bool = true,
}

/// Discrete choice specification & navigation helper over a fixed slice of labels/states.
pub struct ChoiceSet {
    labels: ManagedVec<OwnedBytes>,
    enabled: ManagedVec<bool>,
    selected: usize = 0,

    static fn init(alloc: std.mem.Allocator): ChoiceSet {
        return ChoiceSet{
            labels: ManagedVec<OwnedBytes>.init(alloc),
            enabled: ManagedVec<bool>.init(alloc),
            selected: 0,
        };
    }

    fn pushOption(*_, label: []const u8, enabled: bool): usize ! RaiiColError {
        let buf = OwnedBytes.init(_.labels.alloc);
        let ok = false;
        defer if (!ok) buf.~init();
        if (label.len > 0) buf.appendSlice(label)?;
        const idx = _.labels.len;
        _.labels.push(move buf)?;
        ok = true;
        _.enabled.push(enabled)?;
        return idx;
    }

    fn count(): usize { return _.labels.len; }
    fn isEmpty(): bool { return _.labels.len == 0; }
    fn selectedIndex(): usize { return _.selected; }

    fn labelAt(index: usize): []const u8 {
        if (index >= _.labels.len) return "";
        return _.labels.buf[index].asSlice();
    }

    fn isEnabledAt(index: usize): bool {
        if (index >= _.enabled.len) return false;
        return _.enabled.buf[index];
    }

    fn setEnabled(*_, index: usize, on: bool): bool {
        if (index >= _.enabled.len) return false;
        _.enabled.buf[index] = on;
        return true;
    }

    fn select(*_, index: usize): bool {
        if (index >= _.labels.len || !_.enabled.buf[index]) return false;
        if (_.selected == index) return false;
        _.selected = index;
        return true;
    }

    /// Finds the first option index whose label matches `target`, or `null`.
    fn findByLabel(target: []const u8): usize? {
        let i: usize = 0;
        while (i < _.labels.len) : (i += 1) {
            if (std.mem.eql(u8, _.labels.buf[i].asSlice(), target)) return i;
        }
        return null;
    }

    /// Steps selection forward (`delta > 0`) or backward (`delta < 0`), wrapping and skipping
    /// disabled options. Returns the newly selected index or `null` if no enabled option changed.
    fn step(*_, forward: bool): usize? {
        const n = _.labels.len;
        if (n == 0) return null;
        let step_i: usize = 1;
        while (step_i <= n) : (step_i += 1) {
            const cand: usize = if (forward)
                ((_.selected + step_i) % n)
            else
                ((_.selected + n - (step_i % n)) % n);
            if (_.enabled.buf[cand]) {
                if (cand == _.selected) return null;
                _.selected = cand;
                return cand;
            }
        }
        return null;
    }

    fn selectFirst(*_): usize? {
        let i: usize = 0;
        while (i < _.labels.len) : (i += 1) {
            if (_.enabled.buf[i]) {
                _.selected = i;
                return i;
            }
        }
        return null;
    }

    fn selectLast(*_): usize? {
        let i = _.labels.len;
        while (i > 0) {
            i -= 1;
            if (_.enabled.buf[i]) {
                _.selected = i;
                return i;
            }
        }
        return null;
    }

    fn clear(*_) {
        let i: usize = 0;
        while (i < _.labels.len) : (i += 1) {
            _.labels.buf[i].~init();
        }
        _.labels.clearRetainingCapacity();
        _.enabled.clearRetainingCapacity();
        _.selected = 0;
    }

    fn deinit(*_) { _.~init(); }
    ~init() {
        let i: usize = 0;
        while (i < _.labels.len) : (i += 1) {
            _.labels.buf[i].~init();
        }
        _.labels.~init();
        _.enabled.~init();
    }
}

// ============================================================================
// `Effect<Msg>` & Reusable Command Sink `Cmds<Msg>` (ported from app.blood)
// ============================================================================

/// Delayed message payload for `Effect.After`.
pub struct AfterEffect<Msg> {
    delay_ns: u64 = 0,
    msg: Msg,
}

/// Property animation payload for `Effect.Animate`.
pub struct AnimateEffect {
    key: Id = NO_KEY,
    prop: Prop = Prop.X,
    to: f32 = 0.0,
    token: Token = Token{ enter: { duration: 0.2, bounce: 0.0 }, exit: { duration: 0.2, bounce: 0.0 } },
}

/// Discriminant for `Effect<Msg>` side-effects requested by `App.on`.
pub enum EffectKind: u8 {
    /// Immediately feed `msg` into `update` before rendering the frame.
    Send = 0,
    /// Deliver `msg` after `delay_ns` nanoseconds via a one-shot timer.
    After = 1,
    /// Move keyboard focus to `key` (`NO_KEY` clears focus).
    Focus = 2,
    /// Animate `prop` of `key` to `to` using `token`.
    Animate = 3,
    /// Exit the runner loop cleanly.
    Quit = 4,
    /// Toggle window fullscreen state.
    Fullscreen = 5,
    /// Apply an authority control change (`Enable`/`Revoke`/`Retire`).
    Authority = 6,
}

/// One side-effect requested by `update` (`App.on`).
pub struct Effect<Msg> {
    kind: EffectKind = EffectKind.Quit,
    msg: Msg? = null,
    delay_ns: u64 = 0,
    focus_key: Id = NO_KEY,
    animate: AnimateEffect = AnimateEffect{},
    authority: AuthorityChange = AuthorityChange.revoke(NO_KEY),

    static fn send(move msg: Msg): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Send, msg: move msg };
    }

    static fn after(delay_ns: u64, move msg: Msg): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.After, delay_ns: delay_ns, msg: move msg };
    }

    static fn focus(key_id: Id): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Focus, focus_key: key_id };
    }

    static fn anim(key_id: Id, prop: Prop, to: f32, token: Token): Effect<Msg> {
        return Effect<Msg>{
            kind: EffectKind.Animate,
            animate: AnimateEffect{ key: key_id, prop: prop, to: to, token: token },
        };
    }

    static fn quit(): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Quit };
    }

    static fn fullscreen(): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Fullscreen };
    }

    static fn auth(change: AuthorityChange): Effect<Msg> {
        return Effect<Msg>{ kind: EffectKind.Authority, authority: change };
    }

    fn isSend(): bool { return _.kind == EffectKind.Send; }
}

/// Transforms the message carried by `Send` or `After` via `mapper`, preserving other effects.
pub fn effectMap(comptime Msg: type, comptime Out: type, move eff: Effect<Msg>, mapper: fn (Msg) Out): Effect<Out> {
    switch (eff.kind) {
        .Send => {
            if (m := eff.msg) return Effect<Out>.send(mapper(m));
            return Effect<Out>.quit();
        },
        .After => {
            if (m := eff.msg) return Effect<Out>.after(eff.delay_ns, mapper(m));
            return Effect<Out>.quit();
        },
        .Focus => return Effect<Out>.focus(eff.focus_key),
        .Animate => return Effect<Out>{ kind: EffectKind.Animate, animate: eff.animate },
        .Quit => return Effect<Out>.quit(),
        .Fullscreen => return Effect<Out>.fullscreen(),
        .Authority => return Effect<Out>.auth(eff.authority),
    }
}

/// Reusable FIFO command sink passed to `App.on(app, msg, cmds)`.
/// Retains backing capacity across steady-state frames so single- and multi-effect turns
/// perform zero heap allocations once warmed.
pub struct Cmds<Msg> {
    items: ManagedVec<Effect<Msg> >,

    static fn init(alloc: std.mem.Allocator): Cmds<Msg> {
        return Cmds<Msg>{ items: ManagedVec<Effect<Msg> >.init(alloc) };
    }

    static fn withCapacity(alloc: std.mem.Allocator, cap: usize): Cmds<Msg> ! RaiiColError {
        let items = ManagedVec<Effect<Msg> >.init(alloc);
        let ok = false;
        defer if (!ok) items.~init();
        if (cap > 0) items.reserve(cap)?;
        ok = true;
        return Cmds<Msg>{ items: move items };
    }

    fn len(): usize { return _.items.len; }
    fn isEmpty(): bool { return _.items.len == 0; }
    fn clear(*_) { _.items.clearRetainingCapacity(); }

    fn push(*_, move eff: Effect<Msg>): void ! RaiiColError {
        _.items.push(move eff)?;
    }

    fn pop(*_): Effect<Msg>? {
        return _.items.pop();
    }

    /// Reverses `items` in place and pushes every effect onto `dst` in LIFO-pop = FIFO-visit order
    /// (matching Blood `drain_sink` which reverses onto `cmd_pending` so popping `cmd_pending`
    /// executes effects in exact FIFO push order).
    fn drainIntoStack(*_, dst: *ManagedVec<Effect<Msg> >): void ! RaiiColError {
        while (eff := _.items.pop()) {
            dst.push(move eff)?;
        }
    }

    /// Reverses `items` in place and appends every effect onto `dst` in exact FIFO order.
    fn drainFifoInto(*_, dst: *ManagedVec<Effect<Msg> >): void ! RaiiColError {
        const n = _.items.len;
        if (n == 0) return;
        dst.reserve(n)?;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            dst.push(_.items.buf[i])?;
        }
        _.items.clearRetainingCapacity();
    }

    /// Appends all effects from a child `Cmds<Child>` mapped through `mapper` in exact FIFO order.
    fn appendMapped(*_, comptime Child: type, child: *Cmds<Child>, mapper: fn (Child) Msg): void ! RaiiColError {
        const n = child.items.len;
        if (n == 0) return;
        const base_len = _.items.len;
        let done = false;
        defer if (!done && _.items.len > base_len) _.items.truncate(base_len);
        _.items.reserve(n)?;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            _.items.push(effectMap(Child, Msg, child.items.buf[i], mapper))?;
        }
        child.items.clearRetainingCapacity();
        done = true;
    }

    fn send(*_, move msg: Msg): void ! RaiiColError {
        _.items.push(Effect<Msg>.send(move msg))?;
    }

    fn afterNs(*_, delay_ns: u64, move msg: Msg): void ! RaiiColError {
        _.items.push(Effect<Msg>.after(delay_ns, move msg))?;
    }

    fn afterMs(*_, delay_ms: u64, move msg: Msg): void ! RaiiColError {
        const ns: u64 = delay_ms *| 1_000_000;
        _.afterNs(ns, move msg)?;
    }

    fn focus(*_, id: Id): void ! RaiiColError {
        _.items.push(Effect<Msg>.focus(id))?;
    }

    fn animate(*_, id: Id, prop: Prop, to: f32, token: Token): void ! RaiiColError {
        _.items.push(Effect<Msg>.anim(id, prop, to, token))?;
    }

    fn quit(*_): void ! RaiiColError {
        _.items.push(Effect<Msg>.quit())?;
    }

    fn fullscreen(*_): void ! RaiiColError {
        _.items.push(Effect<Msg>.fullscreen())?;
    }

    fn setEnabled(*_, id: Id, enabled: bool): void ! RaiiColError {
        _.items.push(Effect<Msg>.auth(AuthorityChange.enable(id, enabled)))?;
    }

    fn revoke(*_, id: Id): void ! RaiiColError {
        _.items.push(Effect<Msg>.auth(AuthorityChange.revoke(id)))?;
    }

    fn retire(*_, id: Id): void ! RaiiColError {
        _.items.push(Effect<Msg>.auth(AuthorityChange.retire(id)))?;
    }

    fn deinit(*_) { _.~init(); }
    ~init() { _.items.~init(); }
}

/// Convenience factory for `Cmds<Msg>`.
pub fn makeCmds(comptime Msg: type, alloc: std.mem.Allocator): Cmds<Msg> {
    return Cmds<Msg>.init(alloc);
}

// ============================================================================
// Checked `MemoGroup` & Subtree Memoization Coordinator (ported from memo.blood)
// ============================================================================

/// Receipt for an open memo group; closes only the matching top stack entry once.
pub struct MemoGroup {
    serial: u64 = 0,

    fn eql(other: MemoGroup): bool { return _.serial == other.serial; }
}

/// Runtime read-tracking state paired with `MemoBook<Msg>` during a declaration draw pass.
pub struct MemoDrawState {
    window: u64 = 1,
    vw: f32 = 0.0,
    vh: f32 = 0.0,
    rtl: bool = false,
    hovered: Id = NO_KEY,
    reads_viewport: bool = false,
    reads_hover: bool = false,
    reads_measure: bool = false,
    measure_miss: bool = false,
    measure_font_epoch: u64 = 0,
    measure_fill_rev: u64 = 0,
    measure_drop_rev: u64 = 0,
    memo_uncached: bool = false,
    is_probe: bool = false,
    has_active_request: bool = false,
    memo_poisoned: bool = false,
    edit_gen: u64 = 0,
    memo_edit_floor: usize = std.math.maxInt(usize),
    last_closed: u32 = NO_NODE,
    cur_ord: u32 = 0,

    fn beginFrame(*_, window: u64, vw: f32, vh: f32, hovered: Id) {
        _.window = window;
        _.vw = vw;
        _.vh = vh;
        _.hovered = hovered;
        _.reads_viewport = false;
        _.reads_hover = false;
        _.reads_measure = false;
        _.measure_miss = false;
        _.memo_poisoned = false;
        _.memo_edit_floor = std.math.maxInt(usize);
        _.last_closed = NO_NODE;
        _.cur_ord = 0;
    }

    fn isClaimable(): bool {
        return !_.memo_uncached && !_.is_probe && !_.has_active_request;
    }
}

/// Invalidates any active memo recording or saved memo runs touching `node`.
pub fn memoInvalidate(comptime Msg: type, book: *MemoBook<Msg>, node: usize) {
    if (rec := book.recording) {
        if (node < rec.start.nodes) book.recording = null;
    }
    let n = book.runs.len;
    while (n > 0 && node < book.runs.buf[n - 1].end_idx) {
        n -= 1;
    }
    if (n < book.runs.len) book.runs.truncate(n);
}

/// Records an out-of-band edit to `node` (style/paint/live-box/surface) that breaks memo closure.
pub fn memoEdit(comptime Msg: type, book: *MemoBook<Msg>, state: *MemoDrawState, node: usize) {
    state.edit_gen = state.edit_gen +% 1;
    if (node < state.memo_edit_floor) state.memo_edit_floor = node;
    memoInvalidate(Msg, book, node);
}

/// Mixes two dependency stamps for `memo2` matching Blood `STAMP_MEMO2`.
@inline
pub fn memoStamp2(a: u64, b: u64): u64 {
    return stampMix(stampMix(STAMP_MEMO2, a), b);
}

/// Mixes three dependency stamps for `memo3` matching Blood `STAMP_MEMO3`.
@inline
pub fn memoStamp3(a: u64, b: u64, c: u64): u64 {
    return stampMix(stampMix(stampMix(STAMP_MEMO3, a), b), c);
}

fn openMemoGroup(comptime Msg: type, book: *MemoBook<Msg>, state: *MemoDrawState, parent: u32): MemoGroup ! RaiiColError {
    book.serial += 1;
    book.stack.push(OpenMemo{
        serial: book.serial,
        parent: parent,
        read_before: state.reads_viewport,
        read_hover_before: state.reads_hover,
        read_measure_before: state.reads_measure,
        miss_measure_before: state.measure_miss,
    })?;
    state.reads_viewport = false;
    state.reads_hover = false;
    state.reads_measure = false;
    state.measure_miss = false;
    return MemoGroup{ serial: book.serial };
}

fn beginMemoSlot(
    comptime Msg: type,
    book: *MemoBook<Msg>,
    state: *MemoDrawState,
    decl: *Decl,
    msgs: *ManagedVec<Msg>,
    fields_len: usize,
    parent: u32,
    slot: usize,
    stamp: u64,
): MemoGroup? ! RaiiColError {
    const entry_seen = book.entries.buf[slot].seen;
    const duplicate = entry_seen == book.draw;
    const in_ov = parent != NO_NODE && (parent as usize) < decl.len() && decl.isOverlay(parent as usize);
    const ord_delta = book.entries.buf[slot].ord_delta;
    const env = MemoContext{
        window: state.window,
        stamp: stamp,
        rtl: state.rtl,
        width: state.vw,
        height: state.vh,
        hovered: state.hovered,
        in_overlay: in_ov,
        measure_font_epoch: state.measure_font_epoch,
        measure_fill_rev: state.measure_fill_rev,
        measure_drop_rev: state.measure_drop_rev,
    };
    const ord_ok = ord_delta == 0 || book.entries.buf[slot].start_ord == state.cur_ord;
    if (!duplicate && ord_ok) {
        const first = decl.len();
        if (book.tryReplaySlot(slot, env, parent, decl, msgs)?) {
            if (ord_delta > 0) state.cur_ord = state.cur_ord +% ord_delta;
            if (book.entries.buf[slot].reads_viewport) state.reads_viewport = true;
            if (book.entries.buf[slot].reads_hover) state.reads_hover = true;
            if (book.entries.buf[slot].reads_measure) state.reads_measure = true;
            if (book.entries.buf[slot].measure_miss) state.measure_miss = true;
            const after = decl.len();
            if (after > first) {
                let r = first;
                while (true) {
                    const nxt: usize = decl.end_idx.buf[r] as usize;
                    if (nxt <= r || nxt >= after) break;
                    r = nxt;
                }
                state.last_closed = r as u32;
            }
            state.edit_gen = state.edit_gen +% 1;
            return null;
        }
    }
    if (!duplicate) {
        book.entries.buf[slot].seen = book.draw;
        book.active += 1;
    }
    book.entries.buf[slot].ready = false;
    book.entries.buf[slot].msgs.clearRetainingCapacity();
    if (!duplicate) {
        book.entries.buf[slot].stamp = stamp;
        book.entries.buf[slot].rtl = state.rtl;
        book.entries.buf[slot].in_overlay = in_ov;
        book.entries.buf[slot].window = state.window;
        book.entries.buf[slot].width = state.vw;
        book.entries.buf[slot].height = state.vh;
        const start = MemoStart.snapshot(decl, msgs.len, fields_len, state.cur_ord);
        book.recording = Recording{ slot: slot, start: start };
    }
    return openMemoGroup(Msg, book, state, parent)?;
}

/// Attempts to replay a memoized region keyed by UTF-8 `key_bytes` under `scope`.
/// Returns `null` on a cache hit (having replayed the cached nodes into `decl`/`msgs`),
/// or a `MemoGroup` receipt when the caller must declare the region and call `endMemo`.
pub fn beginMemo(
    comptime Msg: type,
    book: *MemoBook<Msg>,
    state: *MemoDrawState,
    decl: *Decl,
    msgs: *ManagedVec<Msg>,
    fields_len: usize,
    scope: Id,
    parent: u32,
    key_bytes: []const u8,
    stamp: u64,
): MemoGroup? ! RaiiColError {
    book.recording = null;
    state.memo_poisoned = true;
    if (!state.isClaimable()) {
        return openMemoGroup(Msg, book, state, parent)?;
    }
    const slot = book.claimBytes(scope, key_bytes)?;
    return beginMemoSlot(Msg, book, state, decl, msgs, fields_len, parent, slot, stamp)?;
}

/// Indexed twin of `beginMemo` keyed by `(prefix, ix)` in a domain disjoint from byte keys.
pub fn beginMemoPrefixed(
    comptime Msg: type,
    book: *MemoBook<Msg>,
    state: *MemoDrawState,
    decl: *Decl,
    msgs: *ManagedVec<Msg>,
    fields_len: usize,
    scope: Id,
    parent: u32,
    prefix: []const u8,
    ix: u64,
    stamp: u64,
): MemoGroup? ! RaiiColError {
    book.recording = null;
    state.memo_poisoned = true;
    if (!state.isClaimable()) {
        return openMemoGroup(Msg, book, state, parent)?;
    }
    const slot = book.claimPrefixed(scope, prefix, ix)?;
    return beginMemoSlot(Msg, book, state, decl, msgs, fields_len, parent, slot, stamp)?;
}

/// Closes an open `MemoGroup`, capturing its declared slice into the memo cache when clean.
pub fn endMemo(
    comptime Msg: type,
    book: *MemoBook<Msg>,
    state: *MemoDrawState,
    decl: &Decl,
    msgs: &ManagedVec<Msg>,
    fields_len: usize,
    parent: u32,
    group: MemoGroup,
): bool ! RaiiColError {
    const depth = book.stack.len;
    if (depth == 0) return false;
    const opened = book.stack.buf[depth - 1];
    if (group.serial != opened.serial || parent != opened.parent) return false;
    book.stack.truncate(depth - 1);
    if (rec := book.recording) {
        const closed = state.memo_edit_floor >= rec.start.nodes
            && fields_len == rec.start.fields
            && decl.len() >= rec.start.nodes;
        if (closed) {
            const slot = rec.slot;
            const env = MemoContext{
                window: state.window,
                stamp: book.entries.buf[slot].stamp,
                rtl: state.rtl,
                width: state.vw,
                height: state.vh,
                hovered: if (state.reads_hover) state.hovered else NO_KEY,
                in_overlay: book.entries.buf[slot].in_overlay,
                measure_font_epoch: if (state.reads_measure) state.measure_font_epoch else 0,
                measure_fill_rev: if (state.reads_measure) state.measure_fill_rev else 0,
                measure_drop_rev: if (state.reads_measure) state.measure_drop_rev else 0,
            };
            book.entries.buf[slot].reads_viewport = state.reads_viewport;
            book.entries.buf[slot].reads_hover = state.reads_hover;
            book.entries.buf[slot].reads_measure = state.reads_measure;
            book.entries.buf[slot].measure_miss = state.measure_miss;
            book.entries.buf[slot].start_ord = rec.start.start_ord;
            book.entries.buf[slot].ord_delta = state.cur_ord -% rec.start.start_ord;
            book.captureSlot(slot, env, decl, msgs.asSlice(), rec.start)?;
            book.noteRun(slot, rec.start.nodes, decl.len())?;
        }
    }
    book.recording = null;
    if (opened.read_before) state.reads_viewport = true;
    if (opened.read_hover_before) state.reads_hover = true;
    if (opened.read_measure_before) state.reads_measure = true;
    if (opened.miss_measure_before) state.measure_miss = true;
    return true;
}

/// Aborts an open `MemoGroup` without caching its partial declaration, restoring read flags.
pub fn abortMemo(
    comptime Msg: type,
    book: *MemoBook<Msg>,
    state: *MemoDrawState,
    parent: u32,
    group: MemoGroup,
): bool {
    const depth = book.stack.len;
    if (depth == 0) return false;
    const opened = book.stack.buf[depth - 1];
    if (group.serial != opened.serial || parent != opened.parent) return false;
    book.stack.truncate(depth - 1);
    if (rec := book.recording) {
        book.entries.buf[rec.slot].ready = false;
        book.entries.buf[rec.slot].msgs.clearRetainingCapacity();
    }
    book.recording = null;
    if (opened.read_before) state.reads_viewport = true;
    if (opened.read_hover_before) state.reads_hover = true;
    if (opened.read_measure_before) state.reads_measure = true;
    if (opened.miss_measure_before) state.measure_miss = true;
    return true;
}

/// Transfers a live `MemoBook<Msg>` from `other` into `dst` in O(1) without reallocation.
pub fn takeMemoBook(comptime Msg: type, dst: *MemoBook<Msg>, other: *MemoBook<Msg>) {
    if (other.entries.len == 0) return;
    const old = move dst.*;
    dst.* = move other.*;
    other.* = move old;
}

// ============================================================================
// Paint-Only `LiveBox` Descriptor & Slot Table (ported from live_box.blood)
// ============================================================================

/// True when node kind `k` is a container group eligible for a `LiveBox` background binding.
@inline
pub fn isLiveGroupKind(k: NodeKind): bool {
    switch (k) {
        .Row, .Col, .Stack => return true,
        else => return false,
    }
}

/// Paint-only live background override applied directly to encoded GPU quads (`applyLive`).
/// `rect == null` restores the group's full laid rectangle; a zero extent hides the surface.
pub struct LiveBox {
    fill: Color = Color{},
    rect: Rect? = null,

    static fn solid(fill: Color): LiveBox { return LiveBox{ fill: fill, rect: null }; }
    static fn clipped(fill: Color, rect: Rect): LiveBox { return LiveBox{ fill: fill, rect: rect }; }

    fn isHidden(): bool {
        if (r := _.rect) return !(r.w > 0.0 && r.h > 0.0);
        return false;
    }

    fn eql(other: LiveBox): bool {
        if (!_.fill.eql(other.fill)) return false;
        if (a := _.rect) {
            if (b := other.rect) return a.eql(b);
            return false;
        }
        return other.rect == null;
    }
}

/// Binds the currently open container `node` to live slot `slot` in `decl.live_boxes`,
/// enforcing ascending node order and single-binding-per-group invariants.
pub fn bindLiveBox(decl: *Decl, open_top: u32?, slot: u32): bool ! RaiiColError {
    const node = open_top ?? return false;
    const i: usize = node as usize;
    if (i + 1 != decl.len()) return false;
    if (!isLiveGroupKind(decl.kind.buf[i])) return false;
    const count = decl.live_boxes.len;
    if (count > 0 && decl.live_boxes.buf[count - 1].node >= node) return false;
    decl.live_boxes.push(LiveAt{ node: node, slot: slot })?;
    return true;
}

/// Slot table storing active `LiveBox` values indexed by slot number for fast paint-only updates.
pub struct LiveBoxTable {
    values: ManagedVec<LiveBox?>,
    gen: u64 = 0,

    static fn init(alloc: std.mem.Allocator): LiveBoxTable {
        return LiveBoxTable{ values: ManagedVec<LiveBox?>.init(alloc), gen: 0 };
    }

    fn clear(*_) {
        _.values.clearRetainingCapacity();
        _.gen +%= 1;
    }

    fn set(*_, slot: u32, box_val: LiveBox): void ! RaiiColError {
        const idx: usize = slot as usize;
        while (_.values.len <= idx) {
            _.values.push(null)?;
        }
        _.values.buf[idx] = box_val;
        _.gen +%= 1;
    }

    fn clearSlot(*_, slot: u32) {
        const idx: usize = slot as usize;
        if (idx < _.values.len) {
            _.values.buf[idx] = null;
            _.gen +%= 1;
        }
    }

    fn get(slot: u32): LiveBox? {
        const idx: usize = slot as usize;
        if (idx >= _.values.len) return null;
        return _.values.buf[idx];
    }

    fn len(): usize { return _.values.len; }

    fn deinit(*_) { _.~init(); }
    ~init() { _.values.~init(); }
}
