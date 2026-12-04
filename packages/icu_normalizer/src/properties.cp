// Source: crates.io/icu_normalizer (icu_normalizer-2.2.0/src/{properties.rs, harfbuzz.rs})
// Raw Unicode property operations (`CanonicalComposition`, `CanonicalDecomposition`,
// `CanonicalCombiningClassMap`) and HarfBuzz trait adapters (`ComposeFunc`,
// `DecomposeFunc`, `CombiningClassFunc`).

import {
    HANGUL_SBASE,
    HANGUL_LBASE,
    HANGUL_VBASE,
    HANGUL_TBASE,
    HANGUL_TCOUNT,
    HANGUL_NCOUNT,
    HANGUL_SCOUNT,
    CanonicalCombiningClass,
    CanonicalCompositions,
    DecompositionData,
    DecompositionTables,
    NonRecursiveDecompositionSupplement,
    DataError,
    Baked,
} from "./provider.cp";

import {
    canonicalCombiningClass,
    hangulComposePair,
    latinCanonicalCompose,
    latinCanonicalDecompose,
    isHangulSyllable,
    isCompositionExclusion,
} from "./tables.cp";

// ============================================================================
// `Decomposed` Result Enum & Struct (`properties.rs:173`)
// ============================================================================

/// Discriminant for the outcome of non-recursive canonical decomposition.
/// Mirrors `icu_normalizer::properties::Decomposed` (`properties.rs:173`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecomposedKind {
    /// The character is its own canonical decomposition.
    Default,
    /// The character decomposes to a single different character.
    Singleton,
    /// The character decomposes to two characters `(first, second)`.
    Expansion,
}

/// The outcome of non-recursive canonical decomposition of a character.
/// Mirrors `icu_normalizer::properties::Decomposed`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct Decomposed {
    pub kind: DecomposedKind,
    pub first: u32,
    pub second: u32,

    /// Constructs `Decomposed::Default`.
    pub static fn defaultSelf(): Decomposed {
        return Decomposed { kind: DecomposedKind.Default, first: 0 as u32, second: 0 as u32 };
    }

    /// Constructs `Decomposed::Singleton(c)`.
    pub static fn singleton(c: u32): Decomposed {
        return Decomposed { kind: DecomposedKind.Singleton, first: c, second: 0 as u32 };
    }

    /// Constructs `Decomposed::Expansion(first, second)`.
    pub static fn expansion(first: u32, second: u32): Decomposed {
        return Decomposed { kind: DecomposedKind.Expansion, first: first, second: second };
    }

    /// Returns `true` if the character did not decompose (`DecomposedKind.Default`).
    pub fn isDefault(): bool {
        return _.kind == DecomposedKind.Default;
    }

    /// Returns `true` if the character decomposed to a single character.
    pub fn isSingleton(): bool {
        return _.kind == DecomposedKind.Singleton;
    }

    /// Returns `true` if the character decomposed to a pair `(first, second)`.
    pub fn isExpansion(): bool {
        return _.kind == DecomposedKind.Expansion;
    }
}

/// Optional composed scalar result returned by `CanonicalComposition::compose`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct ComposedOption {
    pub ok: bool,
    pub value: u32,

    /// Wraps a valid Unicode scalar value.
    pub static fn some(cp: u32): ComposedOption {
        return ComposedOption { ok: true, value: cp };
    }

    /// Returns an empty sentinel indicating no value.
    pub static fn none(): ComposedOption {
        return ComposedOption { ok: false, value: 0 as u32 };
    }
}

// ============================================================================
// HarfBuzz Trait Parity (`icu_normalizer-2.2.0/src/harfbuzz.rs`)
// ============================================================================

/// HarfBuzz canonical composition callback trait.
/// Mirrors `harfbuzz_traits::ComposeFunc` (`harfbuzz.rs:13`).
pub trait ComposeFunc {
    /// Composes `(a, b)` canonically; returns `0` if the pair does not compose.
    fn hbCompose(a: u32, b: u32): u32;
}

