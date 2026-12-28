// Origin: Ported from _ref/blood/pkg/ui/text/edit_core.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Shared text editing core, UAX #29 grapheme cluster stepping (reusing `cap:unicode`),
// keyboard shortcut decoder, vertical font metrics, and paint-only text slide metadata.

import std from "std";
import { decodeUtf8Lossy, GraphemeIterator, isWhitespace, isAsciiAlphanumeric, REPLACEMENT_CHAR } from "cap:unicode";

pub const MAX_LAYOUT_F32: f32 = 16777216.0;
pub const FONT_METRICS_LEN: usize = 4;

pub fn nonnegF32(v: f32): f32 { return if (!std.math.isFinite(v) || !(v > 0.0)) 0.0 else v; }
pub fn cleanLetterSpacing(spacing: f32): f32 { return if (std.math.isFinite(spacing) && spacing != 0.0) spacing else 0.0; }

pub fn trackedAdvance(base: f32, spacing: f32): f32 {
    const b: f32 = if (std.math.isFinite(base) && base > 0.0) base else 0.0;
    const ls = cleanLetterSpacing(spacing);
    if (ls >= 0.0 && b > MAX_LAYOUT_F32 - ls) return MAX_LAYOUT_F32;
    return nonnegF32(b + ls);
}

pub fn trackedSpanWidth(advance: f32, count: u64): f32 {
    if (count == 0) return 0.0;
    const n: f32 = count as f32;
    return if (advance > MAX_LAYOUT_F32 / n) MAX_LAYOUT_F32 else nonnegF32(advance * n);
}

