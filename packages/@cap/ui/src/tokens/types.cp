// Origin: Ported from _ref/blood/pkg/ui/tokens/{area,cell_bits,keys,kitty,measure,pt64,text}.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Design-token primitives: whole-cell `Area`, packed 16-byte terminal `cell_bits` & `PackedColor`,
// shared Kitty `KEY_*`/`MOD_*` & 297-entry diacritic placeholder table, `Pt64` (re-exported from
// `slab/fenwick.cp`), thin UAX #9 BiDi bridge over `field/offsets.cp` (zero duplicated tables),
// and SIMD-accelerated Unicode grapheme width, line-wrapping, and truncation reusing `cap:unicode`.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { Rgba } from "cap:color";
import {
    GraphemeIterator, codepointWidth, countCodepoints, decodeUtf8Lossy, encodeUtf8, isWhitespace,
} from "cap:unicode";
import { PT64_SCALE, Pt64 } from "../slab/fenwick.cp";
import {
    BIDI_AL, BIDI_AN, BIDI_BN, BIDI_CLASS_MASK, BIDI_CS, BIDI_EN, BIDI_ES, BIDI_ET, BIDI_L,
    BIDI_NSM, BIDI_ON, BIDI_ORIG_L1_RESET, BIDI_R, BIDI_WS, BidiCluster, BidiRun, bidiClass,
    bidiCoalesceAndReorder, bidiIsIsolateFormatter, bidiPackClass, bidiReorderRunsInPlace,
    bidiResolveImplicitInPlace,
} from "../field/offsets.cp";

export {
    Pt64, PT64_SCALE,
    BIDI_L, BIDI_R, BIDI_AL, BIDI_EN, BIDI_AN, BIDI_ES, BIDI_ET, BIDI_CS, BIDI_NSM, BIDI_WS,
    BIDI_ON, BIDI_BN, BIDI_CLASS_MASK, BIDI_ORIG_L1_RESET,
    BidiCluster, BidiRun, bidiClass, bidiPackClass, bidiIsIsolateFormatter,
    bidiResolveImplicitInPlace, bidiReorderRunsInPlace, bidiCoalesceAndReorder,
};

// ============================================================================
// Whole-Cell Rectangle (`Area` from area.blood)
// ============================================================================

pub struct AreaPair {
    first: Area = Area{},
    rest: Area = Area{},
}

/// Whole-cell integer rectangle (`x..x + w`, `y..y + h`) with origin at top-left.
pub struct Area {
    x: u16 = 0,
    y: u16 = 0,
    w: u16 = 0,
    h: u16 = 0,

    static fn zero(): Area { return Area{ x: 0, y: 0, w: 0, h: 0 }; }
    static fn init(x: u16, y: u16, w: u16, h: u16): Area { return Area{ x: x, y: y, w: w, h: h }; }
    fn eql(other: Area): bool { return _.x == other.x && _.y == other.y && _.w == other.w && _.h == other.h; }
    fn isEmpty(): bool { return _.w == 0 || _.h == 0; }
    fn right(): u64 { return (_.x as u64) + (_.w as u64); }
    fn bottom(): u64 { return (_.y as u64) + (_.h as u64); }

    fn contains(col: u64, row: u64): bool {
        return col >= (_.x as u64) && row >= (_.y as u64) && col < _.right() && row < _.bottom();
    }

    fn inset(px: u16, py: u16): Area {
        const dx: u64 = (px as u64) * 2;
        const dy: u64 = (py as u64) * 2;
        const raw_nx: u64 = (_.x as u64) + (px as u64);
        const raw_ny: u64 = (_.y as u64) + (py as u64);
        const nw: u64 = if (raw_nx <= 65535 && (_.w as u64) > dx) ((_.w as u64) - dx) else 0;
        const nh: u64 = if (raw_ny <= 65535 && (_.h as u64) > dy) ((_.h as u64) - dy) else 0;
        const nx: u64 = if (raw_nx < 65535) raw_nx else 65535;
        const ny: u64 = if (raw_ny < 65535) raw_ny else 65535;
        return Area{ x: nx as u16, y: ny as u16, w: nw as u16, h: nh as u16 };
    }

    fn intersect(other: Area): Area {
        const x0: u64 = if ((_.x as u64) > (other.x as u64)) (_.x as u64) else (other.x as u64);
        const y0: u64 = if ((_.y as u64) > (other.y as u64)) (_.y as u64) else (other.y as u64);
        const ar = _.right(); const br = other.right();
        const ab = _.bottom(); const bb = other.bottom();
        const x1: u64 = if (ar < br) ar else br;
        const y1: u64 = if (ab < bb) ab else bb;
        if (x1 <= x0 || y1 <= y0) return Area.zero();
        return Area{ x: x0 as u16, y: y0 as u16, w: (x1 - x0) as u16, h: (y1 - y0) as u16 };
    }

    fn splitLeft(left_w: u16, gap: u16): AreaPair {
        const aw: u64 = _.w as u64;
        const lw: u64 = if (aw < (left_w as u64)) aw else (left_w as u64);
        const skip_raw: u64 = lw + (gap as u64);
        const skip: u64 = if (aw < skip_raw) aw else skip_raw;
        const raw_rx: u64 = (_.x as u64) + skip;
        const rx: u64 = if (raw_rx < 65535) raw_rx else 65535;
        const rw: u64 = if (raw_rx <= 65535) (aw - skip) else 0;
        return AreaPair{
            first: Area{ x: _.x, y: _.y, w: lw as u16, h: _.h },
            rest: Area{ x: rx as u16, y: _.y, w: rw as u16, h: _.h },
        };
    }

    fn splitTop(top_h: u16, gap: u16): AreaPair {
        const ah: u64 = _.h as u64;
        const th: u64 = if (ah < (top_h as u64)) ah else (top_h as u64);
        const skip_raw: u64 = th + (gap as u64);
        const skip: u64 = if (ah < skip_raw) ah else skip_raw;
        const raw_ry: u64 = (_.y as u64) + skip;
        const ry: u64 = if (raw_ry < 65535) raw_ry else 65535;
        const rh: u64 = if (raw_ry <= 65535) (ah - skip) else 0;
        return AreaPair{
            first: Area{ x: _.x, y: _.y, w: _.w, h: th as u16 },
            rest: Area{ x: _.x, y: ry as u16, w: _.w, h: rh as u16 },
        };
    }
}

// ============================================================================
// Packed Cell Bits, SGR Attributes & PackedColor (from cell_bits.blood)
// ============================================================================

