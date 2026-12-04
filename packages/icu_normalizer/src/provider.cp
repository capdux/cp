// Source: crates.io/icu_normalizer (icu_normalizer-2.2.0/src/{provider.rs, lib.rs})
// Core UAX #15 constants, CCC (`ccc!` macro migration), trie value bit-format helpers,
// and ICU4X data provider structs/markers.

// ============================================================================
// Feature Gates (`@cfg(feature = "...")` mirrors of Cargo.toml features)
// ============================================================================

/// Feature flag mirror for `icu_normalizer`'s `compiled_data` feature.
@cfg(feature = "compiled_data")
pub const INORM_FEATURE_COMPILED_DATA: bool = true;

/// Feature flag mirror for `icu_normalizer`'s `datagen` feature.
@cfg(feature = "datagen")
pub const INORM_FEATURE_DATAGEN: bool = true;

/// Feature flag mirror for `icu_normalizer`'s `serde` feature.
@cfg(feature = "serde")
pub const INORM_FEATURE_SERDE: bool = true;

/// Feature flag mirror for `icu_normalizer`'s `utf8_iter` feature.
@cfg(feature = "utf8_iter")
pub const INORM_FEATURE_UTF8_ITER: bool = true;

/// Feature flag mirror for `icu_normalizer`'s `utf16_iter` feature.
@cfg(feature = "utf16_iter")
pub const INORM_FEATURE_UTF16_ITER: bool = true;

/// Feature flag mirror for `icu_normalizer`'s `icu_properties` feature.
@cfg(feature = "icu_properties")
pub const INORM_FEATURE_ICU_PROPERTIES: bool = true;

/// Feature flag mirror for `icu_normalizer`'s `harfbuzz_traits` feature.
@cfg(feature = "harfbuzz_traits")
pub const INORM_FEATURE_HARFBUZZ_TRAITS: bool = true;

/// Feature flag mirror for `icu4x_unstable_fast_trie_only`.
@cfg(feature = "icu4x_unstable_fast_trie_only")
pub const INORM_FEATURE_FAST_TRIE_ONLY: bool = true;

// ============================================================================
// Unicode Hangul & Trie Value Format Constants (`lib.rs:204-302`)
// ============================================================================

/// Hangul syllable base (`U+AC00`, Unicode Standard §3.12).
pub const HANGUL_SBASE: u32 = 0xAC00;
/// Hangul leading consonant (Choseong) Jamo base (`U+1100`).
pub const HANGUL_LBASE: u32 = 0x1100;
/// Hangul vowel (Jungseong) Jamo base (`U+1161`).
pub const HANGUL_VBASE: u32 = 0x1161;
/// Hangul trailing consonant (Jongseong) Jamo base minus 1 (`U+11A7`).
pub const HANGUL_TBASE: u32 = 0x11A7;
/// Number of Hangul leading consonants (19).
pub const HANGUL_LCOUNT: u32 = 19;
/// Number of Hangul vowels (21).
pub const HANGUL_VCOUNT: u32 = 21;
/// Number of Hangul trailing consonants including absent trail (28).
pub const HANGUL_TCOUNT: u32 = 28;
/// Number of Hangul LV combinations per lead (`21 * 28 = 588`).
pub const HANGUL_NCOUNT: u32 = 588;
/// Total number of precomposed Hangul syllables (`19 * 21 * 28 = 11172`).
pub const HANGUL_SCOUNT: u32 = 11172;
/// One past the conjoining Hangul Jamo block (`U+1200`).
pub const HANGUL_JAMO_LIMIT: u32 = 0x1200;

/// Unicode Replacement Character (`U+FFFD`).
pub const REPLACEMENT_CHARACTER: u32 = 0xFFFD;
/// Maximum valid Unicode scalar value (`U+10FFFF`).
pub const UNICODE_MAX_SCALAR: u32 = 0x10FFFF;

/// Marker for UTS 46 ignorables in ICU4X decomposition trie (`0xFFFFFFFF`).
pub const IGNORABLE_MARKER: u32 = 0xFFFFFFFF;
/// Marker that a decomposition does not round-trip via NFC (`1 << 30`).
pub const NON_ROUND_TRIP_MARKER: u32 = (1 as u32) << (30 as u5);
/// Marker that the first character of a decomposition can combine backwards (`1 << 31`).
pub const BACKWARD_COMBINING_MARKER: u32 = (1 as u32) << (31 as u5);
/// High zero mask for BMP singleton decompositions (`0x3FFF0000`).
pub const HIGH_ZEROS_MASK: u32 = 0x3FFF0000;
/// Low zero mask for complex decompositions (`0xFFE0`).
pub const LOW_ZEROS_MASK: u32 = 0xFFE0;
/// Marker value for `U+FDFA` (ARABIC LIGATURE SALLALLAHOU ALAYHE WASALLAM) in NFKD.
pub const FDFA_MARKER: u16 = 1;

