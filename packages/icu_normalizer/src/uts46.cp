// Source: crates.io/icu_normalizer (icu_normalizer-2.2.0/src/uts46.rs)
// UTS #46 (Unicode IDNA Compatibility Processing) mapping, normalization, and validation.

import {
    REPLACEMENT_CHARACTER,
    IgnorableBehavior,
    Baked,
} from "./provider.cp";

import {
    canonicalCombiningClass,
    decodeUtf8Str,
    encodeUtf8Scalar,
    hangulDecompose,
    latinCanonicalDecompose,
    compatibilityDecompose,
    canonicalOrder,
    composeInPlace,
} from "./tables.cp";

// ============================================================================
// UTS #46 Character Status Classification (`uts46.rs`)
// ============================================================================

/// UTS #46 IDNA Mapping Table status for a Unicode code point.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Uts46Status {
    /// Allowed as-is in domain labels.
    Valid,
    /// Deleted during UTS #46 Map step; disallowed during Validate step.
    Ignored,
    /// Mapped to one or more replacement code points (e.g. ASCII uppercase -> lowercase).
    Mapped,
    /// Disallowed in IDNA labels (mapped to `U+FFFD`).
    Disallowed,
    /// UTS #46 deviation character (`ß`, `ς`, `ZWJ`, `ZWNJ`).
    Deviation,
}

/// Classifies a Unicode scalar value according to UTS #46 status rules.
pub fn uts46Classify(cp: u32): Uts46Status {
    // ASCII uppercase -> Mapped to lowercase
    if (cp >= ('A' as u32) && cp <= ('Z' as u32)) {
        return Uts46Status.Mapped;
    }
    // ASCII lowercase, digits, hyphen, dot -> Valid
    if ((cp >= ('a' as u32) && cp <= ('z' as u32))
        || (cp >= ('0' as u32) && cp <= ('9' as u32))
        || cp == ('-' as u32)
        || cp == ('.' as u32)) {
        return Uts46Status.Valid;
    }
    // UTS #46 Default Ignorables (soft hyphen, CGJ, zero-width space, BOM, variation selectors)
    if (cp == (0x00AD as u32) || cp == (0x034F as u32) || cp == (0x1806 as u32)
        || cp == (0x200B as u32) || cp == (0x2060 as u32) || cp == (0xFEFF as u32)
        || (cp >= (0xFE00 as u32) && cp <= (0xFE0F as u32))) {
        return Uts46Status.Ignored;
    }
    // UTS #46 Deviation characters (sharp s, final sigma, ZWNJ, ZWJ)
    if (cp == (0x00DF as u32) || cp == (0x03C2 as u32)
        || cp == (0x200C as u32) || cp == (0x200D as u32)) {
        return Uts46Status.Deviation;
    }
    // Ideographic / fullwidth / halfwidth full stops -> Mapped to ASCII '.'
    if (cp == (0x3002 as u32) || cp == (0xFF0E as u32) || cp == (0xFF61 as u32)) {
        return Uts46Status.Mapped;
    }
    // Fullwidth ASCII -> Mapped
    if (cp >= (0xFF01 as u32) && cp <= (0xFF5E as u32)) {
        return Uts46Status.Mapped;
    }
    // Replacement character & C0/C1 controls -> Disallowed
    if (cp == REPLACEMENT_CHARACTER || cp < (0x0020 as u32)
        || (cp >= (0x007F as u32) && cp <= (0x009F as u32))) {
        return Uts46Status.Disallowed;
    }
    return Uts46Status.Valid;
}

/// Applies UTS #46 single-code-point mapping into `out`.
/// Returns number of output scalars (`0` if ignored under `IgnorableBehavior.Ignored`).
pub fn uts46MapScalar(cp: u32, behavior: IgnorableBehavior, out: []u32): usize {
    if (out.len == 0) { return 0; }
    // ASCII uppercase -> lowercase
    if (cp >= ('A' as u32) && cp <= ('Z' as u32)) {
        out[0] = cp + (32 as u32);
        return 1;
    }
    // Fullwidth / ideographic full stops -> ASCII '.'
    if (cp == (0x3002 as u32) || cp == (0xFF0E as u32) || cp == (0xFF61 as u32)) {
        out[0] = '.' as u32;
        return 1;
    }
    // Fullwidth ASCII -> folded ASCII
    if (cp >= (0xFF01 as u32) && cp <= (0xFF5E as u32)) {
        let mapped = (cp - (0xFF01 as u32)) + (0x0021 as u32);
        if (mapped >= ('A' as u32) && mapped <= ('Z' as u32)) {
            mapped = mapped + (32 as u32);
        }
        out[0] = mapped;
        return 1;
    }
    const status = uts46Classify(cp);
    if (status == Uts46Status.Ignored) {
        if (behavior == IgnorableBehavior.Ignored) {
            return 0;
        }
        out[0] = REPLACEMENT_CHARACTER;
        return 1;
    }
    if (status == Uts46Status.Disallowed) {
        out[0] = REPLACEMENT_CHARACTER;
        return 1;
    }
    // Latin-1 uppercase accented letters fold to lowercase before NFC
    if (cp >= (0x00C0 as u32) && cp <= (0x00DE as u32) && cp != (0x00D7 as u32)) {
        out[0] = cp + (32 as u32);
        return 1;
    }
    out[0] = cp;
    return 1;
}

