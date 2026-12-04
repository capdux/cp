// Source: crates.io/half (https://github.com/VoidStarKat/half-rs)
// Port of `half/src/slice.rs` and `half/src/vec.rs`.
// Implements `SealedHalfFloatSlice`, `SealedHalfBitsSlice`, `HalfFloatSliceExt`,
// `HalfBitsSliceExt`, `SealedHalfFloatVec`, `SealedHalfBitsVec`, `HalfFloatVecExt`,
// and `HalfBitsVecExt` for `F16`, `Bf16`, and `u16` slices and vectors.

import { Vec } from "cap:collections";
import { F16 } from "./binary16.cp";
import { Bf16 } from "./bfloat.cp";
import {
    f32_to_f16,
    f64_to_f16,
    f16_to_f32,
    f16_to_f64,
    f32_to_f16_slice,
    f16_to_f32_slice,
    f64_to_f16_slice,
    f16_to_f64_slice,
} from "./binary16_convert.cp";
import {
    f32_to_bf16,
    f64_to_bf16,
    bf16_to_f32,
    bf16_to_f64,
    f32_to_bf16_slice,
    bf16_to_f32_slice,
    f64_to_bf16_slice,
    bf16_to_f64_slice,
} from "./bfloat_convert.cp";

// ============================================================================
// Sealed Slice Traits (mirrors `half/src/slice.rs`)
// ============================================================================

/// Sealed marker trait for `[f16]` and `[bf16]` slices.
///
/// Mirrors `half::slice::private::SealedHalfFloatSlice`.
pub trait SealedHalfFloatSlice {
    /// Return slice length.
    fn sealed_slice_len(): usize;
}

/// Sealed marker trait for `[u16]` bit slices.
///
/// Mirrors `half::slice::private::SealedHalfBitsSlice`.
pub trait SealedHalfBitsSlice {
    /// Return raw `u16` slice length.
    fn sealed_bits_slice_len(): usize;
}

/// Extensions to `[f16]` and `[bf16]` slices to support conversion and reinterpret operations.
///
/// Mirrors `half::slice::HalfFloatSliceExt`.
pub trait HalfFloatSliceExt {
    /// Convert all elements of `src: []const f32` into half-precision values in `self`.
    fn convert_from_f32_slice(*_, src: []const f32): usize;
    /// Convert all elements of `src: []const f64` into half-precision values in `self`.
    fn convert_from_f64_slice(*_, src: []const f64): usize;
    /// Convert all half-precision elements of `self` into `dst: []f32`.
    fn convert_to_f32_slice(dst: []f32): usize;
    /// Convert all half-precision elements of `self` into `dst: []f64`.
    fn convert_to_f64_slice(dst: []f64): usize;
    /// Reinterpret slice elements into a `u16` destination buffer (bit-exact).
    fn copy_bits_to_u16_slice(dst: []u16): usize;
}

/// Extensions to `[u16]` slices to support reinterpret operations to `[F16]` or `[Bf16]`.
///
/// Mirrors `half::slice::HalfBitsSliceExt`.
pub trait HalfBitsSliceExt {
    /// Reinterpret raw `u16` bits into an `F16` destination slice.
    fn reinterpret_to_f16_slice(dst: []F16): usize;
    /// Reinterpret raw `u16` bits into a `Bf16` destination slice.
    fn reinterpret_to_bf16_slice(dst: []Bf16): usize;
}

// ============================================================================
// Slice Wrapper Types Implementing Slice Extension Traits
// ============================================================================

/// Mutable slice wrapper over `[]F16` implementing `HalfFloatSliceExt` and `SealedHalfFloatSlice`.
pub struct F16Slice {
    pub data: []F16,

    /// Wrap an existing mutable `[]F16` slice.
    pub static fn new(data: []F16): F16Slice {
        return F16Slice { data: data };
    }

    /// Return the number of `F16` elements in the slice.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Return `true` if the slice has length 0.
    pub fn is_empty(): bool {
        return _.data.len == 0;
    }

    /// Convert all `F16` elements into a new `Vec<f32>` (mirrors `HalfFloatSliceExt::to_f32_vec`).
    @cfg(FEATURE_ALLOC)
    pub fn to_f32_vec(): Vec<f32> {
        let out: Vec<f32> = Vec<f32>.init();
        let i: usize = 0;
        while (i < _.data.len) {
            out.push(_.data[i].to_f32());
            i += 1;
        }
        return out;
    }

