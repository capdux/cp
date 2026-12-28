// Origin: Ported from _ref/blood/pkg/ui/field/offsets.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Portable caret offset map and UAX #9 BiDi visual reordering (P2/P3, W1-W7, N1-N2, I1-I2, L1-L2).
// Spans are measured in bounded 128-byte chunks so large pastes stay linear in length.

import std from "std";
import { ManagedVec, RaiiColError } from "cap:col";
import { utf8Scalar } from "../text/editCore.cp";

pub const BIDI_L: u8 = 0;
pub const BIDI_R: u8 = 1;
pub const BIDI_AL: u8 = 2;
pub const BIDI_EN: u8 = 3;
pub const BIDI_AN: u8 = 4;
pub const BIDI_ES: u8 = 5;
pub const BIDI_ET: u8 = 6;
pub const BIDI_CS: u8 = 7;
pub const BIDI_NSM: u8 = 8;
pub const BIDI_WS: u8 = 9;
pub const BIDI_ON: u8 = 10;
pub const BIDI_BN: u8 = 11;
pub const BIDI_CLASS_MASK: u8 = 0x7F;
pub const BIDI_ORIG_L1_RESET: u8 = 0x80;
pub const MAX_BIDI_LEVEL: u8 = 2;
pub const BIDI_RTL_MIN_CP: u32 = 0x0590;
pub const BIDI_MAX_TEXT: usize = 1048576;
pub const BIDI_CHUNK: usize = 128;
const BIDI_NONE: u8 = 0xFF;

fn isStrongClass(cls: u8): bool { return cls == BIDI_L || cls == BIDI_R || cls == BIDI_AL; }
fn isAnPrepend(cp: u32): bool { return (cp >= 0x0600 && cp <= 0x0605) || cp == 0x06DD || cp == 0x0890 || cp == 0x0891 || cp == 0x08E2; }
pub fn bidiIsIsolateFormatter(cp: u32): bool { return cp >= 0x2066 && cp <= 0x2069; }

pub fn bidiPackClass(raw_cls: u8, l1_reset: bool): u8 {
    const cls: u8 = raw_cls & BIDI_CLASS_MASK;
    return if (l1_reset || cls == BIDI_WS || cls == BIDI_BN) (cls | BIDI_ORIG_L1_RESET) else cls;
}