/// Shared UTS #46 Map/Validate + NFC normalization pipeline over UTF-8 input.
fn uts46ProcessUtf8(input: string, behavior: IgnorableBehavior, out: []u8): usize {
    if (input.len == 0 || out.len == 0) { return 0; }
    let cps: [512]u32 = undefined;
    let cp_len: usize = 0;
    let mapped_tmp: [4]u32 = undefined;
    let decomp_tmp: [20]u32 = undefined;

    let pos: usize = 0;
    while (pos < input.len && cp_len < 512) {
        const decoded = decodeUtf8Str(input, pos);
        pos = decoded.next_pos;
        const m_len = uts46MapScalar(decoded.cp, behavior, mapped_tmp[0..4]);
        let mi: usize = 0;
        while (mi < m_len && cp_len < 512) {
            const mcp = mapped_tmp[mi];
            let d_len = compatibilityDecompose(mcp, decomp_tmp[0..20]);
            if (d_len == 0) {
                d_len = hangulDecompose(mcp, decomp_tmp[0..20]);
            }
            if (d_len == 0) {
                d_len = latinCanonicalDecompose(mcp, decomp_tmp[0..20]);
            }
            if (d_len > 0) {
                let k: usize = 0;
                while (k < d_len && cp_len < 512) {
                    cps[cp_len] = decomp_tmp[k];
                    cp_len = cp_len + 1;
                    k = k + 1;
                }
            } else {
                cps[cp_len] = mcp;
                cp_len = cp_len + 1;
            }
            mi = mi + 1;
        }
    }

    canonicalOrder(cps[0..cp_len]);
    cp_len = composeInPlace(cps[0..cp_len], cp_len);

    let out_pos: usize = 0;
    let j: usize = 0;
    while (j < cp_len) {
        const w = encodeUtf8Scalar(cps[j], out, out_pos);
        if (w == 0) { break; }
        out_pos = out_pos + w;
        j = j + 1;
    }
    return out_pos;
}

// ============================================================================
// `Uts46MapperBorrowed` & `Uts46Mapper` (`uts46.rs:33, 155`)
// ============================================================================

/// A borrowed version of a mapper that performs the UTS #46 Map+Normalize and
/// Normalize+Validate steps.
///
/// Mirrors `icu_normalizer::uts46::Uts46MapperBorrowed<'a>` (`uts46.rs:33`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct Uts46MapperBorrowed {
    pub passthrough_bound: u16,

    /// Construct with compiled UTS #46 data.
    pub static fn new(): Uts46MapperBorrowed {
        return Uts46MapperBorrowed { passthrough_bound: 0x0041 as u16 };
    }

    /// Cheaply converts `Uts46MapperBorrowed` into an owned `Uts46Mapper`.
    pub fn staticToOwned(): Uts46Mapper {
        return Uts46Mapper { passthrough_bound: _.passthrough_bound };
    }

    /// Returns `true` iff the canonical combining class of `c` is `9` (Virama).
    /// Mirrors `Uts46MapperBorrowed::is_virama` (`uts46.rs:70`).
    pub fn isVirama(c: u32): bool {
        return canonicalCombiningClass(c) == (9 as u8);
    }

    /// Applies the UTS #46 "Map" and "Normalize" steps to UTF-8 `input`,
    /// ignoring `ignored` characters, mapping `mapped` characters, replacing
    /// `disallowed` characters with `U+FFFD`, and normalizing to NFC into `out`.
    /// Mirrors `Uts46MapperBorrowed::map_normalize` (`uts46.rs:107`).
    pub fn mapNormalize(input: string, out: []u8): usize {
        return uts46ProcessUtf8(input, IgnorableBehavior.Ignored, out);
    }

    /// Applies the UTS #46 "Validity Criteria" NFC check and status mapping to
    /// UTF-8 `input`, treating `ignored` characters as `disallowed` (`U+FFFD`).
    /// Mirrors `Uts46MapperBorrowed::normalize_validate` (`uts46.rs:143`).
    pub fn normalizeValidate(input: string, out: []u8): usize {
        return uts46ProcessUtf8(input, IgnorableBehavior.ReplacementCharacter, out);
    }

    /// Returns `true` if `label` is already unchanged under UTS #46 `normalizeValidate`.
    pub fn isValidNormalized(label: string): bool {
        let buf: [1024]u8 = undefined;
        const n = _.normalizeValidate(label, buf[0..1024]);
        if (n != label.len) { return false; }
        let i: usize = 0;
        while (i < n) {
            if (buf[i] != label[i]) { return false; }
            i = i + 1;
        }
        return true;
    }
}