    /// Convert all `F16` elements into a new `Vec<f64>` (mirrors `HalfFloatSliceExt::to_f64_vec`).
    @cfg(FEATURE_ALLOC)
    pub fn to_f64_vec(): Vec<f64> {
        let out: Vec<f64> = Vec<f64>.init();
        let i: usize = 0;
        while (i < _.data.len) {
            out.push(_.data[i].to_f64());
            i += 1;
        }
        return out;
    }
}

impl SealedHalfFloatSlice for F16Slice {
    fn sealed_slice_len(): usize {
        return _.data.len;
    }
}

impl HalfFloatSliceExt for F16Slice {
    fn convert_from_f32_slice(*_, src: []const f32): usize {
        const n: usize = if (_.data.len < src.len) _.data.len else src.len;
        let i: usize = 0;
        while (i < n) {
            _.data[i] = F16.from_f32(src[i]);
            i += 1;
        }
        return n;
    }

    fn convert_from_f64_slice(*_, src: []const f64): usize {
        const n: usize = if (_.data.len < src.len) _.data.len else src.len;
        let i: usize = 0;
        while (i < n) {
            _.data[i] = F16.from_f64(src[i]);
            i += 1;
        }
        return n;
    }

    fn convert_to_f32_slice(dst: []f32): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[i].to_f32();
            i += 1;
        }
        return n;
    }

    fn convert_to_f64_slice(dst: []f64): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[i].to_f64();
            i += 1;
        }
        return n;
    }

    fn copy_bits_to_u16_slice(dst: []u16): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[i].bits;
            i += 1;
        }
        return n;
    }
}

/// Mutable slice wrapper over `[]Bf16` implementing `HalfFloatSliceExt` and `SealedHalfFloatSlice`.
pub struct Bf16Slice {
    pub data: []Bf16,

    /// Wrap an existing mutable `[]Bf16` slice.
    pub static fn new(data: []Bf16): Bf16Slice {
        return Bf16Slice { data: data };
    }

    /// Return the number of `Bf16` elements in the slice.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Return `true` if the slice has length 0.
    pub fn is_empty(): bool {
        return _.data.len == 0;
    }

    /// Convert all `Bf16` elements into a new `Vec<f32>` (mirrors `HalfFloatSliceExt::to_f32_vec`).
    @cfg(FEATURE_ALLOC)
    pub fn to_f32_vec(): Vec<f32> {
        let out: Vec<f32> = Vec<f32>.init();
        let i: usize = 0;
        while (i < _.data.len) {
            out.push(_.data[i].to_f32());
            i += 1;
        }
        return out;
    }

    /// Convert all `Bf16` elements into a new `Vec<f64>` (mirrors `HalfFloatSliceExt::to_f64_vec`).
    @cfg(FEATURE_ALLOC)
    pub fn to_f64_vec(): Vec<f64> {
        let out: Vec<f64> = Vec<f64>.init();
        let i: usize = 0;
        while (i < _.data.len) {
            out.push(_.data[i].to_f64());
            i += 1;
        }
        return out;
    }
}

impl SealedHalfFloatSlice for Bf16Slice {
    fn sealed_slice_len(): usize {
        return _.data.len;
    }
}

impl HalfFloatSliceExt for Bf16Slice {
    fn convert_from_f32_slice(*_, src: []const f32): usize {
        const n: usize = if (_.data.len < src.len) _.data.len else src.len;
        let i: usize = 0;
        while (i < n) {
            _.data[i] = Bf16.from_f32(src[i]);
            i += 1;
        }
        return n;
    }

    fn convert_from_f64_slice(*_, src: []const f64): usize {
        const n: usize = if (_.data.len < src.len) _.data.len else src.len;
        let i: usize = 0;
        while (i < n) {
            _.data[i] = Bf16.from_f64(src[i]);
            i += 1;
        }
        return n;
    }

    fn convert_to_f32_slice(dst: []f32): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[i].to_f32();
            i += 1;
        }
        return n;
    }

    fn convert_to_f64_slice(dst: []f64): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[i].to_f64();
            i += 1;
        }
        return n;
    }

    fn copy_bits_to_u16_slice(dst: []u16): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = _.data[i].bits;
            i += 1;
        }
        return n;
    }
}

/// Slice wrapper over `[]const u16` implementing `HalfBitsSliceExt` and `SealedHalfBitsSlice`.
pub struct U16BitsSlice {
    pub data: []const u16,