/// UAX #9 bidirectional character class of scalar `cp`.
pub fn bidiClass(cp: u32): u8 {
    if (cp < 0x80) {
        if ((cp >= 0x41 && cp <= 0x5A) || (cp >= 0x61 && cp <= 0x7A)) return BIDI_L;
        if (cp >= 0x30 && cp <= 0x39) return BIDI_EN;
        if (cp == 0x20 || cp == 0x09 || cp == 0x0C) return BIDI_WS;
        if (cp == 0x2B || cp == 0x2D) return BIDI_ES;
        if (cp == 0x23 || cp == 0x24 || cp == 0x25) return BIDI_ET;
        if (cp == 0x2C || cp == 0x2E || cp == 0x2F || cp == 0x3A) return BIDI_CS;
        if (cp <= 0x08 || (cp >= 0x0E && cp <= 0x1B) || cp == 0x7F) return BIDI_BN;
        return BIDI_ON;
    }
    if (cp <= 0x00FF) {
        if (cp == 0x00A0) return BIDI_CS;
        if (cp == 0x00AD || cp <= 0x0084 || (cp >= 0x0086 && cp <= 0x009F)) return BIDI_BN;
        if ((cp >= 0x00A2 && cp <= 0x00A5) || cp == 0x00B0 || cp == 0x00B1) return BIDI_ET;
        if (cp == 0x00B2 || cp == 0x00B3 || cp == 0x00B9) return BIDI_EN;
        if (cp == 0x00AA || cp == 0x00B5 || cp == 0x00BA || (cp >= 0x00C0 && cp != 0x00D7 && cp != 0x00F7)) return BIDI_L;
        return BIDI_ON;
    }
    if (cp >= 0x0300 && cp <= 0x036F) return BIDI_NSM;
    if (cp >= 0x0590 && cp <= 0x05FF) {
        if ((cp >= 0x0591 && cp <= 0x05BD) || cp == 0x05BF || cp == 0x05C1 || cp == 0x05C2 ||
            cp == 0x05C4 || cp == 0x05C5 || cp == 0x05C7) return BIDI_NSM;
        return BIDI_R;
    }
    if (cp >= 0x0600 && cp <= 0x06FF) {
        if (isAnPrepend(cp) || (cp >= 0x0660 && cp <= 0x0669) || cp == 0x066B || cp == 0x066C) return BIDI_AN;
        if (cp >= 0x06F0 && cp <= 0x06F9) return BIDI_EN;
        if (cp == 0x0609 || cp == 0x060A || cp == 0x066A) return BIDI_ET;
        if (cp == 0x060C) return BIDI_CS;
        if ((cp >= 0x0610 && cp <= 0x061A) || (cp >= 0x064B && cp <= 0x065F) || cp == 0x0670 ||
            (cp >= 0x06D6 && cp <= 0x06DC) || (cp >= 0x06DF && cp <= 0x06E4) ||
            cp == 0x06E7 || cp == 0x06E8 || (cp >= 0x06EA && cp <= 0x06ED)) return BIDI_NSM;
        if (cp == 0x0606 || cp == 0x0607 || cp == 0x060E || cp == 0x060F || cp == 0x06DE || cp == 0x06E9) return BIDI_ON;
        return BIDI_AL;
    }
    if (cp >= 0x0700 && cp <= 0x08FF) {
        if (cp == 0x0711 || (cp >= 0x0730 && cp <= 0x074A) || (cp >= 0x07A6 && cp <= 0x07B0) ||
            (cp >= 0x07EB && cp <= 0x07F3) || cp == 0x07FD || (cp >= 0x0816 && cp <= 0x0819) ||
            (cp >= 0x081B && cp <= 0x0823) || (cp >= 0x0825 && cp <= 0x0827) || (cp >= 0x0829 && cp <= 0x082D) ||
            (cp >= 0x0859 && cp <= 0x085B) || (cp >= 0x0898 && cp <= 0x089F) || (cp >= 0x08CA && cp <= 0x08E1) || cp == 0x08E3) return BIDI_NSM;
        if (cp >= 0x07F6 && cp <= 0x07F9) return BIDI_ON;
        if (isAnPrepend(cp)) return BIDI_AN;
        return if (cp <= 0x07BF || cp >= 0x0860) BIDI_AL else BIDI_R;
    }
    if (cp == 0x180E) return BIDI_BN;
    if ((cp >= 0x180B && cp <= 0x180D) || cp == 0x180F || (cp >= 0x1DC0 && cp <= 0x1DFF)) return BIDI_NSM;
    if (cp >= 0x2000 && cp <= 0x20CF) {
        if (cp <= 0x200A || cp == 0x2028 || cp == 0x205F) return BIDI_WS;
        if ((cp >= 0x200B && cp <= 0x200D) || (cp >= 0x202A && cp <= 0x202E) ||
            (cp >= 0x2060 && cp <= 0x2065) || (cp >= 0x206A && cp <= 0x206F)) return BIDI_BN;
        if (cp == 0x200E) return BIDI_L;
        if (cp == 0x200F) return BIDI_R;
        if (cp >= 0x2066 && cp <= 0x2069) return BIDI_ON;
        if (cp == 0x202F || cp == 0x2044) return BIDI_CS;
        if (cp == 0x2030 || cp == 0x2031 || (cp >= 0x20A0 && cp <= 0x20CF)) return BIDI_ET;
        if (cp == 0x207A || cp == 0x207B || cp == 0x208A || cp == 0x208B) return BIDI_ES;
        if (cp == 0x2070 || (cp >= 0x2074 && cp <= 0x2079) || (cp >= 0x2080 && cp <= 0x2089)) return BIDI_EN;
        return BIDI_ON;
    }
    if (cp == 0x2212) return BIDI_ES;
    if (cp == 0x3000) return BIDI_WS;
    if (cp >= 0x20D0 && cp <= 0x20FF) return BIDI_NSM;
    if (cp >= 0xFB1D && cp <= 0xFDFF) {
        if (cp == 0xFB1E) return BIDI_NSM;
        if (cp == 0xFB29) return BIDI_ES;
        if (cp >= 0xFDD0 && cp <= 0xFDEF) return BIDI_BN;
        if (cp == 0xFD3E || cp == 0xFD3F || (cp >= 0xFBC0 && cp <= 0xFBC2)) return BIDI_ON;
        return if (cp <= 0xFB4F) BIDI_R else BIDI_AL;
    }
    if (cp >= 0xFE70 && cp <= 0xFEFE) return BIDI_AL;
    if (cp == 0xFEFF) return BIDI_BN;
    if ((cp >= 0xFE00 && cp <= 0xFE0F) || (cp >= 0xFE20 && cp <= 0xFE2F)) return BIDI_NSM;
    if ((cp >= 0x10800 && cp <= 0x10FFF) || (cp >= 0x1E800 && cp <= 0x1EFFF)) {
        return if (cp >= 0x1EE00 && cp <= 0x1EEFF) BIDI_AL else BIDI_R;
    }
    if ((cp >= 0x2100 && cp <= 0x2BFF) || (cp >= 0x3001 && cp <= 0x303F) || (cp >= 0xFE10 && cp <= 0xFE6F) ||
        (cp >= 0xFF01 && cp <= 0xFF0F) || (cp >= 0xFF1A && cp <= 0xFF20) || (cp >= 0xFF3B && cp <= 0xFF40) ||
        (cp >= 0xFF5B && cp <= 0xFF65) || cp == 0xFFFD || (cp >= 0x1F000 && cp <= 0x1FAFF)) return BIDI_ON;
    if (cp >= 0xE0000 && cp <= 0xE00FF) return BIDI_BN;
    if (cp >= 0xE0100 && cp <= 0xE01EF) return BIDI_NSM;
    return BIDI_L;
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BidiRun {
    pub start: usize = 0,
    pub len: usize = 0,
    pub level: u8 = 0,
    pub fn isRtl(): bool { return (_.level & 1) != 0; }
}

@[Copy, Clone, Debug]
pub struct BidiCluster {
    base_cls: u8 = BIDI_NONE,
    base_l1: bool = false,
    promotable: bool = false,
    seen_nsm: bool = false,
    trailing_non_bn: bool = false,

    pub static fn init(): BidiCluster { return BidiCluster{}; }

    pub fn push(*_, cp: u32) {
        const bc = bidiClass(cp);
        if (bc == BIDI_BN) return;
        if (bc == BIDI_NSM) {
            if (_.base_cls == BIDI_NONE) { _.seen_nsm = true; } else { _.trailing_non_bn = true; }
            return;
        }
        if (_.base_cls == BIDI_NONE) {
            _.base_cls = bc;
            _.base_l1 = bidiIsIsolateFormatter(cp);
            _.promotable = isAnPrepend(cp);
            return;
        }
        if (_.promotable && isStrongClass(bc)) {
            _.base_cls = bc; _.base_l1 = false; _.promotable = false; _.trailing_non_bn = false;
        } else {
            if (!isAnPrepend(cp)) _.promotable = false;
            _.trailing_non_bn = true;
        }
    }

    pub fn finish(): u8 {
        if (_.base_cls != BIDI_NONE) {
            const cls: u8 = if (_.trailing_non_bn && (_.base_cls == BIDI_ES || _.base_cls == BIDI_CS || _.base_cls == BIDI_WS)) BIDI_ON else _.base_cls;
            return bidiPackClass(cls, _.base_l1 && !_.trailing_non_bn);
        }
        return if (_.seen_nsm) bidiPackClass(BIDI_NSM, false) else bidiPackClass(BIDI_BN, true);
    }
}

/// Resolves UAX #9 implicit embedding levels (W1-W7, N1-N2, I1-I2, trailing L1) in place.
pub fn bidiResolveImplicitInPlace(levels: []u8, base_rtl: bool) {
    const sos: u8 = if (base_rtl) BIDI_R else BIDI_L;
    const eos: u8 = sos;
    const n = levels.len;
    if (n == 0) return;
    const para_level: u8 = if (base_rtl) 1 else 0;

    // W1-W3
    let prev_w1: u8 = sos;
    let prev_strong_w2: u8 = sos;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const raw_cls = levels[i] & BIDI_CLASS_MASK;
        if (raw_cls == BIDI_BN) continue;
        let cls: u8 = if (raw_cls == BIDI_NSM) prev_w1 else raw_cls;
        prev_w1 = cls;
        if (isStrongClass(cls)) { prev_strong_w2 = cls; }
        else if (cls == BIDI_EN && prev_strong_w2 == BIDI_AL) { cls = BIDI_AN; }
        if (cls == BIDI_AL) cls = BIDI_R;
        levels[i] = cls | (levels[i] & BIDI_ORIG_L1_RESET);
    }
    // W4
    let prev_w4: u8 = BIDI_NONE;
    let wi: usize = 0;
    while (wi < n) : (wi += 1) {
        const raw = levels[wi];
        let cls = raw & BIDI_CLASS_MASK;
        if (cls == BIDI_BN) continue;
        if (cls == BIDI_ES || cls == BIDI_CS) {
            let nj = wi + 1;
            let next_w4: u8 = BIDI_NONE;
            while (nj < n) : (nj += 1) {
                const nc = levels[nj] & BIDI_CLASS_MASK;
                if (nc != BIDI_BN) { next_w4 = nc; break; }
            }
            if (cls == BIDI_ES && prev_w4 == BIDI_EN && next_w4 == BIDI_EN) {
                levels[wi] = BIDI_EN | (raw & BIDI_ORIG_L1_RESET); cls = BIDI_EN;
            } else if (cls == BIDI_CS && prev_w4 == next_w4 && (prev_w4 == BIDI_EN || prev_w4 == BIDI_AN)) {
                levels[wi] = prev_w4 | (raw & BIDI_ORIG_L1_RESET); cls = prev_w4;
            }
        }
        prev_w4 = cls;
    }
    // W5
    let prev_is_en = false;
    let fi: usize = 0;
    while (fi < n) : (fi += 1) {
        const raw = levels[fi];
        const cls = raw & BIDI_CLASS_MASK;
        if (cls == BIDI_BN) continue;
        if (cls == BIDI_EN) { prev_is_en = true; }
        else if (cls == BIDI_ET && prev_is_en) { levels[fi] = BIDI_EN | (raw & BIDI_ORIG_L1_RESET); }
        else { prev_is_en = false; }
    }
    let next_is_en = false;
    let bi = n;
    while (bi > 0) {
        bi -= 1;
        const raw = levels[bi];
        const cls = raw & BIDI_CLASS_MASK;
        if (cls == BIDI_BN) continue;
        if (cls == BIDI_EN) { next_is_en = true; }
        else if (cls == BIDI_ET && next_is_en) { levels[bi] = BIDI_EN | (raw & BIDI_ORIG_L1_RESET); }
        else { next_is_en = false; }
    }
    // W6-W7
    let prev_strong_w7: u8 = if (sos == BIDI_L) BIDI_L else BIDI_R;
    let si: usize = 0;
    while (si < n) : (si += 1) {
        const raw = levels[si];
        const cls = raw & BIDI_CLASS_MASK;
        if (cls == BIDI_ES || cls == BIDI_ET || cls == BIDI_CS) { levels[si] = BIDI_ON | (raw & BIDI_ORIG_L1_RESET); }
        else if (cls == BIDI_L || cls == BIDI_R) { prev_strong_w7 = cls; }
        else if (cls == BIDI_EN && prev_strong_w7 == BIDI_L) { levels[si] = BIDI_L | (raw & BIDI_ORIG_L1_RESET); }
    }
    // N1-N2
    let prev_dir: u8 = sos;
    let ni: usize = 0;
    while (ni < n) {
        const cls = levels[ni] & BIDI_CLASS_MASK;
        if (cls == BIDI_L) { prev_dir = BIDI_L; ni += 1; }
        else if (cls == BIDI_R || cls == BIDI_EN || cls == BIDI_AN) { prev_dir = BIDI_R; ni += 1; }
        else {
            let nj = ni + 1;
            while (nj < n) : (nj += 1) {
                const nc = levels[nj] & BIDI_CLASS_MASK;
                if (nc == BIDI_L || nc == BIDI_R || nc == BIDI_EN || nc == BIDI_AN) break;
            }
            const next_dir: u8 = if (nj < n) (if ((levels[nj] & BIDI_CLASS_MASK) == BIDI_L) BIDI_L else BIDI_R) else eos;
            const resolved: u8 = if (prev_dir == next_dir) prev_dir else sos;
            let nk = ni;
            while (nk < nj) : (nk += 1) {
                if ((levels[nk] & BIDI_CLASS_MASK) != BIDI_BN) {
                    levels[nk] = resolved | (levels[nk] & BIDI_ORIG_L1_RESET);
                }
            }
            ni = nj;
        }
    }
    // L1 + I1-I2
    let l1_start = n;
    while (l1_start > 0 && (levels[l1_start - 1] & BIDI_ORIG_L1_RESET) != 0) { l1_start -= 1; }
    let prev_level: u8 = para_level;
    let ki: usize = 0;
    while (ki < l1_start) : (ki += 1) {
        const cls = levels[ki] & BIDI_CLASS_MASK;
        const lvl: u8 = if (cls == BIDI_BN) prev_level
            else if (!base_rtl) (if (cls == BIDI_R) 1 else if (cls == BIDI_AN || cls == BIDI_EN) 2 else 0)
            else (if (cls == BIDI_L || cls == BIDI_EN || cls == BIDI_AN) 2 else 1);
        levels[ki] = lvl;
        prev_level = lvl;
    }
    while (ki < n) : (ki += 1) { levels[ki] = para_level; }
}