pub const CELL_GLYPH_MASK: u64 = 0xFFFF_FFFF;
pub const CELL_POOLED: u32 = 0x8000_0000;
pub const CELL_ATTR_SHIFT: u64 = 32;
pub const CELL_ATTR_MASK: u64 = 0xFFFF_0000_0000;
pub const CELL_WIDTH_SHIFT: u64 = 48;
pub const CELL_WIDTH_MASK: u64 = 3;
pub const CELL_FLAGS_SHIFT: u64 = 50;
pub const CELL_BLANK: u64 = 0x0001_0000_0000_0020;

pub const COLOR_TAG_DEFAULT: u32 = 0;
pub const COLOR_TAG_ANSI: u32 = 1;
pub const COLOR_TAG_PALETTE: u32 = 2;
pub const COLOR_TAG_RGB: u32 = 3;

pub const ATTR_BOLD: u16 = 1;
pub const ATTR_DIM: u16 = 2;
pub const ATTR_ITALIC: u16 = 4;
pub const ATTR_UNDERLINE: u16 = 8;
pub const ATTR_BLINK: u16 = 16;
pub const ATTR_REVERSE: u16 = 32;
pub const ATTR_HIDDEN: u16 = 64;
pub const ATTR_STRIKE: u16 = 128;
pub const ATTR_UNDERCURL: u16 = 256;
pub const ATTR_OVERLINE: u16 = 512;

@inline
pub fn cellA(glyph_val: u64, attr_bits: u64, width: u64): u64 {
    return (glyph_val & CELL_GLYPH_MASK) | (attr_bits & CELL_ATTR_MASK) | ((width & CELL_WIDTH_MASK) << CELL_WIDTH_SHIFT);
}

/// Terminal color packed into a 32-bit lane (high byte = `COLOR_TAG_*`, low 24 bits = index/RGB).
pub struct PackedColor {
    raw: u32 = 0,

    static fn defaultColor(): PackedColor { return PackedColor{ raw: 0 }; }
    static fn fromRaw(raw: u32): PackedColor { return PackedColor{ raw: raw }; }
    static fn rgb(r: u8, g: u8, b: u8): PackedColor {
        return PackedColor{ raw: (COLOR_TAG_RGB << 24) | ((r as u32) << 16) | ((g as u32) << 8) | (b as u32) };
    }
    static fn hex(rgb24: u32): PackedColor {
        return PackedColor{ raw: (COLOR_TAG_RGB << 24) | (rgb24 & 0x00FF_FFFF) };
    }
    static fn ansi(idx: u8): PackedColor {
        return PackedColor{ raw: (COLOR_TAG_ANSI << 24) | ((idx & 0x0F) as u32) };
    }
    static fn palette(idx: u8): PackedColor {
        return PackedColor{ raw: (COLOR_TAG_PALETTE << 24) | (idx as u32) };
    }
    static fn indexed(idx: u8): PackedColor {
        const color_tag: u32 = if (idx < 16) COLOR_TAG_ANSI else COLOR_TAG_PALETTE;
        return PackedColor{ raw: (color_tag << 24) | (idx as u32) };
    }

    fn rawVal(): u32 { return _.raw; }
    fn tag(): u32 { return _.raw >> 24; }
    fn isDefault(): bool { return _.raw == 0; }
    fn eql(other: PackedColor): bool { return _.raw == other.raw; }

    fn toRgba(): Rgba? {
        if (_.tag() != COLOR_TAG_RGB) return null;
        return Rgba.rgb(((_.raw >> 16) & 0xFF) as u8, ((_.raw >> 8) & 0xFF) as u8, (_.raw & 0xFF) as u8);
    }

    /// Linearly blends `overlay` over `_` by `alpha` (`0..=255`) for RGB packed colors.
    fn tint(overlay: PackedColor, alpha: u8): PackedColor {
        if (alpha == 0) return _;
        if (alpha == 255) return overlay;
        const b0 = _.raw;
        const o0 = overlay.raw;
        if (_.tag() == COLOR_TAG_RGB && overlay.tag() == COLOR_TAG_RGB) {
            const a: u32 = alpha as u32;
            const inv: u32 = 255 - a;
            const r: u8 = ((((b0 >> 16) & 255) * inv + ((o0 >> 16) & 255) * a + 127) / 255) as u8;
            const g: u8 = ((((b0 >> 8) & 255) * inv + ((o0 >> 8) & 255) * a + 127) / 255) as u8;
            const b: u8 = (((b0 & 255) * inv + (o0 & 255) * a + 127) / 255) as u8;
            return PackedColor.rgb(r, g, b);
        }
        return if (alpha >= 128) overlay else _;
    }
}

// ============================================================================
// Shared Functional Key & Modifier Codes (from keys.blood)
// ============================================================================

pub const KEY_TAB: u32 = 9;
pub const KEY_ENTER: u32 = 13;
pub const KEY_ESCAPE: u32 = 27;
pub const KEY_BACKSPACE: u32 = 127;
pub const KEY_INSERT: u32 = 57348;
pub const KEY_DELETE: u32 = 57349;
pub const KEY_LEFT: u32 = 57350;
pub const KEY_RIGHT: u32 = 57351;
pub const KEY_UP: u32 = 57352;
pub const KEY_DOWN: u32 = 57353;
pub const KEY_PAGE_UP: u32 = 57354;
pub const KEY_PAGE_DOWN: u32 = 57355;
pub const KEY_HOME: u32 = 57356;
pub const KEY_END: u32 = 57357;
pub const KEY_MENU: u32 = 57363;
pub const KEY_F1: u32 = 57364;
pub const KEY_KP_BEGIN: u32 = 57427;

pub const MOD_SHIFT: u8 = 1;
pub const MOD_ALT: u8 = 2;
pub const MOD_CTRL: u8 = 4;
pub const MOD_SUPER: u8 = 8;
pub const MOD_HYPER: u8 = 16;
pub const MOD_META: u8 = 32;
pub const MOD_CAPS_LOCK: u8 = 64;
pub const MOD_NUM_LOCK: u8 = 128;

// ============================================================================
// Kitty Graphics Protocol Placeholder & 297 Diacritics (from kitty.blood)
// ============================================================================

pub const KITTY_PLACEHOLDER: u32 = 0x10EEEE;
pub const KITTY_DIACRITIC_COUNT: usize = 297;