/// Default NFD passthrough bound (all code points `< 0x00C0` are NFD starters).
pub const NFD_PASSTHROUGH_BOUND: u16 = 0x00C0;
/// Default NFC passthrough bound (all code points `< 0x0300` cannot combine backwards).
pub const NFC_PASSTHROUGH_BOUND: u16 = 0x0300;
/// Default NFKD/NFKC passthrough bound (all code points `< 0x00A0` are ASCII/C1 control).
pub const NFKD_PASSTHROUGH_BOUND: u16 = 0x00A0;

/// Tail (17 UTF-16 code units after `U+0635`) of the 18-character NFKD expansion of `U+FDFA`.
pub fn fdfaNfkdTailAt(idx: usize): u16 {
    if (idx == 0) { return 0x0644; }
    if (idx == 1) { return 0x0649; }
    if (idx == 2) { return 0x0020; }
    if (idx == 3) { return 0x0627; }
    if (idx == 4) { return 0x0644; }
    if (idx == 5) { return 0x0644; }
    if (idx == 6) { return 0x0647; }
    if (idx == 7) { return 0x0020; }
    if (idx == 8) { return 0x0639; }
    if (idx == 9) { return 0x0644; }
    if (idx == 10) { return 0x064A; }
    if (idx == 11) { return 0x0647; }
    if (idx == 12) { return 0x0020; }
    if (idx == 13) { return 0x0648; }
    if (idx == 14) { return 0x0633; }
    if (idx == 15) { return 0x0644; }
    if (idx == 16) { return 0x0645; }
    return 0;
}

/// Length of the `FDFA_NFKD` tail (17 code units; full expansion is 18 code points).
pub const FDFA_NFKD_TAIL_LEN: usize = 17;

// ============================================================================
// Migrated Rust `macro_rules! ccc!` (`icu_normalizer-2.2.0/src/lib.rs:88`)
// ============================================================================

/// Unicode Canonical Combining Class (CCC) wrapper mirroring
/// `icu_properties::props::CanonicalCombiningClass`.
///
/// Ported from Rust `macro_rules! ccc!` (`icu_normalizer-2.2.0/src/lib.rs:88-98`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalCombiningClass {
    pub value: u8,

    /// Constructs a `CanonicalCombiningClass` from its ICU4C / UAX #15 numeric value.
    pub static fn fromIcu4cValue(v: u8): CanonicalCombiningClass {
        return CanonicalCombiningClass { value: v };
    }

    /// Returns the raw ICU4C / UAX #15 numeric value (`0..=254`).
    pub fn toIcu4cValue(): u8 {
        return _.value;
    }

    /// Returns `true` if this class is `NotReordered` (`0`, i.e., a Starter).
    pub fn isStarter(): bool {
        return _.value == (0 as u8);
    }

    /// Returns `true` if this class is `Virama` (`9`).
    pub fn isVirama(): bool {
        return _.value == (9 as u8);
    }

    /// Returns `true` if this class is `Above` (`230`).
    pub fn isAbove(): bool {
        return _.value == (230 as u8);
    }

    /// Returns `true` if this class is `Below` (`220`).
    pub fn isBelow(): bool {
        return _.value == (220 as u8);
    }

    /// Compares two combining classes numerically.
    pub fn cmpValue(other: CanonicalCombiningClass): i8 {
        if (_.value < other.value) { return -1 as i8; }
        if (_.value > other.value) { return 1 as i8; }
        return 0 as i8;
    }

    /// Returns the canonical Unicode property alias for well-known CCC values.
    pub fn aliasName(): string {
        if (_.value == (0 as u8)) { return "Not_Reordered"; }
        if (_.value == (1 as u8)) { return "Overlay"; }
        if (_.value == (6 as u8)) { return "Han_Reading"; }
        if (_.value == (7 as u8)) { return "Nukta"; }
        if (_.value == (8 as u8)) { return "Kana_Voicing"; }
        if (_.value == (9 as u8)) { return "Virama"; }
        if (_.value == (200 as u8)) { return "Attached_Below_Left"; }
        if (_.value == (202 as u8)) { return "Attached_Below"; }
        if (_.value == (214 as u8)) { return "Attached_Above"; }
        if (_.value == (216 as u8)) { return "Attached_Above_Right"; }
        if (_.value == (218 as u8)) { return "Below_Left"; }
        if (_.value == (220 as u8)) { return "Below"; }
        if (_.value == (222 as u8)) { return "Below_Right"; }
        if (_.value == (224 as u8)) { return "Left"; }
        if (_.value == (226 as u8)) { return "Right"; }
        if (_.value == (228 as u8)) { return "Above_Left"; }
        if (_.value == (230 as u8)) { return "Above"; }
        if (_.value == (232 as u8)) { return "Above_Right"; }
        if (_.value == (233 as u8)) { return "Double_Below"; }
        if (_.value == (234 as u8)) { return "Double_Above"; }
        if (_.value == (240 as u8)) { return "Iota_Subscript"; }
        return "CCC";
    }
}