fn reverseRuns(runs: []BidiRun, lo: usize, hi: usize) {
    if (hi <= lo || hi - lo <= 1 || hi > runs.len) return;
    let a = lo;
    let b = hi - 1;
    while (a < b) { const tmp = runs[a]; runs[a] = runs[b]; runs[b] = tmp; a += 1; b -= 1; }
}

pub fn bidiReorderRunsInPlace(runs: []BidiRun) {
    const n = runs.len;
    if (n <= 1) return;
    let max_level: u8 = 0;
    let min_odd: u8 = 0xFF;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (runs[i].level > max_level) max_level = runs[i].level;
        if ((runs[i].level & 1) != 0 && runs[i].level < min_odd) min_odd = runs[i].level;
    }
    if (min_odd > max_level) return;
    let lvl = max_level;
    while (lvl >= min_odd) {
        let ri: usize = 0;
        while (ri < n) {
            if (runs[ri].level >= lvl) {
                let rj = ri + 1;
                while (rj < n && runs[rj].level >= lvl) { rj += 1; }
                reverseRuns(runs, ri, rj);
                ri = rj;
            } else { ri += 1; }
        }
        if (lvl == 0) break;
        lvl -= 1;
    }
}

pub fn bidiCoalesceAndReorder(levels: []const u8, runs: *ManagedVec<BidiRun>): void ! RaiiColError {
    runs.clearRetainingCapacity();
    let i: usize = 0;
    while (i < levels.len) {
        const lvl = levels[i];
        let j = i + 1;
        while (j < levels.len && levels[j] == lvl) { j += 1; }
        runs.push(BidiRun{ start: i, len: j - i, level: lvl })?;
        i = j;
    }
    bidiReorderRunsInPlace(runs.asMutSlice());
}