    /// Wrap an existing `[]const u16` bit slice.
    pub static fn new(data: []const u16): U16BitsSlice {
        return U16BitsSlice { data: data };
    }

    /// Return the number of `u16` elements.
    pub fn len(): usize {
        return _.data.len;
    }
}

impl SealedHalfBitsSlice for U16BitsSlice {
    fn sealed_bits_slice_len(): usize {
        return _.data.len;
    }
}

impl HalfBitsSliceExt for U16BitsSlice {
    fn reinterpret_to_f16_slice(dst: []F16): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = F16.from_bits(_.data[i]);
            i += 1;
        }
        return n;
    }

    fn reinterpret_to_bf16_slice(dst: []Bf16): usize {
        const n: usize = if (_.data.len < dst.len) _.data.len else dst.len;
        let i: usize = 0;
        while (i < n) {
            dst[i] = Bf16.from_bits(_.data[i]);
            i += 1;
        }
        return n;
    }
}

// ============================================================================
// Sealed Vec Traits & Vec Wrappers (mirrors `half/src/vec.rs`)
// ============================================================================

/// Sealed marker trait for `Vec<F16>` and `Vec<Bf16>`.
///
/// Mirrors `half::vec::private::SealedHalfFloatVec`.
pub trait SealedHalfFloatVec {
    /// Return vector length.
    fn sealed_vec_len(): usize;
}

/// Sealed marker trait for `Vec<u16>`.
///
/// Mirrors `half::vec::private::SealedHalfBitsVec`.
pub trait SealedHalfBitsVec {
    /// Return raw `u16` vector length.
    fn sealed_bits_vec_len(): usize;
}

/// Extensions to `Vec<F16>` and `Vec<Bf16>` to support reinterpret and batch operations.
///
/// Mirrors `half::vec::HalfFloatVecExt`.
pub trait HalfFloatVecExt {
    /// Reinterpret half-precision elements into a `Vec<u16>` of raw bit patterns.
    fn reinterpret_into_bits(): Vec<u16>;
    /// Convert all elements into a `Vec<f32>`.
    fn vec_to_f32(): Vec<f32>;
    /// Convert all elements into a `Vec<f64>`.
    fn vec_to_f64(): Vec<f64>;
}

/// Extensions to `Vec<u16>` to support reinterpret operations to `Vec<F16>` / `Vec<Bf16>`.
///
/// Mirrors `half::vec::HalfBitsVecExt`.
pub trait HalfBitsVecExt {
    /// Reinterpret `Vec<u16>` bits into `Vec<F16>`.
    fn reinterpret_into_f16(): Vec<F16>;
    /// Reinterpret `Vec<u16>` bits into `Vec<Bf16>`.
    fn reinterpret_into_bf16(): Vec<Bf16>;
}

/// Owned `Vec<F16>` wrapper implementing `HalfFloatVecExt` and `SealedHalfFloatVec`.
pub struct F16Vec {
    pub items: Vec<F16>,

    /// Construct an empty `F16Vec`.
    pub static fn new(): F16Vec {
        return F16Vec { items: Vec<F16>.init() };
    }

    /// Convert a slice of `f32` values into a new `F16Vec` (mirrors `HalfFloatVecExt::from_f32_slice`).
    pub static fn from_f32_slice(slice: []const f32): F16Vec {
        let v: Vec<F16> = Vec<F16>.init();
        let i: usize = 0;
        while (i < slice.len) {
            v.push(F16.from_f32(slice[i]));
            i += 1;
        }
        return F16Vec { items: v };
    }

    /// Convert a slice of `f64` values into a new `F16Vec` (mirrors `HalfFloatVecExt::from_f64_slice`).
    pub static fn from_f64_slice(slice: []const f64): F16Vec {
        let v: Vec<F16> = Vec<F16>.init();
        let i: usize = 0;
        while (i < slice.len) {
            v.push(F16.from_f64(slice[i]));
            i += 1;
        }
        return F16Vec { items: v };
    }

    /// Return the number of elements.
    pub fn len(): usize {
        return _.items.asSlice().len;
    }

    /// Release backing storage.
    pub fn deinit(*_) {
        _.items.deinit();
    }
}

impl SealedHalfFloatVec for F16Vec {
    fn sealed_vec_len(): usize {
        return _.items.asSlice().len;
    }
}