/// Directional UTF-8 byte selection; reversed selections (`anchor > caret`) are valid.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Selection {
    pub anchor: usize = 0,
    pub caret: usize = 0,
    pub fn start(): usize { return if (_.anchor < _.caret) _.anchor else _.caret; }
    pub fn end(): usize { return if (_.anchor > _.caret) _.anchor else _.caret; }
    pub fn len(): usize { return _.end() - _.start(); }
    pub fn isEmpty(): bool { return _.anchor == _.caret; }
    pub fn eql(other: Selection): bool { return _.anchor == other.anchor && _.caret == other.caret; }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ByteSpan {
    pub start: usize = 0,
    pub end: usize = 0,
    pub fn len(): usize { return if (_.end > _.start) (_.end - _.start) else 0; }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Edge: u8 { Before = 0, After = 1 }

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CaretUnit: u8 { Grapheme = 0, Word = 1, Line = 2 }

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum KeyKind: u8 {
    Tab = 0, Enter = 1, Escape = 2, Backspace = 3, Space = 4, Insert = 5, Delete = 6,
    Home = 7, End = 8, PageUp = 9, PageDown = 10, Left = 11, Right = 12, Up = 13, Down = 14,
    FnKey = 15, Char = 16, Hotkey = 17,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KeyIn {
    pub kind: KeyKind = .Char,
    pub code: u32 = 0,
    pub static fn named(kind: KeyKind): KeyIn { return KeyIn{ kind: kind, code: 0 }; }
    pub static fn charKey(ch: u32): KeyIn { return KeyIn{ kind: .Char, code: ch }; }
    pub static fn fnKey(n: u8): KeyIn { return KeyIn{ kind: .FnKey, code: n as u32 }; }
    pub static fn hotkey(id: u32): KeyIn { return KeyIn{ kind: .Hotkey, code: id }; }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Mods { pub cmd: bool = false, pub shift: bool = false, pub opt: bool = false, pub ctrl: bool = false }

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EditKeyKind: u8 { Pass = 0, Move = 1, Delete = 2, SelectAll = 3, Copy = 4, Cut = 5, Paste = 6, Undo = 7, Redo = 8 }

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EditKey {
    pub kind: EditKeyKind = .Pass,
    pub unit: CaretUnit = .Grapheme,
    pub right: bool = false,
    pub extend: bool = false,
    pub static fn pass(): EditKey { return EditKey{ kind: .Pass }; }
    pub static fn simple(kind: EditKeyKind): EditKey { return EditKey{ kind: kind }; }
    pub static fn moveAction(unit: CaretUnit, right: bool, extend: bool): EditKey { return EditKey{ kind: .Move, unit: unit, right: right, extend: extend }; }
    pub static fn deleteAction(unit: CaretUnit, right: bool): EditKey { return EditKey{ kind: .Delete, unit: unit, right: right }; }
}

pub fn editKey(key: KeyIn, mods: Mods): EditKey {
    return editKeyOn(key, mods, @import("builtin").os.tag == .macos);
}

/// Platform-explicit shortcut decoder (`mods.cmd` is Cmd on macOS, Ctrl on Linux/Windows).
pub fn editKeyOn(key: KeyIn, mods: Mods, mac: bool): EditKey {
    const ch: u32 = if (key.kind == .Char) (if (key.code >= 'A' && key.code <= 'Z') (key.code + 32) else key.code) else 0;
    if (mods.cmd && !mods.opt && !mods.ctrl && (!mods.shift || ch == 'z')) {
        if (ch == 'a') return EditKey.simple(.SelectAll);
        if (ch == 'c') return EditKey.simple(.Copy);
        if (ch == 'x') return EditKey.simple(.Cut);
        if (ch == 'v') return EditKey.simple(.Paste);
        if (ch == 'z') return EditKey.simple(if (mods.shift) .Redo else .Undo);
        if (ch == 'y' && !mac) return EditKey.simple(.Redo);
    }
    if (mac && mods.ctrl && !mods.cmd && !mods.opt) {
        if (ch == 'a' || ch == 'e') return EditKey.moveAction(.Line, ch == 'e', mods.shift);
        if (ch == 'b' || ch == 'f') return EditKey.moveAction(.Grapheme, ch == 'f', mods.shift);
        if (ch == 'd' || ch == 'h') return EditKey.deleteAction(.Grapheme, ch == 'd');
        if (ch == 'k' || ch == 'u') return EditKey.deleteAction(.Line, ch == 'k');
    }
    if (mods.ctrl) return EditKey.pass();
    const unit: CaretUnit = if (mods.cmd && mac) .Line else if (mods.opt || mods.cmd) .Word else .Grapheme;
    if (key.kind == .Left) return EditKey.moveAction(unit, false, mods.shift);
    if (key.kind == .Right) return EditKey.moveAction(unit, true, mods.shift);
    if (key.kind == .Home) return EditKey.moveAction(.Line, false, mods.shift);
    if (key.kind == .End) return EditKey.moveAction(.Line, true, mods.shift);
    if (key.kind == .Backspace) return EditKey.deleteAction(unit, false);
    if (key.kind == .Delete) return EditKey.deleteAction(unit, true);
    if (key.kind == .Char && key.code == 8) return EditKey.deleteAction(unit, false);
    return EditKey.pass();
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Utf8Scalar { pub codepoint: u32 = REPLACEMENT_CHAR, pub step: usize = 0 }

pub fn utf8IsLead(b: u8): bool { return (b & 0xC0) != 0x80; }

/// Decodes one UTF-8 scalar at `at` within `bytes[..limit]`, reusing `cap:unicode`.
pub fn utf8Scalar(bytes: []const u8, at: usize, limit: usize): Utf8Scalar {
    const lim = if (limit <= bytes.len) limit else bytes.len;
    if (at >= lim) return Utf8Scalar{ codepoint: REPLACEMENT_CHAR, step: 0 };
    const step = decodeUtf8Lossy(bytes[0..lim], at);
    return Utf8Scalar{ codepoint: step.codepoint, step: if (step.len > 0) (step.len as usize) else 1 };
}

fn snapUtf8ScalarDown(bytes: []const u8, base: usize, at: usize): usize {
    if (at <= base) return base;
    let p = if (at <= bytes.len) at else bytes.len;
    if (p <= base || p == bytes.len || utf8IsLead(bytes[p])) return p;
    let back: usize = 0;
    while (p > base && back < 4 && !utf8IsLead(bytes[p])) { p -= 1; back += 1; }
    if (!utf8IsLead(bytes[p])) return at;
    const step = decodeUtf8Lossy(bytes, p);
    return if (step.valid && p + (step.len as usize) > at) p else at;
}

/// Zero-allocation UAX #29 extended grapheme cluster forward step via `cap:unicode`.
pub fn nextUtf8Cluster(bytes: []const u8, at: usize, limit: usize): usize {
    const lim = if (limit <= bytes.len) limit else bytes.len;
    if (at >= lim) return lim;
    let it = GraphemeIterator.init(bytes[at..lim]);
    if (span := it.nextSpan()) return at + span.end;
    return lim;
}

/// Start of the UAX #29 extended grapheme cluster holding byte `at - 1` of `bytes[base..]`.
pub fn prevUtf8Cluster(bytes: []const u8, base: usize, at: usize): usize {
    const end = if (at <= bytes.len) at else bytes.len;
    if (end <= base) return base;
    if (end >= base + 1 && bytes[end - 1] < 0x80) {
        const last = bytes[end - 1];
        if (last == 0x0A && end >= base + 2 && bytes[end - 2] == 0x0D) return end - 2;
        if (last >= 0x20 && last < 0x7F) {
            if (end == base + 1) return base;
            if (bytes[end - 2] >= 0x20 && bytes[end - 2] < 0x7F) return end - 1;
        }
    }
    let scan_start = base;
    if (end > base + 64) {
        let probe = end - 64;
        while (probe > base) {
            if (bytes[probe] >= 0x20 && bytes[probe] < 0x7F) { scan_start = probe; break; }
            probe -= 1;
        }
    }
    let it = GraphemeIterator.init(bytes[scan_start..end]);
    let last_start = scan_start;
    while (span := it.nextSpan()) { last_start = scan_start + span.start; }
    return last_start;
}

pub fn snapUtf8Cluster(bytes: []const u8, base: usize, limit: usize, at: usize): usize {
    const lim = if (limit <= bytes.len) limit else bytes.len;
    if (at <= base || lim <= base) return base;
    if (at >= lim) return lim;
    const a0 = snapUtf8ScalarDown(bytes, base, at);
    if (a0 <= base) return base;
    const p = prevUtf8Cluster(bytes, base, a0);
    return if (nextUtf8Cluster(bytes, p, lim) <= a0) a0 else p;
}

pub fn snapBoundary(bytes: []const u8, at: usize, edge: Edge): usize {
    const clamped = if (at > bytes.len) bytes.len else at;
    const down = snapUtf8Cluster(bytes, 0, bytes.len, clamped);
    if (edge == .Before || down == clamped) return down;
    return nextUtf8Cluster(bytes, down, bytes.len);
}

enum EditClass: u8 { Word = 0, Space = 1, Symbol = 2 }

fn editUnit(bytes: []const u8, at: usize, limit: usize): EditClass {
    const c = utf8Scalar(bytes, at, limit).codepoint;
    if (isWhitespace(c)) return .Space;
    if (c < 128) return if (isAsciiAlphanumeric(c as u21) || c == '_') .Word else .Symbol;
    if ((c >= 0x2000 && c <= 0x206F) || (c >= 0x2190 && c <= 0x2BFF) ||
        (c >= 0x3000 && c <= 0x303F) || (c >= 0x1F000 && c <= 0x1FAFF)) return .Symbol;
    return .Word;
}

/// Apostrophe between letters belongs to the word ("don't," selects "don't").
fn editClass(bytes: []const u8, base: usize, limit: usize, at: usize): EditClass {
    const cp = utf8Scalar(bytes, at, limit).codepoint;
    if (at > base && (cp == 39 || cp == 0x2019)) {
        const next = nextUtf8Cluster(bytes, at, limit);
        if (next < limit && editUnit(bytes, prevUtf8Cluster(bytes, base, at), limit) == .Word &&
            editUnit(bytes, next, limit) == .Word) return .Word;
    }
    return editUnit(bytes, at, limit);
}

fn editIsWord(bytes: []const u8, base: usize, limit: usize, at: usize): bool { return editClass(bytes, base, limit, at) == .Word; }

fn editLen(bytes: []const u8, base: usize, len: usize): usize {
    if (base >= bytes.len) return 0;
    const avail = bytes.len - base;
    return if (len > avail) avail else len;
}

pub fn editSnap(bytes: []const u8, base: usize, len: usize, pos: usize): usize {
    const n = editLen(bytes, base, len);
    return snapUtf8Cluster(bytes, base, base + n, base + (if (pos > n) n else pos)) - base;
}

/// Computes the landing byte offset (relative to `base`) of one caret step from `from_pos`.
pub fn editStep(bytes: []const u8, base: usize, len: usize, from_pos: usize, right: bool, unit: CaretUnit): usize {
    const n = editLen(bytes, base, len);
    if (n == 0) return 0;
    if (unit == .Line) return if (right) n else 0;
    const limit = base + n;
    let p = base + editSnap(bytes, base, n, from_pos);
    if (right) {
        if (unit == .Grapheme) return nextUtf8Cluster(bytes, p, limit) - base;
        while (p < limit && !editIsWord(bytes, base, limit, p)) { p = nextUtf8Cluster(bytes, p, limit); }
        while (p < limit && editIsWord(bytes, base, limit, p)) { p = nextUtf8Cluster(bytes, p, limit); }
    } else {
        if (unit == .Grapheme) {
            const clamped = if (from_pos < n) from_pos else n;
            return if (clamped > p - base) (p - base) else (prevUtf8Cluster(bytes, base, p) - base);
        }
        while (p > base && !editIsWord(bytes, base, limit, prevUtf8Cluster(bytes, base, p))) { p = prevUtf8Cluster(bytes, base, p); }
        while (p > base && editIsWord(bytes, base, limit, prevUtf8Cluster(bytes, base, p))) { p = prevUtf8Cluster(bytes, base, p); }
    }
    return p - base;
}

@[Copy, Clone, PartialEq, Eq, Debug]
pub struct EditRun { pub start: usize = 0, pub end: usize = 0 }

/// Contiguous run of one class (word, spaces, or symbols) around `at` for double-click selection.
pub fn editRun(bytes: []const u8, base: usize, len: usize, at: usize): EditRun {
    const n = editLen(bytes, base, len);
    if (n == 0) return EditRun{};
    const limit = base + n;
    const snapped = base + editSnap(bytes, base, n, at);
    const start = if (snapped == limit) prevUtf8Cluster(bytes, base, snapped) else snapped;
    const kind = editClass(bytes, base, limit, start);
    let lo = start;
    let hi = nextUtf8Cluster(bytes, start, limit);
    while (lo > base) {
        const prev = prevUtf8Cluster(bytes, base, lo);
        if (editClass(bytes, base, limit, prev) != kind) break;
        lo = prev;
    }
    while (hi < limit && editClass(bytes, base, limit, hi) == kind) { hi = nextUtf8Cluster(bytes, hi, limit); }
    return EditRun{ start: lo - base, end: hi - base };
}

/// UTF-16 code units in the first `upto` bytes of `bytes[base..base + len]`, for OS IME ranges.
pub fn editUtf16(bytes: []const u8, base: usize, len: usize, upto: usize): u32 {
    const n = editLen(bytes, base, len);
    const limit = base + (if (upto < n) upto else n);
    let total_units: u32 = 0;
    let p = base;
    while (p < limit) {
        const sc = utf8Scalar(bytes, p, limit);
        if (sc.step == 0) break;
        total_units += if (sc.codepoint >= 0x10000) 2 else 1;
        p += sc.step;
    }
    return total_units;
}

@[Copy, Clone, PartialEq, Debug]
pub struct GlyphMetrics { pub w: f32 = 0.0, pub h: f32 = 0.0, pub base: f32 = 0.0, pub cap: f32 = 0.0 }

/// Vertical font metrics for one face at one size, in points (port of `metrics.blood`).
@[Copy, Clone, PartialEq, Debug]
pub struct FontMetrics {
    pub ascent: f32 = 0.0,
    pub descent: f32 = 0.0,
    pub leading: f32 = 0.0,
    pub cap_height: f32 = 0.0,

    pub static fn fallback(sc: f32): FontMetrics {
        const s = nonnegF32(sc);
        return FontMetrics{ ascent: 12.0 * s, descent: 4.0 * s, leading: 0.0, cap_height: 9.0 * s };
    }

    pub fn valid(): bool {
        return std.math.isFinite(_.ascent) && std.math.isFinite(_.descent) &&
            std.math.isFinite(_.leading) && std.math.isFinite(_.cap_height) &&
            _.ascent > 0.0 && _.descent >= 0.0 && _.leading >= 0.0 && _.cap_height >= 0.0;
    }

    pub fn lineH(): f32 { return _.ascent + _.descent + _.leading; }
    pub fn base(): f32 { return _.leading * 0.5 + _.ascent; }

    pub fn ink(w: f32, lines: u64): GlyphMetrics {
        const n: u64 = if (lines == 0) 1 else lines;
        return GlyphMetrics{ w: w, h: _.lineH() * (n as f32), base: _.base(), cap: _.cap_height };
    }
}

/// Sparse paint-only text displacement (port of `slide.blood`).
@[Copy, Clone, PartialEq, Debug]
pub struct TextSlide {
    pub node: u32 = 0,
    pub dx: f32 = 0.0,
    pub dy: f32 = 0.0,
    pub fade_y: f32 = 0.0,
    pub min_w: f32 = 0.0,
    pub top_inset: f32 = 0.0,

    pub fn isValid(): bool {
        return std.math.isFinite(_.dx) && std.math.isFinite(_.dy) &&
            std.math.isFinite(_.fade_y) && _.fade_y >= 0.0;
    }
}