const KITTY_DIACRITICS: [297]u32 = [
    0x0305, 0x030D, 0x030E, 0x0310, 0x0312, 0x033D, 0x033E, 0x033F,
    0x0346, 0x034A, 0x034B, 0x034C, 0x0350, 0x0351, 0x0352, 0x0357,
    0x035B, 0x0363, 0x0364, 0x0365, 0x0366, 0x0367, 0x0368, 0x0369,
    0x036A, 0x036B, 0x036C, 0x036D, 0x036E, 0x036F, 0x0483, 0x0484,
    0x0485, 0x0486, 0x0487, 0x0592, 0x0593, 0x0594, 0x0595, 0x0597,
    0x0598, 0x0599, 0x059C, 0x059D, 0x059E, 0x059F, 0x05A0, 0x05A1,
    0x05A8, 0x05A9, 0x05AB, 0x05AC, 0x05AF, 0x05C4, 0x0610, 0x0611,
    0x0612, 0x0613, 0x0614, 0x0615, 0x0616, 0x0617, 0x0657, 0x0658,
    0x0659, 0x065A, 0x065B, 0x065D, 0x065E, 0x06D6, 0x06D7, 0x06D8,
    0x06D9, 0x06DA, 0x06DB, 0x06DC, 0x06DF, 0x06E0, 0x06E1, 0x06E2,
    0x06E4, 0x06E7, 0x06E8, 0x06EB, 0x06EC, 0x0730, 0x0732, 0x0733,
    0x0735, 0x0736, 0x073A, 0x073D, 0x073F, 0x0740, 0x0741, 0x0743,
    0x0745, 0x0747, 0x0749, 0x074A, 0x07EB, 0x07EC, 0x07ED, 0x07EE,
    0x07EF, 0x07F0, 0x07F1, 0x07F3, 0x0816, 0x0817, 0x0818, 0x0819,
    0x081B, 0x081C, 0x081D, 0x081E, 0x081F, 0x0820, 0x0821, 0x0822,
    0x0823, 0x0825, 0x0826, 0x0827, 0x0829, 0x082A, 0x082B, 0x082C,
    0x082D, 0x0951, 0x0953, 0x0954, 0x0F82, 0x0F83, 0x0F86, 0x0F87,
    0x135D, 0x135E, 0x135F, 0x17DD, 0x193A, 0x1A17, 0x1A75, 0x1A76,
    0x1A77, 0x1A78, 0x1A79, 0x1A7A, 0x1A7B, 0x1A7C, 0x1B6B, 0x1B6D,
    0x1B6E, 0x1B6F, 0x1B70, 0x1B71, 0x1B72, 0x1B73, 0x1CD0, 0x1CD1,
    0x1CD2, 0x1CDA, 0x1CDB, 0x1CE0, 0x1DC0, 0x1DC1, 0x1DC3, 0x1DC4,
    0x1DC5, 0x1DC6, 0x1DC7, 0x1DC8, 0x1DC9, 0x1DCB, 0x1DCC, 0x1DD1,
    0x1DD2, 0x1DD3, 0x1DD4, 0x1DD5, 0x1DD6, 0x1DD7, 0x1DD8, 0x1DD9,
    0x1DDA, 0x1DDB, 0x1DDC, 0x1DDD, 0x1DDE, 0x1DDF, 0x1DE0, 0x1DE1,
    0x1DE2, 0x1DE3, 0x1DE4, 0x1DE5, 0x1DE6, 0x1DFE, 0x20D0, 0x20D1,
    0x20D4, 0x20D5, 0x20D6, 0x20D7, 0x20DB, 0x20DC, 0x20E1, 0x20E7,
    0x20E9, 0x20F0, 0x2CEF, 0x2CF0, 0x2CF1, 0x2DE0, 0x2DE1, 0x2DE2,
    0x2DE3, 0x2DE4, 0x2DE5, 0x2DE6, 0x2DE7, 0x2DE8, 0x2DE9, 0x2DEA,
    0x2DEB, 0x2DEC, 0x2DED, 0x2DEE, 0x2DEF, 0x2DF0, 0x2DF1, 0x2DF2,
    0x2DF3, 0x2DF4, 0x2DF5, 0x2DF6, 0x2DF7, 0x2DF8, 0x2DF9, 0x2DFA,
    0x2DFB, 0x2DFC, 0x2DFD, 0x2DFE, 0x2DFF, 0xA66F, 0xA67C, 0xA67D,
    0xA6F0, 0xA6F1, 0xA8E0, 0xA8E1, 0xA8E2, 0xA8E3, 0xA8E4, 0xA8E5,
    0xA8E6, 0xA8E7, 0xA8E8, 0xA8E9, 0xA8EA, 0xA8EB, 0xA8EC, 0xA8ED,
    0xA8EE, 0xA8EF, 0xA8F0, 0xA8F1, 0xAAB0, 0xAAB2, 0xAAB3, 0xAAB7,
    0xAAB8, 0xAABE, 0xAABF, 0xAAC1, 0xFE20, 0xFE21, 0xFE22, 0xFE23,
    0xFE24, 0xFE25, 0xFE26, 0x10A0F, 0x10A38, 0x1D185, 0x1D186, 0x1D187,
    0x1D188, 0x1D189, 0x1D1AA, 0x1D1AB, 0x1D1AC, 0x1D1AD, 0x1D242, 0x1D243,
    0x1D244,
];

/// Binary-searches the 297 Kitty placeholder diacritics (`0..=296`), or returns `null`.
pub fn kittyDiacriticIndex(cp: u32): u16? {
    if (cp < KITTY_DIACRITICS[0] || cp > KITTY_DIACRITICS[KITTY_DIACRITIC_COUNT - 1]) return null;
    let lo: usize = 0;
    let hi: usize = KITTY_DIACRITIC_COUNT;
    while (lo < hi) {
        const mid = lo + ((hi - lo) >> 1);
        const cur = KITTY_DIACRITICS[mid];
        if (cur == cp) return mid as u16;
        if (cur < cp) lo = mid + 1 else hi = mid;
    }
    return null;
}

// ============================================================================
// Thin UAX #9 BiDi Extensions (Reusing `../field/offsets.cp`, Zero Duplicated Tables)
// ============================================================================

pub const BIDI_NONE: u8 = 0xFF;

fn isStrongBidi(cls: u8): bool { return cls == BIDI_L || cls == BIDI_R || cls == BIDI_AL; }

