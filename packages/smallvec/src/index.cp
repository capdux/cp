// Source: crates.io/smallvec (smallvec-1.15.1/src/lib.rs)
// @cap/smallvec — Zero-heap inline stack vector with 1:1 Rust `smallvec` 1.15.1 parity.

/// Small vectors in various sizes. These store a certain number of elements inline, and fall back
/// to the heap for larger allocations in upstream Rust; in CP `@cap/smallvec` provides zero-heap
/// inline stack vectors (`SmallVecU64`, `SmallVecU8`, `SmallVecU32`, `SmallVecI64`, `SmallVecI32`,
/// `SmallVecF64`) with deterministic layout, `O(1)` push/pop/swapRemove, draining & consuming
/// double-ended iterators, and full Rust `smallvec` 1.15.1 API parity.
///
/// ## `no_std` support
///
/// By default, `smallvec` does not depend on `std`. Optional feature mirrors (`write`, `serde`,
/// `union`, `const_generics`, `const_new`, `drain_filter`, `drain_keep_rest`, `specialization`,
/// `may_dangle`, `malloc_size_of`, `arbitrary`, `impl_bincode`) are exposed via `@cfg(feature = "...")`
/// and corresponding CP modules.
///
/// ## Migrated Rust `macro_rules!`
///
/// 1. `smallvec!` → `smallvecU64Empty`, `smallvecU64Repeat`, `smallvecU64From`, `smallvecU64Of1..Of8`,
///    `smallvecU8Empty`, `smallvecU8Repeat`, `smallvecU8From`, `smallvecU8Of4`, `smallvecU32*`, `smallvecI64*`
/// 2. `smallvec_inline!` → `smallvecInlineU64`, `smallvecInlineU64Repeat`, `smallvecInlineU8`,
///    `smallvecInlineU8Repeat`, `smallvecInlineU32`, `smallvecInlineI64`, `smallvecInlineF64`
/// 3. `debug_unreachable!` → `debugUnreachable`, `debugUnreachableMsg`
/// 4. `impl_array!` → `SmallArraySpec`, `standardArraySizeAt`, `isStandardArraySize`, `nextStandardArraySize`
///
/// ## Modules
///
/// - `types.cp`: Core constants, `AllocLayout`, `CollectionAllocErr`, `IndexRange`, `SizeHint`,
///   `SmallVecHeader`, `SetLenOnDrop`, `Array` / `ExtendFromSlice*` / `ToSmallVecInfo` / `SpecFromSlice` traits
/// - `vec_core.cp`: `SmallVecU64` (64 inline `u64`) and `SmallVecU8` (256 inline `u8`)
/// - `vec_numeric.cp`: `SmallVecU32`, `SmallVecI64`, `SmallVecI32`, `SmallVecF64`
/// - `iterators.cp`: `DrainU64/U8/U32`, `DrainFilterU64/U8` (with `keepRest`), `IntoIterU64/U8/U32/I64/F64`
/// - `ext.cp`: Migrated `smallvec!` / `smallvec_inline!`, `SmallVecWrite`, `SmallVecMallocSize`,
///   `bincode` codec, `serde` JSON visitor, `arbitrary` unstructured generator, `ToSmallVec` / `SpecFrom`

export * from "./types.cp";
export * from "./vec_core.cp";
export * from "./vec_numeric.cp";
export * from "./iterators.cp";
export * from "./ext.cp";