impl HalfFloatVecExt for F16Vec {
    fn reinterpret_into_bits(): Vec<u16> {
        let out: Vec<u16> = Vec<u16>.init();
        const s: []const F16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(s[i].bits);
            i += 1;
        }
        return out;
    }

    fn vec_to_f32(): Vec<f32> {
        let out: Vec<f32> = Vec<f32>.init();
        const s: []const F16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(s[i].to_f32());
            i += 1;
        }
        return out;
    }

    fn vec_to_f64(): Vec<f64> {
        let out: Vec<f64> = Vec<f64>.init();
        const s: []const F16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(s[i].to_f64());
            i += 1;
        }
        return out;
    }
}

/// Owned `Vec<Bf16>` wrapper implementing `HalfFloatVecExt` and `SealedHalfFloatVec`.
pub struct Bf16Vec {
    pub items: Vec<Bf16>,

    /// Construct an empty `Bf16Vec`.
    pub static fn new(): Bf16Vec {
        return Bf16Vec { items: Vec<Bf16>.init() };
    }

    /// Convert a slice of `f32` values into a new `Bf16Vec` (mirrors `HalfFloatVecExt::from_f32_slice`).
    pub static fn from_f32_slice(slice: []const f32): Bf16Vec {
        let v: Vec<Bf16> = Vec<Bf16>.init();
        let i: usize = 0;
        while (i < slice.len) {
            v.push(Bf16.from_f32(slice[i]));
            i += 1;
        }
        return Bf16Vec { items: v };
    }

    /// Convert a slice of `f64` values into a new `Bf16Vec` (mirrors `HalfFloatVecExt::from_f64_slice`).
    pub static fn from_f64_slice(slice: []const f64): Bf16Vec {
        let v: Vec<Bf16> = Vec<Bf16>.init();
        let i: usize = 0;
        while (i < slice.len) {
            v.push(Bf16.from_f64(slice[i]));
            i += 1;
        }
        return Bf16Vec { items: v };
    }

    /// Return the number of elements.
    pub fn len(): usize {
        return _.items.asSlice().len;
    }

    /// Release backing storage.
    pub fn deinit(*_) {
        _.items.deinit();
    }
}

impl SealedHalfFloatVec for Bf16Vec {
    fn sealed_vec_len(): usize {
        return _.items.asSlice().len;
    }
}

impl HalfFloatVecExt for Bf16Vec {
    fn reinterpret_into_bits(): Vec<u16> {
        let out: Vec<u16> = Vec<u16>.init();
        const s: []const Bf16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(s[i].bits);
            i += 1;
        }
        return out;
    }

    fn vec_to_f32(): Vec<f32> {
        let out: Vec<f32> = Vec<f32>.init();
        const s: []const Bf16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(s[i].to_f32());
            i += 1;
        }
        return out;
    }

    fn vec_to_f64(): Vec<f64> {
        let out: Vec<f64> = Vec<f64>.init();
        const s: []const Bf16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(s[i].to_f64());
            i += 1;
        }
        return out;
    }
}

/// Owned `Vec<u16>` wrapper implementing `HalfBitsVecExt` and `SealedHalfBitsVec`.
pub struct U16BitsVec {
    pub items: Vec<u16>,

    /// Construct an empty `U16BitsVec`.
    pub static fn new(): U16BitsVec {
        return U16BitsVec { items: Vec<u16>.init() };
    }

    /// Construct from a slice of raw `u16` bits.
    pub static fn from_slice(src: []const u16): U16BitsVec {
        let v: Vec<u16> = Vec<u16>.init();
        let i: usize = 0;
        while (i < src.len) {
            v.push(src[i]);
            i += 1;
        }
        return U16BitsVec { items: v };
    }

    /// Return the number of elements.
    pub fn len(): usize {
        return _.items.asSlice().len;
    }

    /// Release backing storage.
    pub fn deinit(*_) {
        _.items.deinit();
    }
}

impl SealedHalfBitsVec for U16BitsVec {
    fn sealed_bits_vec_len(): usize {
        return _.items.asSlice().len;
    }
}

impl HalfBitsVecExt for U16BitsVec {
    fn reinterpret_into_f16(): Vec<F16> {
        let out: Vec<F16> = Vec<F16>.init();
        const s: []const u16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(F16.from_bits(s[i]));
            i += 1;
        }
        return out;
    }

    fn reinterpret_into_bf16(): Vec<Bf16> {
        let out: Vec<Bf16> = Vec<Bf16>.init();
        const s: []const u16 = _.items.asSlice();
        let i: usize = 0;
        while (i < s.len) {
            out.push(Bf16.from_bits(s[i]));
            i += 1;
        }
        return out;
    }
}