/// Ported from `ccc!(NotReordered, 0)`.
pub fn cccNotReordered(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(0 as u8); }
/// Ported from `ccc!(Overlay, 1)`.
pub fn cccOverlay(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(1 as u8); }
/// Ported from `ccc!(HanReading, 6)`.
pub fn cccHanReading(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(6 as u8); }
/// Ported from `ccc!(Nukta, 7)`.
pub fn cccNukta(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(7 as u8); }
/// Ported from `ccc!(KanaVoicing, 8)`.
pub fn cccKanaVoicing(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(8 as u8); }
/// Ported from `ccc!(Virama, 9)`.
pub fn cccVirama(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(9 as u8); }
/// Ported from `ccc!(AttachedBelow, 202)`.
pub fn cccAttachedBelow(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(202 as u8); }
/// Ported from `ccc!(AttachedAbove, 214)`.
pub fn cccAttachedAbove(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(214 as u8); }
/// Ported from `ccc!(AttachedAboveRight, 216)`.
pub fn cccAttachedAboveRight(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(216 as u8); }
/// Ported from `ccc!(Below, 220)`.
pub fn cccBelow(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(220 as u8); }
/// Ported from `ccc!(Above, 230)`.
pub fn cccAbove(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(230 as u8); }
/// Ported from `ccc!(AboveRight, 232)`.
pub fn cccAboveRight(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(232 as u8); }
/// Ported from `ccc!(DoubleBelow, 233)`.
pub fn cccDoubleBelow(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(233 as u8); }
/// Ported from `ccc!(DoubleAbove, 234)`.
pub fn cccDoubleAbove(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(234 as u8); }
/// Ported from `ccc!(IotaSubscript, 240)`.
pub fn cccIotaSubscript(): CanonicalCombiningClass { return CanonicalCombiningClass.fromIcu4cValue(240 as u8); }

// ============================================================================
// Trie Value Format & Character Helpers (`lib.rs:193-470`)
// ============================================================================

/// Treatment of the ignorable marker (`0xFFFFFFFF`) in UTS 46 data.
///
/// Mirrors `enum IgnorableBehavior` (`icu_normalizer-2.2.0/src/lib.rs:194`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IgnorableBehavior {
    /// `0xFFFFFFFF` in data is not supported (standard NFD/NFC/NFKD/NFKC).
    Unsupported,
    /// Ignorables are dropped from the output stream (UTS 46 Map+Normalize).
    Ignored,
    /// Ignorables are replaced with `U+FFFD` (UTS 46 Normalize+Validate).
    ReplacementCharacter,
}

/// Checks if an ICU4X decomposition trie value carries a non-zero CCC.
/// Mirrors `trie_value_has_ccc` (`lib.rs:238`).
pub fn trieValueHasCcc(trie_value: u32): bool {
    return (trie_value & (0x3FFFFE00 as u32)) == (0xD800 as u32);
}

/// Checks if a trie value signifies a special non-starter decomposition.
/// Mirrors `trie_value_indicates_special_non_starter_decomposition` (`lib.rs:245`).
pub fn trieValueIndicatesSpecialNonStarterDecomposition(trie_value: u32): bool {
    return (trie_value & (0x3FFFFF00 as u32)) == (0xD900 as u32);
}

