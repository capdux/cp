// Source: crates.io/icu_normalizer (icu_normalizer-2.2.0/src/lib.rs)
// @cap/icu-normalizer — Zero-allocation UAX #15 Unicode NFC/NFD/NFKC/NFKD & UTS #46 normalizer.

/// Normalizing text into Unicode Normalization Forms (1:1 CP port of ICU4X `icu_normalizer` 2.2.0).
///
/// ## Functionality
///
/// - **UAX #15 Normalization**: Full NFC, NFD, NFKC, and NFKD normalization across known-well-formed
///   UTF-8 (`string`), potentially-ill-formed UTF-8 (`[]const u8`), potentially-ill-formed UTF-16
///   (`[]const u16`), and streaming `DecompositionIter` / `CompositionIter`.
/// - **UTS #46 (`uts46.cp`)**: Mapping, normalization, virama detection, and validation for IDNA
///   (`Uts46MapperBorrowed`, `Uts46Mapper`).
/// - **Raw Properties & HarfBuzz (`properties.cp`)**: `CanonicalComposition`, `CanonicalDecomposition`,
///   `CanonicalCombiningClassMap`, and `ComposeFunc` / `DecomposeFunc` / `CombiningClassFunc` traits.
/// - **Data Provider (`provider.cp`)**: `Baked`, `DecompositionData`, `DecompositionTables`,
///   `CanonicalCompositions`, `NonRecursiveDecompositionSupplement`, and all 7 singleton data markers.
///
/// ## Migrated Rust `macro_rules!`
///
/// 1. `ccc!` → `CanonicalCombiningClass` + `cccNotReordered()`, `cccVirama()`, `cccAbove()`, etc.
/// 2. `composing_normalize_to!` → `composingNormalizeToStr`, `composingNormalizeToUtf8`, `composingNormalizeToUtf16`
/// 3. `decomposing_normalize_to!` → `decomposingNormalizeToStr`, `decomposingNormalizeToUtf8`, `decomposingNormalizeToUtf16`
/// 4. `normalizer_methods!` → `isNormalized`, `isNormalizedUpTo`, `splitNormalized`, `isNormalizedUtf8*`, `isNormalizedUtf16*`
///
/// ## Modules
///
/// - `provider.cp`: Constants, `@cfg` feature gates, `CanonicalCombiningClass`, trie value helpers, provider structs
/// - `tables.cp`: UTF-8/UTF-16 codecs, CCC table, Hangul Jamo, Latin/Greek/Cyrillic & compatibility tables, `canonicalOrder`
/// - `properties.cp`: `Decomposed`, `CanonicalComposition*`, `CanonicalDecomposition*`, `CanonicalCombiningClassMap*`, HarfBuzz traits
/// - `normalizer.cp`: `IsNormalizedSink*`, `DecompositionIter`, `CompositionIter`, `DecomposingNormalizer*`, `ComposingNormalizer*`, top-level APIs
/// - `uts46.cp`: `Uts46Status`, `Uts46MapperBorrowed`, `Uts46Mapper`

export * from "./provider.cp";
export * from "./tables.cp";
export * from "./properties.cp";
export * from "./normalizer.cp";
export * from "./uts46.cp";
