// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Unified public exports for `@cap/zerocopy` — 1:1 port of Rust `zerocopy` 0.8.63 (26 submodules).
//
// # Zerocopy
//
// Zerocopy makes zero-cost memory manipulation effortless. We write `unsafe` so you don't have to.
//
// ## Core Traits
// - `TryFromBytes`: Types for which some bit patterns are valid.
// - `FromZeros`: Types for which the all-zero byte sequence is valid.
// - `FromBytes`: Types for which any initialized byte sequence is valid.
// - `IntoBytes`: Types that can be converted to a byte slice without padding UB.
// - `Immutable`: Types with no interior mutability (`UnsafeCell`).
// - `KnownLayout`: Types with statically known sized or slice-DST layout (`DstLayout`).
// - `Unaligned`: Types with alignment requirement 1.
// - `SplitAt`: Slice DSTs supporting element-indexed splitting.
//
// ## Modules
// - `error`: `CastError`, `SizeError`, `AlignmentError`, `ValidityError`, `ConvertError`, `TryCastError`, `TryReadError`, `AllocError`.
// - `byteorder`: `ByteOrder`, `BigEndian`, `LittleEndian`, `NetworkEndian`, `NativeEndian`, `U16`..`U128`, `I16`..`I128`, `F32`, `F64`.
// - `pointer`: `Ptr`, `PtrInner`, `Invariants`, `Aliasing`, `Alignment`, `Validity`, `TransmuteFrom`, `SizeEq`.
// - `wrappers`: `Unalign`, `MaybeUninit`, `ReadOnly`.
// - `macros`: `transmute`, `transmute_ref`, `transmute_mut`, `try_transmute`, `try_transmute_ref`, `try_transmute_mut`, `include_value`.

export * from "./error.cp";
export * from "./util.cp";
export * from "./layout.cp";
export * from "./layout_ext.cp";
export * from "./pointer_invariant.cp";
export * from "./pointer_inner.cp";
export * from "./pointer_ptr.cp";
export * from "./pointer_transmute.cp";
export * from "./byte_slice.cp";
export * from "./traits_core.cp";
export * from "./try_from_bytes.cp";
export * from "./from_zeros_bytes.cp";
export * from "./into_bytes.cp";
export * from "./ref_view.cp";
export * from "./split_at.cp";
export * from "./wrappers.cp";
export * from "./byteorder_core.cp";
export * from "./byteorder_unsigned.cp";
export * from "./byteorder_signed_float.cp";
export * from "./byteorder_ops.cp";
export * from "./macros.cp";
export * from "./util_macros.cp";
export * from "./util_macro_util.cp";
export * from "./impls.cp";
export * from "./impls_atomics_tuples.cp";
export * from "./deprecated.cp";

import * as error_mod from "./error.cp";
import * as byteorder_core_mod from "./byteorder_core.cp";
import * as pointer_ptr_mod from "./pointer_ptr.cp";
import * as wrappers_mod from "./wrappers.cp";
import * as util_mod from "./util.cp";
import * as macros_mod from "./macros.cp";

/// Namespace re-export mirroring `zerocopy::error`.
pub const error = error_mod;
/// Namespace re-export mirroring `zerocopy::byteorder`.
pub const byteorder = byteorder_core_mod;
/// Namespace re-export mirroring `zerocopy::pointer`.
pub const pointer = pointer_ptr_mod;
/// Namespace re-export mirroring `zerocopy::wrappers`.
pub const wrappers = wrappers_mod;
/// Namespace re-export mirroring `zerocopy::util`.
pub const util = util_mod;
/// Namespace re-export mirroring `zerocopy::macros`.
pub const macros = macros_mod;