/// Resolves UAX #9 implicit embedding levels (`W1`–`W7`, `N1`–`N2`, `I1`–`I2`, `L1`) in place
/// starting from an incoming strong direction `prev_strong_in` carried across soft wraps,
/// returning the final strong class seen on this line.
pub fn bidiResolveImplicitFrom(levels: []u8, base_rtl: bool, prev_strong_in: u8): u8 {
    const n = levels.len;
    if (n == 0) return prev_strong_in;
    const sos: u8 = if (base_rtl) BIDI_R else BIDI_L;
    let last_strong: u8 = prev_strong_in;
    // Track final strong class before in-place resolution rewrites `BIDI_AL` -> `BIDI_R`.
    let scan_i: usize = 0;
    while (scan_i < n) : (scan_i += 1) {
        const raw_cls = levels[scan_i] & BIDI_CLASS_MASK;
        if (isStrongBidi(raw_cls)) last_strong = raw_cls;
    }
    // If soft-wrapped line inherits `BIDI_AL`, pre-convert leading `BIDI_EN` before first strong to `BIDI_AN`.
    if (prev_strong_in == BIDI_AL) {
        let wi: usize = 0;
        while (wi < n) : (wi += 1) {
            const raw_cls = levels[wi] & BIDI_CLASS_MASK;
            if (isStrongBidi(raw_cls)) break;
            if (raw_cls == BIDI_EN) levels[wi] = BIDI_AN | (levels[wi] & BIDI_ORIG_L1_RESET);
        }
    }
    // Delegate core W1-W7, N1-N2, I1-I2, L1 to `../field/offsets.cp` (zero duplicated tables).
    bidiResolveImplicitInPlace(levels, base_rtl);
    if (prev_strong_in == BIDI_L && !base_rtl) {
        // Already sos == BIDI_L.
    }
    * = sos;
    return last_strong;
}

/// Detects paragraph base direction (UAX #9 P2/P3) from UTF-8 bytes using `bidiClass`.
pub fn detectBidiRtl(text: []const u8): bool {
    let pos: usize = 0;
    while (pos < text.len) {
        const b = text[pos];
        if (b < 0x80) {
            if ((b >= 65 && b <= 90) || (b >= 97 && b <= 122)) return false;
            pos += 1;
        } else {
            const step = decodeUtf8Lossy(text, pos);
            const bc = bidiClass(step.codepoint);
            if (bc == BIDI_R || bc == BIDI_AL) return true;
            if (bc == BIDI_L) return false;
            pos += if (step.len > 0) (step.len as usize) else 1;
        }
    }
    return false;
}

/// Reverses `items[lo..hi]` in place.
pub fn reverseSlice(items: auto, lo: usize, hi: usize) {
    if (hi <= lo || hi - lo <= 1 || hi > items.len) return;
    let a = lo;
    let b = hi - 1;
    while (a < b) {
        const tmp = items[a];
        items[a] = items[b];
        items[b] = tmp;
        a += 1;
        b -= 1;
    }
}

/// Reorders `items[base..base + levels.len]` in place per UAX #9 `L2` using parallel `levels`.
pub fn bidiReorderByLevels(items: auto, base: usize, levels: []u8) {
    const n = levels.len;
    if (n <= 1 || base > items.len || n > items.len - base) return;
    let max_level: u8 = 0;
    let min_odd: u8 = 0xFF;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (levels[i] > max_level) max_level = levels[i];
        if ((levels[i] & 1) != 0 && levels[i] < min_odd) min_odd = levels[i];
    }
    if (min_odd > max_level) return;
    let lvl = max_level;
    while (lvl >= min_odd) {
        let ri: usize = 0;
        while (ri < n) {
            if (levels[ri] >= lvl) {
                let rj = ri + 1;
                while (rj < n && levels[rj] >= lvl) { rj += 1; }
                reverseSlice(items, base + ri, base + rj);
                reverseSlice(levels, ri, rj);
                ri = rj;
            } else {
                ri += 1;
            }
        }
        if (lvl == 0) break;
        lvl -= 1;
    }
}

// ============================================================================
// Unicode Grapheme Width, Wrapping & Truncation (from text.blood & measure.blood)
// ============================================================================

/// How terminal grapheme clusters map to cell columns (DEC mode 2027 / OpenTUI).
pub enum WidthMethod: u8 {
    Wcwidth = 0,
    Unicode = 1,
    NoZwj = 2,
    UnicodeWide = 3,
}

fn isDevanagariBase(c: u32): bool {
    return (c >= 0x0915 && c <= 0x0939) || (c >= 0x0958 && c <= 0x095F)
        || (c >= 0x0978 && c <= 0x097F) || c == 0x11B0A;
}

fn isDevanagariVirama(c: u32): bool { return c == 0x094D || c == 0x1CF5 || c == 0x1CF6; }

fn isConjunctLinker(c: u32): bool {
    if (c < 0x094D || c > 0x11F42) return false;
    return c == 0x094D || c == 0x09CD || c == 0x0ACD || c == 0x0B4D
        || c == 0x0C4D || c == 0x0D4D || c == 0x1039 || c == 0x17D2
        || c == 0x1A60 || c == 0x1B44 || c == 0x1BAB || c == 0x1CF5
        || c == 0x1CF6 || c == 0xA9C0 || c == 0xAAF6 || c == 0x10A3F
        || c == 0x11133 || c == 0x113D0 || c == 0x1193E || c == 0x11A3A
        || c == 0x11A47 || c == 0x11A99 || c == 0x11F42;
}

fn isFitzpatrick(c: u32): bool { return c >= 0x1F3FB && c <= 0x1F3FF; }
fn isHangulFiller(c: u32): bool { return c == 0x3164 || c == 0xFFA0; }
fn isHangulLead(c: u32): bool { return (c >= 0x1100 && c <= 0x115F) || (c >= 0xA960 && c <= 0xA97C); }

/// Whether `cp` is a control, line/paragraph separator, bidi formatter, or invisible format scalar.
pub fn isHiddenOrControl(cp: u32): bool {
    return cp <= 0x1F || cp == 0x7F || (cp >= 0x80 && cp <= 0x9F) || cp == 0x00AD
        || cp == 0x061C || cp == 0x180E || (cp >= 0x200B && cp <= 0x200F)
        || cp == 0x2028 || cp == 0x2029 || (cp >= 0x202A && cp <= 0x202E)
        || (cp >= 0x2060 && cp <= 0x2064) || bidiIsIsolateFormatter(cp)
        || (cp >= 0x206A && cp <= 0x206F) || cp == 0xFEFF
        || (cp >= 0xFFF9 && cp <= 0xFFFB) || (cp >= 0xE0000 && cp <= 0xE007F);
}