/// HarfBuzz non-recursive canonical decomposition callback trait.
/// Mirrors `harfbuzz_traits::DecomposeFunc` (`harfbuzz.rs:34`).
pub trait DecomposeFunc {
    /// Decomposes `ab` non-recursively into `Decomposed`.
    fn hbDecompose(ab: u32): Decomposed;
}

/// HarfBuzz canonical combining class lookup trait.
/// Mirrors `harfbuzz_traits::CombiningClassFunc` (`harfbuzz.rs:59`).
pub trait CombiningClassFunc {
    /// Returns the raw UAX #15 canonical combining class `u8` for `ch`.
    fn hbCombiningClass(ch: u32): u8;
}

// ============================================================================
// `CanonicalCompositionBorrowed` & `CanonicalComposition` (`properties.rs:48`)
// ============================================================================

/// Borrowed version of the raw canonical composition operation.
///
/// Mirrors `icu_normalizer::properties::CanonicalCompositionBorrowed<'a>`.
/// Provided for callers such as HarfBuzz that specifically want access to raw
/// canonical composition for glyph-availability-guided custom normalization.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalCompositionBorrowed {
    pub data: CanonicalCompositions,

    /// Constructs a new `CanonicalCompositionBorrowed` using compiled data.
    pub static fn new(): CanonicalCompositionBorrowed {
        return CanonicalCompositionBorrowed { data: CanonicalCompositions.compiled() };
    }

    /// Cheaply converts `CanonicalCompositionBorrowed` into an owned `CanonicalComposition`.
    pub fn staticToOwned(): CanonicalComposition {
        return CanonicalComposition { data: _.data };
    }

    /// Performs canonical composition (including Hangul) on a pair of characters,
    /// returning `ComposedOption.none()` if they do not compose.
    /// Composition exclusions are taken into account.
    pub fn compose(starter: u32, second: u32): ComposedOption {
        const h = hangulComposePair(starter, second);
        if (h != (0 as u32)) {
            return ComposedOption.some(h);
        }
        const c = latinCanonicalCompose(starter, second);
        if (c != (0 as u32) && !isCompositionExclusion(c)) {
            return ComposedOption.some(c);
        }
        return ComposedOption.none();
    }
}

impl ComposeFunc for CanonicalCompositionBorrowed {
    /// HarfBuzz `ComposeFunc` adapter delegating to canonical composition.
    pub fn hbCompose(a: u32, b: u32): u32 {
        const res = _.compose(a, b);
        if (res.ok) { return res.value; }
        return 0 as u32;
    }
}

/// Owned raw canonical composition table wrapper.
/// Mirrors `icu_normalizer::properties::CanonicalComposition` (`properties.rs:118`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalComposition {
    pub data: CanonicalCompositions,

    /// Constructs a new `CanonicalComposition` using compiled data.
    pub static fn new(): CanonicalComposition {
        return CanonicalComposition { data: CanonicalCompositions.compiled() };
    }

    /// Constructs a new `CanonicalComposition` from a `Baked` provider.
    pub static fn tryNewUnstable(provider: Baked): CanonicalComposition {
        * = provider;
        return CanonicalComposition.new();
    }

    /// Constructs a borrowed view for efficient querying.
    pub fn asBorrowed(): CanonicalCompositionBorrowed {
        return CanonicalCompositionBorrowed { data: _.data };
    }

    /// Performs canonical composition on `(starter, second)`.
    pub fn compose(starter: u32, second: u32): ComposedOption {
        return _.asBorrowed().compose(starter, second);
    }
}

impl ComposeFunc for CanonicalComposition {
    /// HarfBuzz `ComposeFunc` adapter delegating to canonical composition.
    pub fn hbCompose(a: u32, b: u32): u32 {
        return _.asBorrowed().hbCompose(a, b);
    }
}

// ============================================================================
// `CanonicalDecompositionBorrowed` & `CanonicalDecomposition` (`properties.rs:189`)
// ============================================================================

