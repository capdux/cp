// packages/unicode-normalization-alignments/src/normalize.cp — Character-level compose and decompose
import {
    canonicalFullyDecomposed,
    compatibilityFullyDecomposed,
    compositionTable,
} from "./lookups.cp";

// Constants from Unicode 9.0.0 Section 3.12 Conjoining Jamo Behavior
const S_BASE: u32 = 0xAC00;
const L_BASE: u32 = 0x1100;
const V_BASE: u32 = 0x1161;
const T_BASE: u32 = 0x11A7;
const L_COUNT: u32 = 19;
const V_COUNT: u32 = 21;
const T_COUNT: u32 = 28;
const N_COUNT: u32 = V_COUNT * T_COUNT;
const S_COUNT: u32 = L_COUNT * N_COUNT;

const S_LAST: u32 = S_BASE + S_COUNT - 1;
const L_LAST: u32 = L_BASE + L_COUNT - 1;
const V_LAST: u32 = V_BASE + V_COUNT - 1;
const T_LAST: u32 = T_BASE + T_COUNT - 1;
const T_FIRST: u32 = T_BASE + 1;

/// Fixed-capacity stack buffer holding the full decomposition of a single codepoint (max 18 in Unicode).
pub struct DecompBuf {
    items: [18]u21,
    len: usize,

    pub static fn empty(): DecompBuf {
        return DecompBuf {
            items: undefined,
            len: 0,
        };
    }

    pub fn push(*_, ch: u21) {
        if (_.len < 18) {
            _.items[_.len] = ch;
            _.len += 1;
        }
    }

    pub fn slice(): []const u21 {
        return _.items[0.._.len];
    }
}

/// Returns `true` if `c` is a precomposed Hangul syllable (U+AC00..=U+D7A3).
pub fn isHangulSyllable(c: u21): bool {
    const v: u32 = @as(u32, c);
    return v >= S_BASE && v < (S_BASE + S_COUNT);
}

/// Returns the Hangul Jamo decomposition length (2 for LV, 3 for LVT).
pub fn hangulDecompositionLength(s: u21): usize {
    const si: u32 = @as(u32, s) - S_BASE;
    const ti: u32 = si % T_COUNT;
    return if (ti > 0) 3 else 2;
}

fn decomposeHangul(s: u21, out: *DecompBuf) {
    const s_index: u32 = @as(u32, s) - S_BASE;
    const l_index: u32 = s_index / N_COUNT;
    out.push(@intCast(L_BASE + l_index));

    const v_index: u32 = (s_index % N_COUNT) / T_COUNT;
    out.push(@intCast(V_BASE + v_index));

    const t_index: u32 = s_index % T_COUNT;
    if (t_index > 0) {
        out.push(@intCast(T_BASE + t_index));
    }
}

/// Computes canonical Unicode decomposition for `c` into a stack `DecompBuf`.
pub fn decomposeCanonical(c: u21): DecompBuf {
    let out = DecompBuf.empty();
    if (c <= 0x7F) {
        out.push(c);
        return out;
    }
    if (isHangulSyllable(c)) {
        decomposeHangul(c, &out);
        return out;
    }
    if (decomposed := canonicalFullyDecomposed(c)) {
        for (d of decomposed) {
            out.push(d);
        }
        return out;
    }
    out.push(c);
    return out;
}

/// Computes canonical or compatibility Unicode decomposition for `c` into a stack `DecompBuf`.
pub fn decomposeCompatible(c: u21): DecompBuf {
    let out = DecompBuf.empty();
    if (c <= 0x7F) {
        out.push(c);
        return out;
    }
    if (isHangulSyllable(c)) {
        decomposeHangul(c, &out);
        return out;
    }
    const decomp_opt = compatibilityFullyDecomposed(c) orelse canonicalFullyDecomposed(c);
    if (decomposed := decomp_opt) {
        for (d of decomposed) {
            out.push(d);
        }
        return out;
    }
    out.push(c);
    return out;
}

/// Composes a pair of Hangul Jamo into an LV or LVT syllable, if valid.
pub fn composeHangul(a: u21, b: u21): u21? {
    const av: u32 = @as(u32, a);
    const bv: u32 = @as(u32, b);
    if (av >= L_BASE && av <= L_LAST && bv >= V_BASE && bv <= V_LAST) {
        const l_index = av - L_BASE;
        const v_index = bv - V_BASE;
        const lv_index = l_index * N_COUNT + v_index * T_COUNT;
        return @intCast(S_BASE + lv_index);
    }
    if (av >= S_BASE && av <= S_LAST && bv >= T_FIRST && bv <= T_LAST && ((av - S_BASE) % T_COUNT) == 0) {
        return @intCast(av + (bv - T_BASE));
    }
    return null;
}

/// Composes two characters into a single precomposed character, if possible (UAX #15).
pub fn compose(a: u21, b: u21): u21? {
    return composeHangul(a, b) orelse compositionTable(a, b);
}