/// Standalone code-point terminal cell width delegating to `cap:unicode.codepointWidth`.
pub fn scalarWidth(c: u32): u64 {
    if (c >= 32 && c < 127) return 1;
    if (isHangulFiller(c)) return 0;
    if (c == 0x1160 || (c >= 0x1F1E6 && c <= 0x1F1FF)) return 1;
    return codepointWidth(c) as u64;
}

/// Finds the end byte offset of the first UAX #29 grapheme cluster in `s[at..lim]` using `cap:unicode`.
pub fn clusterEndBounded(s: []const u8, at: usize, lim_raw: usize): usize {
    const lim = if (lim_raw > s.len) s.len else lim_raw;
    if (at >= lim) return lim;
    let it = GraphemeIterator.init(s[at..lim]);
    if (sp := it.nextSpan()) return at + sp.end;
    return lim;
}

@inline fn isUtf8Cont(b: u8): bool { return (b & 0xC0) == 0x80; }

/// Fast-path byte length (`2` or `3`) for width-1 non-joining Unicode scalars (Latin-1/Box/Braille/etc.).
fn uiPlainW1Len(s: []const u8, i: usize, lim: usize): usize {
    const end = if (lim > s.len) s.len else lim;
    if (i >= end) return 0;
    const b0 = s[i];
    if (b0 == 0xE2) {
        if (end - i >= 3) {
            const b1 = s[i + 1]; const b2 = s[i + 2];
            if (((b1 == 0x94 || b1 == 0x95 || (b1 >= 0xA0 && b1 <= 0xA3)) && isUtf8Cont(b2))
                || (b1 == 0x96 && b2 >= 0x80 && b2 <= 0x9F)
                || (b1 == 0x80 && ((b2 >= 0x90 && b2 <= 0xA7) || b2 == 0xB9 || b2 == 0xBA))
                || (b1 == 0x8B && b2 == 0xAF)
                || (b1 == 0x9C && (b2 == 0x93 || b2 == 0x97))) return 3;
        }
        return 0;
    }
    if (b0 >= 0xC3 && b0 <= 0xD1) {
        if ((b0 <= 0xCB || b0 >= 0xCE) && end - i >= 2 && isUtf8Cont(s[i + 1])) return 2;
        return 0;
    }
    if (b0 == 0xC2) {
        if (end - i >= 2) {
            const b1 = s[i + 1];
            if (b1 >= 0xA0 && b1 <= 0xBF && b1 != 0xA9 && b1 != 0xAD && b1 != 0xAE) return 2;
        }
        return 0;
    }
    return 0;
}

@inline fn uiEndsPlainCluster(s: []const u8, next: usize, lim: usize): bool {
    return next >= lim || s[next] < 128 || uiPlainW1Len(s, next, lim) != 0;
}

@inline fn uiPlainNonspaceLen(s: []const u8, i: usize, limit: usize, b: u8): usize {
    if (b > 32 && b < 127) return if (uiEndsPlainCluster(s, i + 1, limit)) 1 else 0;
    if (b >= 128) {
        const n = uiPlainW1Len(s, i, limit);
        return if (n != 0 && uiEndsPlainCluster(s, i + n, limit)) n else 0;
    }
    return 0;
}

/// SIMD 32-byte printable ASCII (`0x20..0x7F`) scanner.
fn uiAsciiRunEnd(bs: []const u8, i: usize, lim: usize): usize {
    const end = if (lim > bs.len) bs.len else lim;
    if (i >= end) return end;
    let j = i;
    const vlo: @Vector(32, u8) = @splat(0x20);
    const vhi: @Vector(32, u8) = @splat(0x7F);
    const vtrue: @Vector(32, bool) = @splat(true);
    while (j + 32 <= end) {
        const chunk: @Vector(32, u8) = bs[j..][0..32].*;
        const bad_lo = chunk < vlo;
        const bad_hi = chunk >= vhi;
        const bad_vec = @select(bool, bad_lo, vtrue, bad_hi);
        const mask: u32 = @bitCast(bad_vec);
        if (mask != 0) return j + (@ctz(mask) as usize);
        j += 32;
    }
    while (j < end) : (j += 1) {
        const b = bs[j];
        if (b < 0x20 || b >= 0x7F) break;
    }
    return j;
}

fn clusterWidthJoined(s: []const u8, at: usize, end_raw: usize, is_wide_mode: bool): u64 {
    const end = if (end_raw > s.len) s.len else end_raw;
    if (at >= end) return 0;
    const d0 = decodeUtf8Lossy(s[0..end], at);
    const step0: usize = if (d0.len > 0) (d0.len as usize) else 1;
    const c0 = d0.codepoint;
    const w0 = scalarWidth(c0);
    if (at + step0 >= end) return w0;
    let w: u64 = w0;
    let has_w = w0 > 0;
    let is_ri0 = c0 >= 0x1F1E6 && c0 <= 0x1F1FF;
    const is_hangul_l = isHangulLead(c0);
    let has_linker = isConjunctLinker(c0);
    let has_dev_linker = isDevanagariVirama(c0);
    let should_widen = false;
    let i = at + step0;
    while (i < end) {
        const d = decodeUtf8Lossy(s[0..end], i);
        const step: usize = if (d.len > 0) (d.len as usize) else 1;
        const c = d.codepoint;
        const cw = scalarWidth(c);
        if (is_wide_mode && cw > 0 && !isFitzpatrick(c) && !(has_linker && c == 0x0930) && !(is_hangul_l && c == 0x1160)) {
            should_widen = true;
        }
        if (c == 0x200D) {
            // ZWJ continuation.
        } else if (c == 0xFE0F) {
            if (has_w && w == 1) w = 2;
        } else if (c == 0xFE0E) {
            // Text presentation selector.
        } else if (isConjunctLinker(c)) {
            has_linker = true; has_dev_linker = isDevanagariVirama(c);
            if (!has_w && cw > 0) { w = cw; has_w = true; }
        } else if (is_ri0 && c >= 0x1F1E6 && c <= 0x1F1FF) {
            if (w < 2) w = 2;
            has_w = true; is_ri0 = false;
        } else if (!has_w && cw > 0) {
            w = cw; has_w = true;
            if (has_linker && isDevanagariBase(c)) { has_linker = false; has_dev_linker = false; }
        } else if (isFitzpatrick(c)) {
            if (!is_wide_mode && w == 2) w = 2;
        } else if (has_linker && isDevanagariBase(c) && cw > 0) {
            if (has_dev_linker && c != 0x0930) w += cw;
            has_linker = false; has_dev_linker = false;
        }
        i += step;
    }
    if (is_wide_mode && should_widen && w < 2) w = 2;
    return w;
}