/// Borrowed version of the raw (non-recursive) canonical decomposition operation.
///
/// Mirrors `icu_normalizer::properties::CanonicalDecompositionBorrowed<'a>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalDecompositionBorrowed {
    pub decompositions: DecompositionData,
    pub tables: DecompositionTables,
    pub non_recursive: NonRecursiveDecompositionSupplement,

    /// Constructs from compiled data.
    pub static fn new(): CanonicalDecompositionBorrowed {
        return CanonicalDecompositionBorrowed {
            decompositions: DecompositionData.nfd(),
            tables: DecompositionTables.nfdCompiled(),
            non_recursive: NonRecursiveDecompositionSupplement.compiled(),
        };
    }

    /// Cheaply converts into an owned `CanonicalDecomposition`.
    pub fn staticToOwned(): CanonicalDecomposition {
        return CanonicalDecomposition {
            decompositions: _.decompositions,
            tables: _.tables,
            non_recursive: _.non_recursive,
        };
    }

    /// Performs non-recursive canonical decomposition (including Hangul).
    ///
    /// - Precomposed Hangul `LVT` decomposes non-recursively to `(LV, T)`.
    /// - Precomposed Hangul `LV` decomposes to `(L, V)`.
    /// - Canonical singletons (`U+212B` -> `Å`, `U+2126` -> `Ω`, `U+212A` -> `K`)
    ///   return `Decomposed.singleton(...)`.
    pub fn decompose(c: u32): Decomposed {
        // Hangul non-recursive decomposition (properties.rs:260-275)
        if (isHangulSyllable(c)) {
            const lvt = c - HANGUL_SBASE;
            const t = lvt % HANGUL_TCOUNT;
            if (t == (0 as u32)) {
                const l = lvt / HANGUL_NCOUNT;
                const v = (lvt % HANGUL_NCOUNT) / HANGUL_TCOUNT;
                return Decomposed.expansion(HANGUL_LBASE + l, HANGUL_VBASE + v);
            }
            const lv = c - t;
            return Decomposed.expansion(lv, HANGUL_TBASE + t);
        }

        // Non-recursive canonical singletons
        if (c == (0x212B as u32)) { return Decomposed.singleton(0x00C5 as u32); }
        if (c == (0x2126 as u32)) { return Decomposed.singleton(0x03A9 as u32); }
        if (c == (0x212A as u32)) { return Decomposed.singleton('K' as u32); }

        let buf: [4]u32 = undefined;
        const n = latinCanonicalDecompose(c, buf[0..4]);
        if (n == 1) {
            return Decomposed.singleton(buf[0]);
        }
        if (n == 2) {
            return Decomposed.expansion(buf[0], buf[1]);
        }
        return Decomposed.defaultSelf();
    }
}

impl DecomposeFunc for CanonicalDecompositionBorrowed {
    /// HarfBuzz `DecomposeFunc` adapter delegating to non-recursive decomposition.
    pub fn hbDecompose(ab: u32): Decomposed {
        return _.decompose(ab);
    }
}

/// Owned raw (non-recursive) canonical decomposition table wrapper.
/// Mirrors `icu_normalizer::properties::CanonicalDecomposition` (`properties.rs:441`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalDecomposition {
    pub decompositions: DecompositionData,
    pub tables: DecompositionTables,
    pub non_recursive: NonRecursiveDecompositionSupplement,

    /// Constructs from compiled data.
    pub static fn new(): CanonicalDecomposition {
        return CanonicalDecomposition {
            decompositions: DecompositionData.nfd(),
            tables: DecompositionTables.nfdCompiled(),
            non_recursive: NonRecursiveDecompositionSupplement.compiled(),
        };
    }

    /// Constructs from a `Baked` data provider.
    pub static fn tryNewUnstable(provider: Baked): CanonicalDecomposition {
        * = provider;
        return CanonicalDecomposition.new();
    }

    /// Constructs a borrowed view for efficient querying.
    pub fn asBorrowed(): CanonicalDecompositionBorrowed {
        return CanonicalDecompositionBorrowed {
            decompositions: _.decompositions,
            tables: _.tables,
            non_recursive: _.non_recursive,
        };
    }

    /// Performs non-recursive canonical decomposition of `c`.
    pub fn decompose(c: u32): Decomposed {
        return _.asBorrowed().decompose(c);
    }
}

impl DecomposeFunc for CanonicalDecomposition {
    /// HarfBuzz `DecomposeFunc` adapter delegating to non-recursive decomposition.
    pub fn hbDecompose(ab: u32): Decomposed {
        return _.asBorrowed().hbDecompose(ab);
    }
}