pub type SpanWidthFn = fn (user_data: usize, text: []const u8, lo: usize, hi: usize): f32;
pub type NativeFieldOffsetsFn = fn (user_data: usize, host: u64, text: []const u8, size_pt: f32, face: u64, bytes: []const usize, out: []f32): usize;

struct DecodedPos { cp: u32 = 0, next: usize = 0 }
fn bidiDecode(text: []const u8, len: usize, pos: usize): DecodedPos {
    const sc = utf8Scalar(text, pos, len);
    return DecodedPos{ cp: sc.codepoint, next: if (sc.step > 0) (pos + sc.step) else if (pos > len) pos else len };
}

fn bidiIntervalPacked(text: []const u8, lo: usize, hi: usize): u8 {
    let cl = BidiCluster.init();
    let pos = lo;
    while (pos < hi) { const d = bidiDecode(text, hi, pos); cl.push(d.cp); pos = d.next; }
    return cl.finish();
}

fn bidiMeasure(text: []const u8, lo: usize, hi: usize, width_fn: SpanWidthFn, user_data: usize): f32 {
    if (hi <= lo) return 0.0;
    const w = width_fn(user_data, text, lo, hi);
    return if (std.math.isFinite(w) && w > 0.0) w else 0.0;
}

fn bidiLayout(alloc: std.mem.Allocator, text: []const u8, bytes: []const usize, base: u8, out: *ManagedVec<f32>, width_fn: SpanWidthFn, user_data: usize): f32 ! RaiiColError {
    const n = bytes.len - 1;
    let lvl = ManagedVec<u8>.init(alloc);
    defer lvl.~init();
    lvl.reserve(n)?;
    let i: usize = 0;
    while (i < n) : (i += 1) { lvl.appendAssumeCapacity(bidiIntervalPacked(text, bytes[i], bytes[i + 1])); }
    bidiResolveImplicitInPlace(lvl.asMutSlice(), base == 1);

    let vis_runs = ManagedVec<BidiRun>.init(alloc);
    defer vis_runs.~init();
    bidiCoalesceAndReorder(lvl.asSlice(), *vis_runs)?;

    let pen: f32 = 0.0;
    let vi: usize = 0;
    while (vi < vis_runs.len) : (vi += 1) {
        const vr = vis_runs.buf[vi];
        const lo = vr.start;
        const hi = vr.start + vr.len;
        const rtl = vr.isRtl();
        let rw: f32 = 0.0;
        if (hi - lo == 1) {
            rw = bidiMeasure(text, bytes[lo], bytes[hi], width_fn, user_data);
        } else {
            let run_base: f32 = 0.0;
            let cstart = lo;
            let k = lo + 1;
            while (k <= hi) : (k += 1) {
                if (k - 1 > cstart && bytes[k] - bytes[cstart] > BIDI_CHUNK) { cstart = k - 1; run_base = out.buf[cstart]; }
                const w = run_base + bidiMeasure(text, bytes[cstart], bytes[k], width_fn, user_data);
                if (k < hi) { out.buf[k] = w; } else { rw = w; }
            }
            let rk = lo + 1;
            while (rk < hi) : (rk += 1) {
                if (rtl) {
                    const local = if (out.buf[rk] > rw) rw else out.buf[rk];
                    out.buf[rk] = pen + (rw - local);
                } else { out.buf[rk] = pen + out.buf[rk]; }
            }
        }
        if (lo > 0 && vr.level < lvl.buf[lo - 1]) out.buf[lo] = if (rtl) (pen + rw) else pen;
        if (hi < n && vr.level < lvl.buf[hi]) out.buf[hi] = if (rtl) pen else (pen + rw);
        pen += rw;
    }
    out.buf[0] = if (base == 1) pen else 0.0;
    out.buf[n] = if (base == 1) 0.0 else pen;
    return pen;
}