/// Cell width of one grapheme cluster `s[at..end_raw]` under `method`.
pub fn clusterWidthWith(s: []const u8, at: usize, end_raw: usize, method: WidthMethod): u64 {
    const end = if (end_raw > s.len) s.len else end_raw;
    if (at >= end) return 0;
    const span = end - at;
    if (span == 1) { const b = s[at]; if (b >= 32 && b < 127) return 1; }
    else if (span <= 3 && uiPlainW1Len(s, at, end) == span) return 1;
    const d0 = decodeUtf8Lossy(s[0..end], at);
    const step0: usize = if (d0.len > 0) (d0.len as usize) else 1;
    const w0 = scalarWidth(d0.codepoint);
    if (at + step0 >= end) return w0;
    if (method == WidthMethod.Wcwidth) {
        let sum: u64 = w0;
        let i = at + step0;
        while (i < end) {
            const d = decodeUtf8Lossy(s[0..end], i);
            const step: usize = if (d.len > 0) (d.len as usize) else 1;
            sum += scalarWidth(d.codepoint);
            i += step;
        }
        return sum;
    }
    if (method == WidthMethod.NoZwj) {
        let sum: u64 = 0;
        let p = at;
        while (p < end) {
            let pe = p;
            while (pe < end) {
                const d = decodeUtf8Lossy(s[0..end], pe);
                const step: usize = if (d.len > 0) (d.len as usize) else 1;
                if (d.codepoint == 0x200D) break;
                pe += step;
            }
            if (pe > p) sum += clusterWidthJoined(s, p, pe, false);
            if (pe < end) {
                const dz = decodeUtf8Lossy(s[0..end], pe);
                p = pe + (if (dz.len > 0) (dz.len as usize) else 1);
            } else { p = end; }
        }
        return sum;
    }
    return clusterWidthJoined(s, at, end, method == WidthMethod.UnicodeWide);
}

/// Cell width of `s[start_idx..to_idx]` under `method` with each `'\t'` counting as `tab_width`.
pub fn strWidthRangeWith(s: []const u8, start_idx: usize, to_idx: usize, method: WidthMethod, tab_width: u64): u64 {
    if (start_idx >= to_idx || start_idx >= s.len) return 0;
    const lim = if (to_idx > s.len) s.len else to_idx;
    let i = start_idx;
    let total: u64 = 0;
    while (i < lim) {
        const b = s[i];
        if (b == 9) { total = total +| tab_width; i += 1; continue; }
        if (b >= 32 && b < 127) {
            let j = uiAsciiRunEnd(s, i, lim);
            if (j < lim && s[j] >= 128 && uiPlainW1Len(s, j, lim) == 0 && j > i) j -= 1;
            if (j > i) { total = total +| ((j - i) as u64); i = j; continue; }
        }
        if (b >= 128) {
            const n = uiPlainW1Len(s, i, lim);
            if (n != 0 && uiEndsPlainCluster(s, i + n, lim)) { total = total +| 1; i += n; continue; }
        }
        const cl_end = clusterEndBounded(s, i, lim);
        if (cl_end <= i) break;
        total = total +| clusterWidthWith(s, i, cl_end, method);
        i = cl_end;
    }
    return total;
}

pub fn strWidthWith(s: []const u8, method: WidthMethod): u64 { return strWidthRangeWith(s, 0, s.len, method, 0); }

// --- Line Wrapping (`TextLine`, `LineBreak`, `wrapBreakWith`, `nextWrappedLineWith`) ---

pub struct TextLine { start: usize = 0, end: usize = 0, cols: u64 = 0 }
pub struct LineBreak { end: usize = 0, next: usize = 0, cols: u64 = 0 }

@inline fn isStandaloneSpaceEnd(s: []const u8, at: usize, cl_end: usize): bool {
    return at < s.len && cl_end > at && cl_end - at == 1 && s[at] == 32;
}

fn isStandaloneSpace(s: []const u8, at: usize, limit: usize): bool {
    const lim = if (limit > s.len) s.len else limit;
    if (at >= lim || s[at] != 32) return false;
    if (uiEndsPlainCluster(s, at + 1, lim)) return true;
    return clusterEndBounded(s, at, lim) - at == 1;
}

fn spacesEnd(s: []const u8, start_idx: usize, limit: usize): usize {
    let i = start_idx;
    while (isStandaloneSpace(s, i, limit)) { i += 1; }
    return i;
}

fn spacesEndCapped(s: []const u8, start_idx: usize, limit: usize, cap: u64): usize {
    let i = start_idx;
    while (((i - start_idx) as u64) <= cap && isStandaloneSpace(s, i, limit)) { i += 1; }
    return i;
}

fn atWrapEnd(s: []const u8, i: usize, limit: usize, stop_at_nl: bool): bool {
    if (i >= limit) return true;
    if (!stop_at_nl) return false;
    const b = s[i];
    return b == 10 || (b == 13 && i + 1 < limit && s[i + 1] == 10);
}

fn wordFitsAlone(s: []const u8, start_idx: usize, limit: usize, start_w: u64, max_cols: u64, method: WidthMethod, stop_at_nl: bool): bool {
    let p = start_idx;
    let w = start_w;
    while (!atWrapEnd(s, p, limit, stop_at_nl)) {
        const b = s[p];
        if (b == 32 && isStandaloneSpace(s, p, limit)) return true;
        const fast = uiPlainNonspaceLen(s, p, limit, b);
        if (fast != 0) {
            if (1 > max_cols - w) return false;
            w += 1; p += fast; continue;
        }
        const cl_end = clusterEndBounded(s, p, limit);
        if (cl_end <= p) return true;
        const cw: u64 = if (cl_end - p == 1 && b >= 32 && b < 127) 1 else clusterWidthWith(s, p, cl_end, method);
        if (cw > max_cols - w) return false;
        w += cw; p = cl_end;
    }
    return true;
}