// ============================================================================
// `CanonicalCombiningClassMapBorrowed` & `CanonicalCombiningClassMap` (`properties.rs:530`)
// ============================================================================

/// Borrowed version of a lookup map for the `Canonical_Combining_Class` property.
///
/// Mirrors `icu_normalizer::properties::CanonicalCombiningClassMapBorrowed<'a>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalCombiningClassMapBorrowed {
    pub decompositions: DecompositionData,

    /// Constructs from compiled NFD data.
    pub static fn new(): CanonicalCombiningClassMapBorrowed {
        return CanonicalCombiningClassMapBorrowed { decompositions: DecompositionData.nfd() };
    }

    /// Cheaply converts into an owned `CanonicalCombiningClassMap`.
    pub fn staticToOwned(): CanonicalCombiningClassMap {
        return CanonicalCombiningClassMap { decompositions: _.decompositions };
    }

    /// Looks up the canonical combining class for a Unicode scalar value as `u8`.
    pub fn getU8(c: u32): u8 {
        return canonicalCombiningClass(c);
    }

    /// Looks up the canonical combining class for a 32-bit code point as `u8`.
    pub fn get32U8(c: u32): u8 {
        return canonicalCombiningClass(c);
    }

    /// Looks up the canonical combining class for `c` as `CanonicalCombiningClass`.
    pub fn get(c: u32): CanonicalCombiningClass {
        return CanonicalCombiningClass.fromIcu4cValue(canonicalCombiningClass(c));
    }

    /// Looks up the canonical combining class for a 32-bit code point as `CanonicalCombiningClass`.
    pub fn get32(c: u32): CanonicalCombiningClass {
        return CanonicalCombiningClass.fromIcu4cValue(canonicalCombiningClass(c));
    }

    /// Returns `true` if `c` has `Canonical_Combining_Class == 9` (Virama).
    pub fn isVirama(c: u32): bool {
        return canonicalCombiningClass(c) == (9 as u8);
    }
}

impl CombiningClassFunc for CanonicalCombiningClassMapBorrowed {
    /// HarfBuzz `CombiningClassFunc` adapter returning the UAX #15 CCC.
    pub fn hbCombiningClass(ch: u32): u8 {
        return _.getU8(ch);
    }
}

/// Owned lookup map for the `Canonical_Combining_Class` property.
/// Mirrors `icu_normalizer::properties::CanonicalCombiningClassMap` (`properties.rs:620`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
/// ICU4X `icu_normalizer` data structure.
pub struct CanonicalCombiningClassMap {
    pub decompositions: DecompositionData,

    /// Constructs from compiled NFD data.
    pub static fn new(): CanonicalCombiningClassMap {
        return CanonicalCombiningClassMap { decompositions: DecompositionData.nfd() };
    }

    /// Constructs from a `Baked` data provider.
    pub static fn tryNewUnstable(provider: Baked): CanonicalCombiningClassMap {
        * = provider;
        return CanonicalCombiningClassMap.new();
    }

    /// Constructs a borrowed view for efficient querying.
    pub fn asBorrowed(): CanonicalCombiningClassMapBorrowed {
        return CanonicalCombiningClassMapBorrowed { decompositions: _.decompositions };
    }

    /// Looks up the canonical combining class for `c` as `u8`.
    pub fn getU8(c: u32): u8 {
        return _.asBorrowed().getU8(c);
    }

    /// Looks up the canonical combining class for `c` as `CanonicalCombiningClass`.
    pub fn get(c: u32): CanonicalCombiningClass {
        return _.asBorrowed().get(c);
    }
}

impl CombiningClassFunc for CanonicalCombiningClassMap {
    /// HarfBuzz `CombiningClassFunc` adapter returning the UAX #15 CCC.
    pub fn hbCombiningClass(ch: u32): u8 {
        return _.asBorrowed().hbCombiningClass(ch);
    }
}

/// Validates a `DataError` returned during property construction.
pub fn propertyDataErrorOk(err: DataError): bool {
    return err.isOk();
}