/// Maps grapheme byte stops `bytes` to visual x offsets in `out`; returns `bytes.len` or 0 on error.
pub fn bidiOffsets(alloc: std.mem.Allocator, text: []const u8, bytes: []const usize, out: *ManagedVec<f32>, width_fn: SpanWidthFn, user_data: usize): usize ! RaiiColError {
    out.clearRetainingCapacity();
    const len = text.len;
    const count = bytes.len;
    if (len == 0 || len > BIDI_MAX_TEXT || count == 0 || bytes[0] != 0) return 0;
    let ci: usize = 1;
    while (ci < count) : (ci += 1) { if (bytes[ci] <= bytes[ci - 1] || bytes[ci] > len) return 0; }
    out.reserve(count)?;
    let zi: usize = 0;
    while (zi < count) : (zi += 1) { out.appendAssumeCapacity(0.0); }

    const scan_len = if (count > 1) bytes[count - 1] else len;
    let has_rtl = false;
    let first_strong: u8 = 0;
    let pos: usize = 0;
    while (pos < scan_len) {
        const d = bidiDecode(text, scan_len, pos);
        const c = bidiClass(d.cp);
        if (c == BIDI_R || c == BIDI_AL) { has_rtl = true; if (first_strong == 0) first_strong = 2; }
        else if (c == BIDI_AN) { has_rtl = true; }
        else if (c == BIDI_L && first_strong == 0) { first_strong = 1; }
        pos = d.next;
    }
    if (count == 1) {
        const w = bidiMeasure(text, 0, len, width_fn, user_data);
        if (!(w > 0.0)) return 0;
        out.buf[0] = if (first_strong == 2) w else 0.0;
        return 1;
    }
    if (!has_rtl) {
        let start: usize = 0;
        let i: usize = 1;
        while (i < count) : (i += 1) {
            if (i - 1 > start && bytes[i] - bytes[start] > BIDI_CHUNK) start = i - 1;
            out.buf[i] = out.buf[start] + bidiMeasure(text, bytes[start], bytes[i], width_fn, user_data);
        }
        const last = out.buf[count - 1];
        return if (std.math.isFinite(last) && last > 0.0) count else 0;
    }
    const total = bidiLayout(alloc, text, bytes, if (first_strong == 2) 1 else 0, out, width_fn, user_data)?;
    return if (std.math.isFinite(total) && total > 0.0) count else 0;
}

pub fn hostFieldOffsets(
    alloc: std.mem.Allocator, host: u64, text: []const u8, size_pt: f32, face: u64,
    bytes: []const usize, out: *ManagedVec<f32>, native_fn: NativeFieldOffsetsFn?,
    width_fn: SpanWidthFn?, user_data: usize,
): usize ! RaiiColError {
    out.clearRetainingCapacity();
    const count = bytes.len;
    if (host == 0 || count == 0 || text.len == 0 || !std.math.isFinite(size_pt) || !(size_pt > 0.0)) return 0;
    if (nfn := native_fn) {
        out.reserve(count)?;
        let i: usize = 0;
        while (i < count) : (i += 1) { out.appendAssumeCapacity(0.0); }
        if (nfn(user_data, host, text, size_pt, face, bytes, out.asMutSlice()) == count) return count;
        out.clearRetainingCapacity();
    }
    if (wfn := width_fn) return bidiOffsets(alloc, text, bytes, out, wfn, user_data);
    return 0;
}