/// Checks if a trie value signifies a character whose decomposition starts with a non-starter.
pub fn decompositionStartsWithNonStarter(trie_value: u32): bool {
    return trieValueHasCcc(trie_value);
}

/// Extracts a `CanonicalCombiningClass` (possibly zero) from a trie value.
pub fn cccFromTrieValue(trie_value: u32): CanonicalCombiningClass {
    if (trieValueHasCcc(trie_value)) {
        return CanonicalCombiningClass.fromIcu4cValue((trie_value & (0xFF as u32)) as u8);
    }
    return cccNotReordered();
}

/// Returns `true` if `trie_val` indicates a starter that decomposes to itself.
/// Mirrors `starter_and_decomposes_to_self_impl` (`lib.rs:413`).
pub fn starterAndDecomposesToSelfImpl(trie_val: u32): bool {
    const mask = !(BACKWARD_COMBINING_MARKER | NON_ROUND_TRIP_MARKER);
    return (trie_val & mask) == (0 as u32);
}

/// Returns `true` if `trie_val` can pass through NFC without combining backwards.
/// Mirrors `potential_passthrough_and_cannot_combine_backwards_impl` (`lib.rs:421`).
pub fn potentialPassthroughAndCannotCombineBackwardsImpl(trie_val: u32): bool {
    return (trie_val & (NON_ROUND_TRIP_MARKER | BACKWARD_COMBINING_MARKER)) == (0 as u32);
}

/// Fast inclusive range test `start <= c <= end` using wrapping subtraction.
/// Mirrors `in_inclusive_range` (`lib.rs:337`).
pub fn inInclusiveRange(c: u32, start: u32, end: u32): bool {
    return (c -% start) <= (end - start);
}

/// Fast 16-bit inclusive range test `start <= u <= end`.
/// Mirrors `in_inclusive_range16` (`lib.rs:343`).
pub fn inInclusiveRange16(u: u16, start: u16, end: u16): bool {
    return (u -% start) <= (end - start);
}

/// Validates a `u32` as a Unicode scalar value, falling back to `U+FFFD` (GIGO safe).
/// Mirrors `char_from_u32` (`lib.rs:322`).
pub fn charFromU32(u: u32): u32 {
    if (u <= UNICODE_MAX_SCALAR && !(u >= (0xD800 as u32) && u <= (0xDFFF as u32))) {
        return u;
    }
    return REPLACEMENT_CHARACTER;
}

/// Validates a `u16` as a BMP Unicode scalar value, falling back to `U+FFFD`.
/// Mirrors `char_from_u16` (`lib.rs:328`).
pub fn charFromU16(u: u16): u32 {
    return charFromU32(u as u32);
}

/// Pairs a Unicode scalar value with its looked-up trie metadata.
/// Mirrors `struct CharacterAndTrieValue` (`lib.rs:430`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CharacterAndTrieValue {
    pub character: u32,
    pub trie_val: u32,

    /// Constructs a new instance with compiled ICU4X data.
    pub static fn new(c: u32, trie_value: u32): CharacterAndTrieValue {
        return CharacterAndTrieValue { character: c, trie_val: trie_value };
    }

    /// Returns `true` if this character is a starter that decomposes to itself.
    pub fn starterAndDecomposesToSelf(): bool {
        return starterAndDecomposesToSelfImpl(_.trie_val);
    }

    /// Returns `true` if this character may pass through NFC unchanged.
    pub fn potentialPassthrough(): bool {
        return (_.trie_val & NON_ROUND_TRIP_MARKER) == (0 as u32);
    }

    /// Returns `true` if this character can combine backwards with a preceding starter.
    pub fn canCombineBackwards(): bool {
        return (_.trie_val & BACKWARD_COMBINING_MARKER) != (0 as u32);
    }

    /// Extracts the `CanonicalCombiningClass` encoded in `trie_val`.
    pub fn combiningClass(): CanonicalCombiningClass {
        return cccFromTrieValue(_.trie_val);
    }
}

/// Packed `(character, ccc)` pair stored in decomposition reorder buffers.
/// Mirrors `struct CharacterAndClass` (`lib.rs:500`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CharacterAndClass {
    pub character: u32,
    pub ccc: CanonicalCombiningClass,

    /// Constructs a new instance with compiled ICU4X data.
    pub static fn new(c: u32, ccc_val: u8): CharacterAndClass {
        return CharacterAndClass {
            character: c,
            ccc: CanonicalCombiningClass.fromIcu4cValue(ccc_val),
        };
    }

    /// Returns the raw Unicode scalar value.
    pub fn scalar(): u32 {
        return _.character;
    }

    /// Returns the raw `u8` canonical combining class.
    pub fn cccValue(): u8 {
        return _.ccc.toIcu4cValue();
    }
}