fn wrapBreakInner(s: []const u8, start: usize, limit_raw: usize, max_cols: u64, method: WidthMethod, stop_at_nl: bool): LineBreak {
    const limit = if (limit_raw > s.len) s.len else limit_raw;
    if (start >= limit) return LineBreak{ end: limit, next: limit, cols: 0 };
    if (max_cols == 0) {
        const next = clusterEndBounded(s, start, limit);
        return LineBreak{ end: start, next: next, cols: 0 };
    }
    let i = start; let col: u64 = 0; let has_break = false;
    let break_end = start; let break_next = start; let break_col: u64 = 0; let indent_break = false;
    while (true) {
        if (atWrapEnd(s, i, limit, stop_at_nl)) return LineBreak{ end: i, next: i, cols: col };
        if (s[i] == 32 && isStandaloneSpace(s, i, limit)) {
            const sp_end = if (col == 0) spacesEndCapped(s, i, limit, max_cols) else spacesEnd(s, i, limit);
            const sp_w: u64 = (sp_end - i) as u64;
            const fits = sp_w <= max_cols - col;
            if (fits && atWrapEnd(s, sp_end, limit, stop_at_nl)) {
                i = sp_end; col += sp_w; continue;
            } else if (fits && col == 0) {
                i = sp_end; col = sp_w; has_break = true; break_end = sp_end; break_next = sp_end; break_col = sp_w; indent_break = true; continue;
            } else if (fits) {
                break_end = i; break_next = sp_end; break_col = col; has_break = true; indent_break = false; i = sp_end; col += sp_w; continue;
            } else if (col > 0) {
                return LineBreak{ end: i, next: sp_end, cols: col };
            } else {
                const take: usize = max_cols as usize;
                return LineBreak{ end: i + take, next: i + take, cols: max_cols };
            }
        }
        const b = s[i];
        const fast = uiPlainNonspaceLen(s, i, limit, b);
        const cl_end = if (fast != 0) (i + fast) else clusterEndBounded(s, i, limit);
        const cw: u64 = if (fast != 0 || (cl_end - i == 1 && b >= 32 && b < 127)) 1 else clusterWidthWith(s, i, cl_end, method);
        if (cw <= max_cols - col) {
            i = cl_end; col += cw; continue;
        } else if (has_break && !indent_break) {
            return LineBreak{ end: break_end, next: break_next, cols: break_col };
        } else if (has_break && cw <= max_cols - (col - break_col)
            && wordFitsAlone(s, cl_end, limit, (col - break_col) + cw, max_cols, method, stop_at_nl)) {
            return LineBreak{ end: break_end, next: break_next, cols: break_col };
        } else if (col == 0) {
            return LineBreak{ end: cl_end, next: spacesEnd(s, cl_end, limit), cols: cw };
        } else {
            return LineBreak{ end: i, next: i, cols: col };
        }
    }
}

pub fn wrapBreakWith(s: []const u8, start: usize, limit: usize, max_cols: u64, method: WidthMethod): LineBreak {
    return wrapBreakInner(s, start, limit, max_cols, method, false);
}

pub fn wrapBreak(s: []const u8, start: usize, limit: usize, max_cols: u64): LineBreak {
    return wrapBreakWith(s, start, limit, max_cols, WidthMethod.Unicode);
}

/// Steps one wrapped line of `text` starting at byte `at.*`, updating `at.*` to the next line.
pub fn nextWrappedLineWith(text: []const u8, max_cols: u64, at: *usize, method: WidthMethod): TextLine {
    if (at.* > text.len) return TextLine{ start: text.len, end: text.len, cols: 0 };
    if (max_cols == 0) {
        const line_start = at.*;
        let para_end = line_start;
        while (para_end < text.len && text[para_end] != 10) : (para_end += 1) {}
        const content_end = if (para_end < text.len && para_end > line_start && text[para_end - 1] == 13) (para_end - 1) else para_end;
        const cols = strWidthRangeWith(text, line_start, content_end, method, 0);
        at.* = if (para_end < text.len) (para_end + 1) else (text.len + 1);
        return TextLine{ start: line_start, end: content_end, cols: cols };
    }
    const line_start = at.*;
    const brk = wrapBreakInner(text, line_start, text.len, max_cols, method, true);
    if (brk.next >= text.len) at.* = text.len + 1
    else if (text[brk.next] == 10) at.* = brk.next + 1
    else if (text[brk.next] == 13 && brk.next + 1 < text.len && text[brk.next + 1] == 10) at.* = brk.next + 2
    else at.* = brk.next;
    return TextLine{ start: line_start, end: brk.end, cols: brk.cols };
}

pub fn nextWrappedLine(text: []const u8, max_cols: u64, at: *usize): TextLine {
    return nextWrappedLineWith(text, max_cols, at, WidthMethod.Unicode);
}

// --- Ellipsis Truncation (`Cut`, `Trim`, `trimWith`, `fitWith` from measure.blood & text.blood) ---

pub enum Cut: u8 { Right = 0, Left = 1, Middle = 2 }
pub struct Trim { head: usize = 0, tail: usize = 0, dots: bool = false }

fn joinsEllipsis(s: []const u8, at: usize, to: usize): bool {
    if (at >= to || at >= s.len || s[at] < 128) return false;
    const d = decodeUtf8Lossy(s[0..to], at);
    if (d.len == 0) return false;
    let probe: [8]u8 = [0xE2, 0x80, 0xA6, 0, 0, 0, 0, 0];
    const enc_n = encodeUtf8(d.codepoint, probe[3..7]) catch return false;
    return clusterEndBounded(probe[0..3 + enc_n], 0, 3 + enc_n) > 3;
}

fn clusterJoinsFollowingEllipsis(s: []const u8, start_idx: usize, end_raw: usize): bool {
    const end = if (end_raw > s.len) s.len else end_raw;
    if (start_idx >= end || s[end - 1] < 128) return false;
    let lead = end - 1;
    while (lead > start_idx && (s[lead] & 0xC0) == 0x80) { lead -= 1; }
    const d = decodeUtf8Lossy(s[0..end], lead);
    const step: usize = d.len as usize;
    if (step == 0 || lead + step < end) return false;
    let probe: [8]u8 = [0; 8];
    const enc_n = encodeUtf8(d.codepoint, probe[0..4]) catch return false;
    probe[enc_n] = 0xE2; probe[enc_n + 1] = 0x80; probe[enc_n + 2] = 0xA6;
    return clusterEndBounded(probe[0..enc_n + 3], 0, enc_n + 3) > enc_n;
}