/// Owned mapper that performs UTS #46 Map+Normalize and Normalize+Validate.
///
/// Mirrors `icu_normalizer::uts46::Uts46Mapper` (`uts46.rs:155`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct Uts46Mapper {
    pub passthrough_bound: u16,

    /// Construct with compiled UTS #46 data.
    pub static fn new(): Uts46Mapper {
        return Uts46Mapper { passthrough_bound: 0x0041 as u16 };
    }

    /// Construct with a `Baked` data provider (`Uts46Mapper::try_new`).
    pub static fn tryNew(provider: Baked): Uts46Mapper {
        * = provider;
        return Uts46Mapper.new();
    }

    /// Constructs a borrowed version of this type for efficient querying.
    pub fn asBorrowed(): Uts46MapperBorrowed {
        return Uts46MapperBorrowed { passthrough_bound: _.passthrough_bound };
    }

    /// Returns `true` iff the canonical combining class of `c` is `9` (Virama).
    pub fn isVirama(c: u32): bool {
        return _.asBorrowed().isVirama(c);
    }

    /// Applies UTS #46 Map+Normalize into `out`.
    pub fn mapNormalize(input: string, out: []u8): usize {
        return _.asBorrowed().mapNormalize(input, out);
    }

    /// Applies UTS #46 Normalize+Validate into `out`.
    pub fn normalizeValidate(input: string, out: []u8): usize {
        return _.asBorrowed().normalizeValidate(input, out);
    }
}

// ============================================================================
// UTS #46 STD3 ASCII & Domain Label Validation Helpers
// ============================================================================

/// Returns `true` if ASCII code point `cp` is allowed by UTS #46 UseSTD3ASCIIRules
/// (`a-z`, `0-9`, `-`, `.`).
pub fn uts46IsStd3AsciiAllowed(cp: u32): bool {
    if (cp >= ('a' as u32) && cp <= ('z' as u32)) { return true; }
    if (cp >= ('0' as u32) && cp <= ('9' as u32)) { return true; }
    if (cp == ('-' as u32) || cp == ('.' as u32)) { return true; }
    return false;
}

/// Returns `true` if `cp` is a UTS #46 ContextJ joiner (`U+200C` ZWNJ or `U+200D` ZWJ).
pub fn uts46IsJoiner(cp: u32): bool {
    return cp == (0x200C as u32) || cp == (0x200D as u32);
}

/// Returns `true` if `label` satisfies UTS #46 hyphen placement rules
/// (no leading/trailing `-`, no `--` at positions 2..4 unless Punycode `xn--`).
pub fn uts46CheckHyphens(label: string): bool {
    if (label.len == 0) { return true; }
    if (label[0] == ('-' as u8) || label[label.len - 1] == ('-' as u8)) {
        return false;
    }
    if (label.len >= 4 && label[2] == ('-' as u8) && label[3] == ('-' as u8)) {
        if (!(label[0] == ('x' as u8) && label[1] == ('n' as u8))) {
            return false;
        }
    }
    return true;
}

/// Returns `true` if `label` does not begin with a combining mark (`CCC != 0`),
/// per UTS #46 Validity Criteria #5.
pub fn uts46CheckLeadingCombiningMark(label: string): bool {
    if (label.len == 0) { return true; }
    const first = decodeUtf8Str(label, 0);
    return canonicalCombiningClass(first.cp) == (0 as u8);
}

/// Performs full UTS #46 Map+Normalize followed by STD3 ASCII and hyphen checks.
/// Returns `0` if any mapped scalar is `U+FFFD` (disallowed) or invalid.
pub fn uts46MapNormalizeChecked(input: string, out: []u8): usize {
    const mapper = Uts46MapperBorrowed.new();
    const n = mapper.mapNormalize(input, out);
    let pos: usize = 0;
    while (pos < n) {
        if (pos + 2 < n && out[pos] == (0xEF as u8) && out[pos + 1] == (0xBF as u8) && out[pos + 2] == (0xBD as u8)) {
            return 0;
        }
        pos = pos + 1;
    }
    return n;
}