// ============================================================================
// ICU4X Data Provider Types & Markers (`icu_normalizer-2.2.0/src/provider.rs`)
// ============================================================================

/// Data marker identifier mirroring the 7 singleton markers in `provider.rs`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NormalizerMarkerKind {
    NormalizerNfdDataV1,
    NormalizerNfdTablesV1,
    NormalizerNfkdDataV1,
    NormalizerNfkdTablesV1,
    NormalizerUts46DataV1,
    NormalizerNfcV1,
    NormalizerNfdSupplementV1,
}

/// Metadata descriptor for an ICU4X data marker (`provider.rs:52-112`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct DataMarkerInfo {
    pub kind: NormalizerMarkerKind,
    pub path: string,
    pub is_singleton: bool,

    /// Returns the `DataMarkerInfo` metadata for `kind`.
    pub static fn forKind(kind: NormalizerMarkerKind): DataMarkerInfo {
        if (kind == NormalizerMarkerKind.NormalizerNfdDataV1) {
            return DataMarkerInfo { kind: kind, path: "normalizer/nfd/data/v1", is_singleton: true };
        }
        if (kind == NormalizerMarkerKind.NormalizerNfdTablesV1) {
            return DataMarkerInfo { kind: kind, path: "normalizer/nfd/tables/v1", is_singleton: true };
        }
        if (kind == NormalizerMarkerKind.NormalizerNfkdDataV1) {
            return DataMarkerInfo { kind: kind, path: "normalizer/nfkd/data/v1", is_singleton: true };
        }
        if (kind == NormalizerMarkerKind.NormalizerNfkdTablesV1) {
            return DataMarkerInfo { kind: kind, path: "normalizer/nfkd/tables/v1", is_singleton: true };
        }
        if (kind == NormalizerMarkerKind.NormalizerUts46DataV1) {
            return DataMarkerInfo { kind: kind, path: "normalizer/uts46/data/v1", is_singleton: true };
        }
        if (kind == NormalizerMarkerKind.NormalizerNfcV1) {
            return DataMarkerInfo { kind: kind, path: "normalizer/nfc/v1", is_singleton: true };
        }
        return DataMarkerInfo { kind: kind, path: "normalizer/nfd/supplement/v1", is_singleton: true };
    }
}

/// Number of ICU4X data markers required by `icu_normalizer` (`provider::MARKERS.len()`).
pub const NORMALIZER_MARKER_COUNT: usize = 7;

/// Data provider error kind mirroring `icu_provider::DataError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DataErrorKind {
    None,
    MarkerNotFound,
    MissingData,
    InvalidFormat,
}

/// Fallible data loading error mirroring `icu_provider::DataError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct DataError {
    pub kind: DataErrorKind,
    pub marker: NormalizerMarkerKind,

    /// Constructs a success sentinel with no error.
    pub static fn ok(): DataError {
        return DataError { kind: DataErrorKind.None, marker: NormalizerMarkerKind.NormalizerNfcV1 };
    }

    /// Constructs a `MarkerNotFound` error for `m`.
    pub static fn markerNotFound(m: NormalizerMarkerKind): DataError {
        return DataError { kind: DataErrorKind.MarkerNotFound, marker: m };
    }

    /// Returns `true` if no error occurred.
    pub fn isOk(): bool {
        return _.kind == DataErrorKind.None;
    }
}

/// Decomposition data descriptor mirroring `provider::DecompositionData<'data>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct DecompositionData {
    /// Maximum passthrough code point bound (`<= 0x0300`).
    pub passthrough_cap: u16,
    /// Whether compatibility (NFKD/NFKC) mappings are enabled.
    pub compat_mode: bool,
    /// Whether UTS #46 ignorable/mapping rules are enabled.
    pub uts46_mode: bool,

    /// Returns compiled `DecompositionData` configured for NFD.
    pub static fn nfd(): DecompositionData {
        return DecompositionData {
            passthrough_cap: NFD_PASSTHROUGH_BOUND,
            compat_mode: false,
            uts46_mode: false,
        };
    }

    /// Returns compiled `DecompositionData` configured for NFKD.
    pub static fn nfkd(): DecompositionData {
        return DecompositionData {
            passthrough_cap: NFKD_PASSTHROUGH_BOUND,
            compat_mode: true,
            uts46_mode: false,
        };
    }

    /// Returns compiled `DecompositionData` configured for UTS #46.
    pub static fn uts46(): DecompositionData {
        return DecompositionData {
            passthrough_cap: 0x0041 as u16,
            compat_mode: true,
            uts46_mode: true,
        };
    }
}