fn headEndTrimmed(s: []const u8, start_idx: usize, to: usize, cols: u64, method: WidthMethod): usize {
    const end = if (to > s.len) s.len else to;
    let i = start_idx; let w: u64 = 0; let keep = start_idx;
    while (i < end) {
        const b = s[i];
        if (b >= 32 && b < 127 && uiEndsPlainCluster(s, i + 1, end)) {
            if (w >= cols) break;
            if (b != 32) keep = i + 1;
            i += 1; w += 1; continue;
        }
        if (b >= 128) {
            const n = uiPlainW1Len(s, i, end);
            if (n != 0 && uiEndsPlainCluster(s, i + n, end)) {
                if (w >= cols) break;
                i += n; w += 1; keep = i; continue;
            }
        }
        const cl_end = clusterEndBounded(s, i, end);
        if (cl_end <= i) break;
        const cw = clusterWidthWith(s, i, cl_end, method);
        if (cw > cols - w) break;
        const drop_trail = isStandaloneSpaceEnd(s, i, cl_end) || clusterJoinsFollowingEllipsis(s, i, cl_end);
        if (!drop_trail) keep = cl_end;
        i = cl_end; w += cw;
    }
    return keep;
}

fn tailStart(s: []const u8, start_idx: usize, to: usize, total: u64, cols: u64, method: WidthMethod): usize {
    const end = if (to > s.len) s.len else to;
    let i = start_idx; let w = total;
    while (i < end && w > cols) {
        const b = s[i];
        if (b >= 32 && b < 127 && uiEndsPlainCluster(s, i + 1, end)) { i += 1; w -= 1; continue; }
        if (b >= 128) {
            const n = uiPlainW1Len(s, i, end);
            if (n != 0 && uiEndsPlainCluster(s, i + n, end)) { i += n; w -= 1; continue; }
        }
        const cl_end = clusterEndBounded(s, i, end);
        if (cl_end <= i) break;
        const cw = clusterWidthWith(s, i, cl_end, method);
        i = cl_end;
        w = if (cw >= w) 0 else (w - cw);
    }
    return i;
}

fn trimFront(s: []const u8, at: usize, to: usize): usize {
    let b = at;
    while (true) {
        if (isStandaloneSpace(s, b, to)) { b += 1; }
        else if (joinsEllipsis(s, b, to)) {
            const cl_end = clusterEndBounded(s, b, to);
            if (cl_end <= b) break;
            b = cl_end;
        } else break;
    }
    return b;
}

/// Computes cluster-aligned head/tail ellipsis cut of `s[start_raw..to_raw]` within `cols` cells.
pub fn trimWith(s: []const u8, start_raw: usize, to_raw: usize, cols: u64, cut: Cut, method: WidthMethod): Trim {
    const to = if (to_raw > s.len) s.len else to_raw;
    const start_idx = if (start_raw > to) to else start_raw;
    if (cols == 0) return Trim{ head: start_idx, tail: to, dots: false };
    if (cut == Cut.Right) {
        let i = start_idx; let w: u64 = 0;
        while (i < to) {
            const b = s[i];
            if (b == 9) { i += 1; continue; }
            if (b >= 32 && b < 127) {
                if (w >= cols) return Trim{ head: headEndTrimmed(s, start_idx, to, cols - 1, method), tail: to, dots: true };
                const rem: usize = (cols - w) as usize;
                const scan_lim = if (to - i > rem) (i + rem) else to;
                let j = uiAsciiRunEnd(s, i, scan_lim);
                if (j < to && s[j] >= 128 && uiPlainW1Len(s, j, to) == 0 && j > i) j -= 1;
                if (j > i) { w += (j - i) as u64; i = j; continue; }
            }
            if (b >= 128) {
                const n = uiPlainW1Len(s, i, to);
                if (n != 0 && uiEndsPlainCluster(s, i + n, to)) {
                    if (w >= cols) return Trim{ head: headEndTrimmed(s, start_idx, to, cols - 1, method), tail: to, dots: true };
                    w += 1; i += n; continue;
                }
            }
            const cl_end = clusterEndBounded(s, i, to);
            if (cl_end <= i) break;
            const cw = clusterWidthWith(s, i, cl_end, method);
            if (cw > cols - w) return Trim{ head: headEndTrimmed(s, start_idx, to, cols - 1, method), tail: to, dots: true };
            w += cw; i = cl_end;
        }
        return Trim{ head: to, tail: to, dots: false };
    }
    const total = strWidthRangeWith(s, start_idx, to, method, 0);
    if (total <= cols) return Trim{ head: to, tail: to, dots: false };
    const room = cols - 1;
    switch (cut) {
        .Right => return Trim{ head: headEndTrimmed(s, start_idx, to, room, method), tail: to, dots: true },
        .Left => return Trim{ head: start_idx, tail: trimFront(s, tailStart(s, start_idx, to, total, room, method), to), dots: true },
        .Middle => {
            const back = room / 2;
            const head = headEndTrimmed(s, start_idx, to, room - back, method);
            return Trim{ head: head, tail: trimFront(s, tailStart(s, start_idx, to, total, back, method), to), dots: true };
        },
    }
}

pub fn trim(s: []const u8, start_idx: usize, to: usize, cols: u64, cut: Cut): Trim {
    return trimWith(s, start_idx, to, cols, cut, WidthMethod.Unicode);
}

/// Fits `s` into at most `w` terminal cells, writing the truncated UTF-8 string into `out`.
pub fn fitIntoWith(s: []const u8, w: u64, cut: Cut, method: WidthMethod, out: *OwnedBytes): void ! RaiiColError {
    out.clearRetainingCapacity();
    const tr = trimWith(s, 0, s.len, w, cut, method);
    if (tr.dots) {
        if (tr.head > 0) out.appendSlice(s[0..tr.head])?;
        out.appendSlice("…")?;
        if (tr.tail < s.len) out.appendSlice(s[tr.tail..s.len])?;
    } else if (tr.head == s.len) {
        out.appendSlice(s)?;
    }
}

pub fn fitWith(alloc: std.mem.Allocator, s: []const u8, w: u64, cut: Cut, method: WidthMethod): OwnedBytes ! RaiiColError {
    let out = OwnedBytes.init(alloc);
    let ok = false;
    defer if (!ok) out.~init();
    fitIntoWith(s, w, cut, method, *out)?;
    ok = true;
    return out;
}

pub fn fit(alloc: std.mem.Allocator, s: []const u8, w: u64, cut: Cut): OwnedBytes ! RaiiColError {
    return fitWith(alloc, s, w, cut, WidthMethod.Unicode);
}

/// Counts Unicode scalar values using `cap:unicode.countCodepoints`.
pub fn scalarCount(s: []const u8): usize { return countCodepoints(s); }

/// Whether `cp` is breakable whitespace (excluding LF, CR, NBSP, NNBSP), reusing `cap:unicode`.
pub fn isBreakWhitespace(cp: u32): bool {
    if (cp == 10 || cp == 13 || cp == 160 || cp == 8239) return false;
    return isWhitespace(cp);
}