// ============================================================================
// Free Slice Conversion Helpers (direct zero-overhead slice APIs)
// ============================================================================

/// Batch convert `src: []const f32` into `dst: []F16`. Returns number of elements converted.
pub fn convert_f32_slice_to_f16(src: []const f32, dst: []F16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = F16.from_bits(f32_to_f16(src[i]));
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const F16` into `dst: []f32`. Returns number of elements converted.
pub fn convert_f16_slice_to_f32(src: []const F16, dst: []f32): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = f16_to_f32(src[i].bits);
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const f64` into `dst: []F16`. Returns number of elements converted.
pub fn convert_f64_slice_to_f16(src: []const f64, dst: []F16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = F16.from_bits(f64_to_f16(src[i]));
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const F16` into `dst: []f64`. Returns number of elements converted.
pub fn convert_f16_slice_to_f64(src: []const F16, dst: []f64): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = f16_to_f64(src[i].bits);
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const f32` into `dst: []Bf16`. Returns number of elements converted.
pub fn convert_f32_slice_to_bf16(src: []const f32, dst: []Bf16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = Bf16.from_bits(f32_to_bf16(src[i]));
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const Bf16` into `dst: []f32`. Returns number of elements converted.
pub fn convert_bf16_slice_to_f32(src: []const Bf16, dst: []f32): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = bf16_to_f32(src[i].bits);
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const f64` into `dst: []Bf16`. Returns number of elements converted.
pub fn convert_f64_slice_to_bf16(src: []const f64, dst: []Bf16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = Bf16.from_bits(f64_to_bf16(src[i]));
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const Bf16` into `dst: []f64`. Returns number of elements converted.
pub fn convert_bf16_slice_to_f64(src: []const Bf16, dst: []f64): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    let i: usize = 0;
    while (i < n) {
        dst[i] = bf16_to_f64(src[i].bits);
        i += 1;
    }
    return n;
}

/// Batch convert `src: []const f32` into raw `u16` IEEE 754 binary16 bits using chunked kernel.
pub fn convert_f32_slice_to_f16_bits(src: []const f32, dst: []u16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    f32_to_f16_slice(src[0..n], dst[0..n]);
    return n;
}

/// Batch convert raw `u16` IEEE 754 binary16 bits into `dst: []f32` using chunked kernel.
pub fn convert_f16_bits_slice_to_f32(src: []const u16, dst: []f32): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    f16_to_f32_slice(src[0..n], dst[0..n]);
    return n;
}

/// Batch convert `src: []const f64` into raw `u16` IEEE 754 binary16 bits using chunked kernel.
pub fn convert_f64_slice_to_f16_bits(src: []const f64, dst: []u16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    f64_to_f16_slice(src[0..n], dst[0..n]);
    return n;
}

/// Batch convert raw `u16` IEEE 754 binary16 bits into `dst: []f64` using chunked kernel.
pub fn convert_f16_bits_slice_to_f64(src: []const u16, dst: []f64): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    f16_to_f64_slice(src[0..n], dst[0..n]);
    return n;
}

/// Batch convert `src: []const f32` into raw `u16` bfloat16 bits.
pub fn convert_f32_slice_to_bf16_bits(src: []const f32, dst: []u16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    f32_to_bf16_slice(src[0..n], dst[0..n]);
    return n;
}

/// Batch convert raw `u16` bfloat16 bits into `dst: []f32`.
pub fn convert_bf16_bits_slice_to_f32(src: []const u16, dst: []f32): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    bf16_to_f32_slice(src[0..n], dst[0..n]);
    return n;
}

/// Batch convert `src: []const f64` into raw `u16` bfloat16 bits.
pub fn convert_f64_slice_to_bf16_bits(src: []const f64, dst: []u16): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    f64_to_bf16_slice(src[0..n], dst[0..n]);
    return n;
}

/// Batch convert raw `u16` bfloat16 bits into `dst: []f64`.
pub fn convert_bf16_bits_slice_to_f64(src: []const u16, dst: []f64): usize {
    const n: usize = if (src.len < dst.len) src.len else dst.len;
    bf16_to_f64_slice(src[0..n], dst[0..n]);
    return n;
}