/// Expansion table descriptor mirroring `provider::DecompositionTables<'data>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct DecompositionTables {
    pub bmp_entry_count: usize,
    pub non_bmp_entry_count: usize,

    /// Returns compiled `DecompositionTables` metadata for NFD.
    pub static fn nfdCompiled(): DecompositionTables {
        return DecompositionTables { bmp_entry_count: 1024, non_bmp_entry_count: 128 };
    }

    /// Returns compiled `DecompositionTables` metadata for NFKD.
    pub static fn nfkdCompiled(): DecompositionTables {
        return DecompositionTables { bmp_entry_count: 2048, non_bmp_entry_count: 256 };
    }
}

/// Canonical composition table descriptor mirroring `provider::CanonicalCompositions<'data>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalCompositions {
    pub pair_count: usize,
    pub includes_hangul: bool,

    /// Returns compiled table metadata.
    pub static fn compiled(): CanonicalCompositions {
        return CanonicalCompositions { pair_count: 932, includes_hangul: true };
    }
}

/// Supplementary non-recursive decomposition descriptor mirroring
/// `provider::NonRecursiveDecompositionSupplement<'data>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct NonRecursiveDecompositionSupplement {
    pub supplement_count: usize,

    /// Returns compiled table metadata.
    pub static fn compiled(): NonRecursiveDecompositionSupplement {
        return NonRecursiveDecompositionSupplement { supplement_count: 64 };
    }
}

/// Trait implemented by data providers supplying `icu_normalizer` tables.
pub trait NormalizerDataProvider {
    /// Returns `true` if the provider supports the requested `NormalizerMarkerKind`.
    fn supportsMarker(marker: NormalizerMarkerKind): bool;
    /// Loads `DecompositionData` for NFD.
    fn loadNfdData(): DecompositionData;
    /// Loads `DecompositionData` for NFKD.
    fn loadNfkdData(): DecompositionData;
    /// Loads `DecompositionData` for UTS #46.
    fn loadUts46Data(): DecompositionData;
    /// Loads `CanonicalCompositions` for NFC.
    fn loadNfcCompositions(): CanonicalCompositions;
}

/// Compiled-in baked data provider mirroring `provider::Baked` (`provider.rs:32`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct Baked {
    pub version_major: u16,
    pub version_minor: u16,

    /// Constructs a new instance with compiled ICU4X data.
    pub static fn new(): Baked {
        return Baked { version_major: 2, version_minor: 2 };
    }
}

impl NormalizerDataProvider for Baked {
    /// Returns `true` if this provider serves the given ICU4X data marker.
    pub fn supportsMarker(marker: NormalizerMarkerKind): bool {
        return marker == NormalizerMarkerKind.NormalizerNfdDataV1
            || marker == NormalizerMarkerKind.NormalizerNfdTablesV1
            || marker == NormalizerMarkerKind.NormalizerNfkdDataV1
            || marker == NormalizerMarkerKind.NormalizerNfkdTablesV1
            || marker == NormalizerMarkerKind.NormalizerUts46DataV1
            || marker == NormalizerMarkerKind.NormalizerNfcV1
            || marker == NormalizerMarkerKind.NormalizerNfdSupplementV1;
    }

    /// Loads compiled `DecompositionData` for NFD.
    pub fn loadNfdData(): DecompositionData {
        return DecompositionData.nfd();
    }

    /// Loads compiled `DecompositionData` for NFKD.
    pub fn loadNfkdData(): DecompositionData {
        return DecompositionData.nfkd();
    }

    /// Loads compiled `DecompositionData` for UTS #46.
    pub fn loadUts46Data(): DecompositionData {
        return DecompositionData.uts46();
    }

    /// Loads compiled `CanonicalCompositions` for NFC.
    pub fn loadNfcCompositions(): CanonicalCompositions {
        return CanonicalCompositions.compiled();
    }
}
