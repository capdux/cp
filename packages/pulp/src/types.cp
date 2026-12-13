// Portable SIMD scalar masks, complex numbers, and 128/256/512-bit vector register types.
// Port of crates.io/pulp/src/lib.rs core types.

/// 8-bit SIMD lane mask (`0` = false, `0xFF` = true).
pub struct M8 {
    pub raw: u8,

    pub static fn new(b: bool): M8 {
        return M8 { raw: if (b) { 0xFF } else { 0 } };
    }

    pub static fn fromBits(raw: u8): M8 {
        return M8 { raw: raw };
    }

    pub fn isValid(): bool {
        return _.raw != 0;
    }

    pub fn not(): M8 {
        return M8 { raw: ~_.raw };
    }

    pub fn bitAnd(other: M8): M8 {
        return M8 { raw: _.raw & other.raw };
    }

    pub fn bitOr(other: M8): M8 {
        return M8 { raw: _.raw | other.raw };
    }

    pub fn bitXor(other: M8): M8 {
        return M8 { raw: _.raw ^ other.raw };
    }

    pub fn eq(other: M8): bool {
        return _.raw == other.raw;
    }
}

/// 16-bit SIMD lane mask (`0` = false, `0xFFFF` = true).
pub struct M16 {
    pub raw: u16,

    pub static fn new(b: bool): M16 {
        return M16 { raw: if (b) { 0xFFFF } else { 0 } };
    }

    pub static fn fromBits(raw: u16): M16 {
        return M16 { raw: raw };
    }

    pub fn isValid(): bool {
        return _.raw != 0;
    }

    pub fn not(): M16 {
        return M16 { raw: ~_.raw };
    }

    pub fn bitAnd(other: M16): M16 {
        return M16 { raw: _.raw & other.raw };
    }

    pub fn bitOr(other: M16): M16 {
        return M16 { raw: _.raw | other.raw };
    }

    pub fn bitXor(other: M16): M16 {
        return M16 { raw: _.raw ^ other.raw };
    }

    pub fn eq(other: M16): bool {
        return _.raw == other.raw;
    }
}

/// 32-bit SIMD lane mask (`0` = false, `0xFFFFFFFF` = true).
pub struct M32 {
    pub raw: u32,

    pub static fn new(b: bool): M32 {
        return M32 { raw: if (b) { 0xFFFFFFFF } else { 0 } };
    }

    pub static fn fromBits(raw: u32): M32 {
        return M32 { raw: raw };
    }

    pub fn isValid(): bool {
        return _.raw != 0;
    }

    pub fn not(): M32 {
        return M32 { raw: ~_.raw };
    }

    pub fn bitAnd(other: M32): M32 {
        return M32 { raw: _.raw & other.raw };
    }

    pub fn bitOr(other: M32): M32 {
        return M32 { raw: _.raw | other.raw };
    }

    pub fn bitXor(other: M32): M32 {
        return M32 { raw: _.raw ^ other.raw };
    }

    pub fn eq(other: M32): bool {
        return _.raw == other.raw;
    }
}

/// 64-bit SIMD lane mask (`0` = false, `0xFFFFFFFFFFFFFFFF` = true).
pub struct M64 {
    pub raw: u64,

    pub static fn new(b: bool): M64 {
        return M64 { raw: if (b) { 0xFFFFFFFFFFFFFFFF } else { 0 } };
    }

    pub static fn fromBits(raw: u64): M64 {
        return M64 { raw: raw };
    }

    pub fn isValid(): bool {
        return _.raw != 0;
    }

    pub fn not(): M64 {
        return M64 { raw: ~_.raw };
    }

    pub fn bitAnd(other: M64): M64 {
        return M64 { raw: _.raw & other.raw };
    }

    pub fn bitOr(other: M64): M64 {
        return M64 { raw: _.raw | other.raw };
    }

    pub fn bitXor(other: M64): M64 {
        return M64 { raw: _.raw ^ other.raw };
    }

    pub fn eq(other: M64): bool {
        return _.raw == other.raw;
    }
}

/// Complex 32-bit floating-point number (`re + i * im`).
pub struct C32 {
    pub re: f32,
    pub im: f32,

    pub static fn new(re: f32, im: f32): C32 {
        return C32 { re: re, im: im };
    }

    pub static fn zero(): C32 {
        return C32 { re: 0.0, im: 0.0 };
    }

    pub static fn one(): C32 {
        return C32 { re: 1.0, im: 0.0 };
    }

    pub fn add(other: C32): C32 {
        return C32 { re: _.re + other.re, im: _.im + other.im };
    }

    pub fn sub(other: C32): C32 {
        return C32 { re: _.re - other.re, im: _.im - other.im };
    }

    pub fn neg(): C32 {
        return C32 { re: -_.re, im: -_.im };
    }

    pub fn conj(): C32 {
        return C32 { re: _.re, im: -_.im };
    }

    pub fn mul(other: C32): C32 {
        return C32 {
            re: _.re * other.re - _.im * other.im,
            im: _.re * other.im + _.im * other.re,
        };
    }

    pub fn conjMul(other: C32): C32 {
        return C32 {
            re: _.re * other.re + _.im * other.im,
            im: _.re * other.im - _.im * other.re,
        };
    }

    pub fn mulAdd(b: C32, acc: C32): C32 {
        return _.mul(b).add(acc);
    }

    pub fn conjMulAdd(b: C32, acc: C32): C32 {
        return _.conjMul(b).add(acc);
    }

    pub fn normSqr(): f32 {
        return _.re * _.re + _.im * _.im;
    }

    pub fn scale(s: f32): C32 {
        return C32 { re: _.re * s, im: _.im * s };
    }

    pub fn eq(other: C32): bool {
        return _.re == other.re && _.im == other.im;
    }
}

/// Complex 64-bit floating-point number (`re + i * im`).
pub struct C64 {
    pub re: f64,
    pub im: f64,

    pub static fn new(re: f64, im: f64): C64 {
        return C64 { re: re, im: im };
    }

    pub static fn zero(): C64 {
        return C64 { re: 0.0, im: 0.0 };
    }

    pub static fn one(): C64 {
        return C64 { re: 1.0, im: 0.0 };
    }

    pub fn add(other: C64): C64 {
        return C64 { re: _.re + other.re, im: _.im + other.im };
    }

    pub fn sub(other: C64): C64 {
        return C64 { re: _.re - other.re, im: _.im - other.im };
    }

    pub fn neg(): C64 {
        return C64 { re: -_.re, im: -_.im };
    }

    pub fn conj(): C64 {
        return C64 { re: _.re, im: -_.im };
    }

    pub fn mul(other: C64): C64 {
        return C64 {
            re: _.re * other.re - _.im * other.im,
            im: _.re * other.im + _.im * other.re,
        };
    }

    pub fn conjMul(other: C64): C64 {
        return C64 {
            re: _.re * other.re + _.im * other.im,
            im: _.re * other.im - _.im * other.re,
        };
    }

    pub fn mulAdd(b: C64, acc: C64): C64 {
        return _.mul(b).add(acc);
    }

    pub fn conjMulAdd(b: C64, acc: C64): C64 {
        return _.conjMul(b).add(acc);
    }

    pub fn normSqr(): f64 {
        return _.re * _.re + _.im * _.im;
    }

    pub fn scale(s: f64): C64 {
        return C64 { re: _.re * s, im: _.im * s };
    }

    pub fn eq(other: C64): bool {
        return _.re == other.re && _.im == other.im;
    }
}

pub struct U8x16 {
    pub v: [16]u8,

    pub static fn zero(): U8x16 {
        return U8x16 { v: [0; 16] };
    }

    pub static fn splat(x: u8): U8x16 {
        return U8x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]u8): U8x16 {
        return U8x16 { v: arr };
    }

    pub static fn loadSlice(src: []const u8): U8x16 {
        let out = U8x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u8) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U8x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I8x16 {
    pub v: [16]i8,

    pub static fn zero(): I8x16 {
        return I8x16 { v: [0; 16] };
    }

    pub static fn splat(x: i8): I8x16 {
        return I8x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]i8): I8x16 {
        return I8x16 { v: arr };
    }

    pub static fn loadSlice(src: []const i8): I8x16 {
        let out = I8x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i8) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I8x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U16x8 {
    pub v: [8]u16,

    pub static fn zero(): U16x8 {
        return U16x8 { v: [0; 8] };
    }

    pub static fn splat(x: u16): U16x8 {
        return U16x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]u16): U16x8 {
        return U16x8 { v: arr };
    }

    pub static fn loadSlice(src: []const u16): U16x8 {
        let out = U16x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u16) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U16x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I16x8 {
    pub v: [8]i16,

    pub static fn zero(): I16x8 {
        return I16x8 { v: [0; 8] };
    }

    pub static fn splat(x: i16): I16x8 {
        return I16x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]i16): I16x8 {
        return I16x8 { v: arr };
    }

    pub static fn loadSlice(src: []const i16): I16x8 {
        let out = I16x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i16) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I16x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U32x4 {
    pub v: [4]u32,

    pub static fn zero(): U32x4 {
        return U32x4 { v: [0; 4] };
    }

    pub static fn splat(x: u32): U32x4 {
        return U32x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]u32): U32x4 {
        return U32x4 { v: arr };
    }

    pub static fn loadSlice(src: []const u32): U32x4 {
        let out = U32x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u32) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I32x4 {
    pub v: [4]i32,

    pub static fn zero(): I32x4 {
        return I32x4 { v: [0; 4] };
    }

    pub static fn splat(x: i32): I32x4 {
        return I32x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]i32): I32x4 {
        return I32x4 { v: arr };
    }

    pub static fn loadSlice(src: []const i32): I32x4 {
        let out = I32x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i32) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U64x2 {
    pub v: [2]u64,

    pub static fn zero(): U64x2 {
        return U64x2 { v: [0; 2] };
    }

    pub static fn splat(x: u64): U64x2 {
        return U64x2 { v: [x; 2] };
    }

    pub static fn fromArray(arr: [2]u64): U64x2 {
        return U64x2 { v: arr };
    }

    pub static fn loadSlice(src: []const u64): U64x2 {
        let out = U64x2.zero();
        let lim: usize = if (src.len < 2) { src.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u64) {
        let lim: usize = if (dst.len < 2) { dst.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I64x2 {
    pub v: [2]i64,

    pub static fn zero(): I64x2 {
        return I64x2 { v: [0; 2] };
    }

    pub static fn splat(x: i64): I64x2 {
        return I64x2 { v: [x; 2] };
    }

    pub static fn fromArray(arr: [2]i64): I64x2 {
        return I64x2 { v: arr };
    }

    pub static fn loadSlice(src: []const i64): I64x2 {
        let out = I64x2.zero();
        let lim: usize = if (src.len < 2) { src.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i64) {
        let lim: usize = if (dst.len < 2) { dst.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct F32x4 {
    pub v: [4]f32,

    pub static fn zero(): F32x4 {
        return F32x4 { v: [0.0; 4] };
    }

    pub static fn splat(x: f32): F32x4 {
        return F32x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]f32): F32x4 {
        return F32x4 { v: arr };
    }

    pub static fn loadSlice(src: []const f32): F32x4 {
        let out = F32x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []f32) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: F32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct F64x2 {
    pub v: [2]f64,

    pub static fn zero(): F64x2 {
        return F64x2 { v: [0.0; 2] };
    }

    pub static fn splat(x: f64): F64x2 {
        return F64x2 { v: [x; 2] };
    }

    pub static fn fromArray(arr: [2]f64): F64x2 {
        return F64x2 { v: arr };
    }

    pub static fn loadSlice(src: []const f64): F64x2 {
        let out = F64x2.zero();
        let lim: usize = if (src.len < 2) { src.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []f64) {
        let lim: usize = if (dst.len < 2) { dst.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: F64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct C32x2 {
    pub v: [2]C32,

    pub static fn zero(): C32x2 {
        return C32x2 { v: [C32.zero(); 2] };
    }

    pub static fn splat(x: C32): C32x2 {
        return C32x2 { v: [x; 2] };
    }

    pub static fn fromArray(arr: [2]C32): C32x2 {
        return C32x2 { v: arr };
    }

    pub static fn loadSlice(src: []const C32): C32x2 {
        let out = C32x2.zero();
        let lim: usize = if (src.len < 2) { src.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []C32) {
        let lim: usize = if (dst.len < 2) { dst.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: C32x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct C64x1 {
    pub v: [1]C64,

    pub static fn zero(): C64x1 {
        return C64x1 { v: [C64.zero(); 1] };
    }

    pub static fn splat(x: C64): C64x1 {
        return C64x1 { v: [x; 1] };
    }

    pub static fn fromArray(arr: [1]C64): C64x1 {
        return C64x1 { v: arr };
    }

    pub static fn loadSlice(src: []const C64): C64x1 {
        let out = C64x1.zero();
        let lim: usize = if (src.len < 1) { src.len } else { 1 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []C64) {
        let lim: usize = if (dst.len < 1) { dst.len } else { 1 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: C64x1): bool {
        let i: usize = 0;
        while (i < 1) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M8x16 {
    pub v: [16]M8,

    pub static fn zero(): M8x16 {
        return M8x16 { v: [M8.new(false); 16] };
    }

    pub static fn splat(x: M8): M8x16 {
        return M8x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]M8): M8x16 {
        return M8x16 { v: arr };
    }

    pub static fn loadSlice(src: []const M8): M8x16 {
        let out = M8x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M8) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M8x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M16x8 {
    pub v: [8]M16,

    pub static fn zero(): M16x8 {
        return M16x8 { v: [M16.new(false); 8] };
    }

    pub static fn splat(x: M16): M16x8 {
        return M16x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]M16): M16x8 {
        return M16x8 { v: arr };
    }

    pub static fn loadSlice(src: []const M16): M16x8 {
        let out = M16x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M16) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M16x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M32x4 {
    pub v: [4]M32,

    pub static fn zero(): M32x4 {
        return M32x4 { v: [M32.new(false); 4] };
    }

    pub static fn splat(x: M32): M32x4 {
        return M32x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]M32): M32x4 {
        return M32x4 { v: arr };
    }

    pub static fn loadSlice(src: []const M32): M32x4 {
        let out = M32x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M32) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M64x2 {
    pub v: [2]M64,

    pub static fn zero(): M64x2 {
        return M64x2 { v: [M64.new(false); 2] };
    }

    pub static fn splat(x: M64): M64x2 {
        return M64x2 { v: [x; 2] };
    }

    pub static fn fromArray(arr: [2]M64): M64x2 {
        return M64x2 { v: arr };
    }

    pub static fn loadSlice(src: []const M64): M64x2 {
        let out = M64x2.zero();
        let lim: usize = if (src.len < 2) { src.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M64) {
        let lim: usize = if (dst.len < 2) { dst.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct U8x32 {
    pub v: [32]u8,

    pub static fn zero(): U8x32 {
        return U8x32 { v: [0; 32] };
    }

    pub static fn splat(x: u8): U8x32 {
        return U8x32 { v: [x; 32] };
    }

    pub static fn fromArray(arr: [32]u8): U8x32 {
        return U8x32 { v: arr };
    }

    pub static fn loadSlice(src: []const u8): U8x32 {
        let out = U8x32.zero();
        let lim: usize = if (src.len < 32) { src.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u8) {
        let lim: usize = if (dst.len < 32) { dst.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U8x32): bool {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I8x32 {
    pub v: [32]i8,

    pub static fn zero(): I8x32 {
        return I8x32 { v: [0; 32] };
    }

    pub static fn splat(x: i8): I8x32 {
        return I8x32 { v: [x; 32] };
    }

    pub static fn fromArray(arr: [32]i8): I8x32 {
        return I8x32 { v: arr };
    }

    pub static fn loadSlice(src: []const i8): I8x32 {
        let out = I8x32.zero();
        let lim: usize = if (src.len < 32) { src.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i8) {
        let lim: usize = if (dst.len < 32) { dst.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I8x32): bool {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U16x16 {
    pub v: [16]u16,

    pub static fn zero(): U16x16 {
        return U16x16 { v: [0; 16] };
    }

    pub static fn splat(x: u16): U16x16 {
        return U16x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]u16): U16x16 {
        return U16x16 { v: arr };
    }

    pub static fn loadSlice(src: []const u16): U16x16 {
        let out = U16x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u16) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U16x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I16x16 {
    pub v: [16]i16,

    pub static fn zero(): I16x16 {
        return I16x16 { v: [0; 16] };
    }

    pub static fn splat(x: i16): I16x16 {
        return I16x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]i16): I16x16 {
        return I16x16 { v: arr };
    }

    pub static fn loadSlice(src: []const i16): I16x16 {
        let out = I16x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i16) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I16x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U32x8 {
    pub v: [8]u32,

    pub static fn zero(): U32x8 {
        return U32x8 { v: [0; 8] };
    }

    pub static fn splat(x: u32): U32x8 {
        return U32x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]u32): U32x8 {
        return U32x8 { v: arr };
    }

    pub static fn loadSlice(src: []const u32): U32x8 {
        let out = U32x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u32) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U32x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I32x8 {
    pub v: [8]i32,

    pub static fn zero(): I32x8 {
        return I32x8 { v: [0; 8] };
    }

    pub static fn splat(x: i32): I32x8 {
        return I32x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]i32): I32x8 {
        return I32x8 { v: arr };
    }

    pub static fn loadSlice(src: []const i32): I32x8 {
        let out = I32x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i32) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I32x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U64x4 {
    pub v: [4]u64,

    pub static fn zero(): U64x4 {
        return U64x4 { v: [0; 4] };
    }

    pub static fn splat(x: u64): U64x4 {
        return U64x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]u64): U64x4 {
        return U64x4 { v: arr };
    }

    pub static fn loadSlice(src: []const u64): U64x4 {
        let out = U64x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u64) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U64x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I64x4 {
    pub v: [4]i64,

    pub static fn zero(): I64x4 {
        return I64x4 { v: [0; 4] };
    }

    pub static fn splat(x: i64): I64x4 {
        return I64x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]i64): I64x4 {
        return I64x4 { v: arr };
    }

    pub static fn loadSlice(src: []const i64): I64x4 {
        let out = I64x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i64) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I64x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct F32x8 {
    pub v: [8]f32,

    pub static fn zero(): F32x8 {
        return F32x8 { v: [0.0; 8] };
    }

    pub static fn splat(x: f32): F32x8 {
        return F32x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]f32): F32x8 {
        return F32x8 { v: arr };
    }

    pub static fn loadSlice(src: []const f32): F32x8 {
        let out = F32x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []f32) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: F32x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct F64x4 {
    pub v: [4]f64,

    pub static fn zero(): F64x4 {
        return F64x4 { v: [0.0; 4] };
    }

    pub static fn splat(x: f64): F64x4 {
        return F64x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]f64): F64x4 {
        return F64x4 { v: arr };
    }

    pub static fn loadSlice(src: []const f64): F64x4 {
        let out = F64x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []f64) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: F64x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct C32x4 {
    pub v: [4]C32,

    pub static fn zero(): C32x4 {
        return C32x4 { v: [C32.zero(); 4] };
    }

    pub static fn splat(x: C32): C32x4 {
        return C32x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]C32): C32x4 {
        return C32x4 { v: arr };
    }

    pub static fn loadSlice(src: []const C32): C32x4 {
        let out = C32x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []C32) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: C32x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct C64x2 {
    pub v: [2]C64,

    pub static fn zero(): C64x2 {
        return C64x2 { v: [C64.zero(); 2] };
    }

    pub static fn splat(x: C64): C64x2 {
        return C64x2 { v: [x; 2] };
    }

    pub static fn fromArray(arr: [2]C64): C64x2 {
        return C64x2 { v: arr };
    }

    pub static fn loadSlice(src: []const C64): C64x2 {
        let out = C64x2.zero();
        let lim: usize = if (src.len < 2) { src.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []C64) {
        let lim: usize = if (dst.len < 2) { dst.len } else { 2 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: C64x2): bool {
        let i: usize = 0;
        while (i < 2) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M8x32 {
    pub v: [32]M8,

    pub static fn zero(): M8x32 {
        return M8x32 { v: [M8.new(false); 32] };
    }

    pub static fn splat(x: M8): M8x32 {
        return M8x32 { v: [x; 32] };
    }

    pub static fn fromArray(arr: [32]M8): M8x32 {
        return M8x32 { v: arr };
    }

    pub static fn loadSlice(src: []const M8): M8x32 {
        let out = M8x32.zero();
        let lim: usize = if (src.len < 32) { src.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M8) {
        let lim: usize = if (dst.len < 32) { dst.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M8x32): bool {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M16x16 {
    pub v: [16]M16,

    pub static fn zero(): M16x16 {
        return M16x16 { v: [M16.new(false); 16] };
    }

    pub static fn splat(x: M16): M16x16 {
        return M16x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]M16): M16x16 {
        return M16x16 { v: arr };
    }

    pub static fn loadSlice(src: []const M16): M16x16 {
        let out = M16x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M16) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M16x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M32x8 {
    pub v: [8]M32,

    pub static fn zero(): M32x8 {
        return M32x8 { v: [M32.new(false); 8] };
    }

    pub static fn splat(x: M32): M32x8 {
        return M32x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]M32): M32x8 {
        return M32x8 { v: arr };
    }

    pub static fn loadSlice(src: []const M32): M32x8 {
        let out = M32x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M32) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M32x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M64x4 {
    pub v: [4]M64,

    pub static fn zero(): M64x4 {
        return M64x4 { v: [M64.new(false); 4] };
    }

    pub static fn splat(x: M64): M64x4 {
        return M64x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]M64): M64x4 {
        return M64x4 { v: arr };
    }

    pub static fn loadSlice(src: []const M64): M64x4 {
        let out = M64x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M64) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M64x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct U8x64 {
    pub v: [64]u8,

    pub static fn zero(): U8x64 {
        return U8x64 { v: [0; 64] };
    }

    pub static fn splat(x: u8): U8x64 {
        return U8x64 { v: [x; 64] };
    }

    pub static fn fromArray(arr: [64]u8): U8x64 {
        return U8x64 { v: arr };
    }

    pub static fn loadSlice(src: []const u8): U8x64 {
        let out = U8x64.zero();
        let lim: usize = if (src.len < 64) { src.len } else { 64 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u8) {
        let lim: usize = if (dst.len < 64) { dst.len } else { 64 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U8x64): bool {
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I8x64 {
    pub v: [64]i8,

    pub static fn zero(): I8x64 {
        return I8x64 { v: [0; 64] };
    }

    pub static fn splat(x: i8): I8x64 {
        return I8x64 { v: [x; 64] };
    }

    pub static fn fromArray(arr: [64]i8): I8x64 {
        return I8x64 { v: arr };
    }

    pub static fn loadSlice(src: []const i8): I8x64 {
        let out = I8x64.zero();
        let lim: usize = if (src.len < 64) { src.len } else { 64 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i8) {
        let lim: usize = if (dst.len < 64) { dst.len } else { 64 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I8x64): bool {
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U16x32 {
    pub v: [32]u16,

    pub static fn zero(): U16x32 {
        return U16x32 { v: [0; 32] };
    }

    pub static fn splat(x: u16): U16x32 {
        return U16x32 { v: [x; 32] };
    }

    pub static fn fromArray(arr: [32]u16): U16x32 {
        return U16x32 { v: arr };
    }

    pub static fn loadSlice(src: []const u16): U16x32 {
        let out = U16x32.zero();
        let lim: usize = if (src.len < 32) { src.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u16) {
        let lim: usize = if (dst.len < 32) { dst.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U16x32): bool {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I16x32 {
    pub v: [32]i16,

    pub static fn zero(): I16x32 {
        return I16x32 { v: [0; 32] };
    }

    pub static fn splat(x: i16): I16x32 {
        return I16x32 { v: [x; 32] };
    }

    pub static fn fromArray(arr: [32]i16): I16x32 {
        return I16x32 { v: arr };
    }

    pub static fn loadSlice(src: []const i16): I16x32 {
        let out = I16x32.zero();
        let lim: usize = if (src.len < 32) { src.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i16) {
        let lim: usize = if (dst.len < 32) { dst.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I16x32): bool {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U32x16 {
    pub v: [16]u32,

    pub static fn zero(): U32x16 {
        return U32x16 { v: [0; 16] };
    }

    pub static fn splat(x: u32): U32x16 {
        return U32x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]u32): U32x16 {
        return U32x16 { v: arr };
    }

    pub static fn loadSlice(src: []const u32): U32x16 {
        let out = U32x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u32) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I32x16 {
    pub v: [16]i32,

    pub static fn zero(): I32x16 {
        return I32x16 { v: [0; 16] };
    }

    pub static fn splat(x: i32): I32x16 {
        return I32x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]i32): I32x16 {
        return I32x16 { v: arr };
    }

    pub static fn loadSlice(src: []const i32): I32x16 {
        let out = I32x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i32) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct U64x8 {
    pub v: [8]u64,

    pub static fn zero(): U64x8 {
        return U64x8 { v: [0; 8] };
    }

    pub static fn splat(x: u64): U64x8 {
        return U64x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]u64): U64x8 {
        return U64x8 { v: arr };
    }

    pub static fn loadSlice(src: []const u64): U64x8 {
        let out = U64x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []u64) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: U64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct I64x8 {
    pub v: [8]i64,

    pub static fn zero(): I64x8 {
        return I64x8 { v: [0; 8] };
    }

    pub static fn splat(x: i64): I64x8 {
        return I64x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]i64): I64x8 {
        return I64x8 { v: arr };
    }

    pub static fn loadSlice(src: []const i64): I64x8 {
        let out = I64x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []i64) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: I64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct F32x16 {
    pub v: [16]f32,

    pub static fn zero(): F32x16 {
        return F32x16 { v: [0.0; 16] };
    }

    pub static fn splat(x: f32): F32x16 {
        return F32x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]f32): F32x16 {
        return F32x16 { v: arr };
    }

    pub static fn loadSlice(src: []const f32): F32x16 {
        let out = F32x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []f32) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: F32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct F64x8 {
    pub v: [8]f64,

    pub static fn zero(): F64x8 {
        return F64x8 { v: [0.0; 8] };
    }

    pub static fn splat(x: f64): F64x8 {
        return F64x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]f64): F64x8 {
        return F64x8 { v: arr };
    }

    pub static fn loadSlice(src: []const f64): F64x8 {
        let out = F64x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []f64) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: F64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.v[i] != other.v[i]) { return false; }
        }
        return true;
    }
}

pub struct C32x8 {
    pub v: [8]C32,

    pub static fn zero(): C32x8 {
        return C32x8 { v: [C32.zero(); 8] };
    }

    pub static fn splat(x: C32): C32x8 {
        return C32x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]C32): C32x8 {
        return C32x8 { v: arr };
    }

    pub static fn loadSlice(src: []const C32): C32x8 {
        let out = C32x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []C32) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: C32x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct C64x4 {
    pub v: [4]C64,

    pub static fn zero(): C64x4 {
        return C64x4 { v: [C64.zero(); 4] };
    }

    pub static fn splat(x: C64): C64x4 {
        return C64x4 { v: [x; 4] };
    }

    pub static fn fromArray(arr: [4]C64): C64x4 {
        return C64x4 { v: arr };
    }

    pub static fn loadSlice(src: []const C64): C64x4 {
        let out = C64x4.zero();
        let lim: usize = if (src.len < 4) { src.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []C64) {
        let lim: usize = if (dst.len < 4) { dst.len } else { 4 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: C64x4): bool {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M8x64 {
    pub v: [64]M8,

    pub static fn zero(): M8x64 {
        return M8x64 { v: [M8.new(false); 64] };
    }

    pub static fn splat(x: M8): M8x64 {
        return M8x64 { v: [x; 64] };
    }

    pub static fn fromArray(arr: [64]M8): M8x64 {
        return M8x64 { v: arr };
    }

    pub static fn loadSlice(src: []const M8): M8x64 {
        let out = M8x64.zero();
        let lim: usize = if (src.len < 64) { src.len } else { 64 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M8) {
        let lim: usize = if (dst.len < 64) { dst.len } else { 64 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M8x64): bool {
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M16x32 {
    pub v: [32]M16,

    pub static fn zero(): M16x32 {
        return M16x32 { v: [M16.new(false); 32] };
    }

    pub static fn splat(x: M16): M16x32 {
        return M16x32 { v: [x; 32] };
    }

    pub static fn fromArray(arr: [32]M16): M16x32 {
        return M16x32 { v: arr };
    }

    pub static fn loadSlice(src: []const M16): M16x32 {
        let out = M16x32.zero();
        let lim: usize = if (src.len < 32) { src.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M16) {
        let lim: usize = if (dst.len < 32) { dst.len } else { 32 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M16x32): bool {
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M32x16 {
    pub v: [16]M32,

    pub static fn zero(): M32x16 {
        return M32x16 { v: [M32.new(false); 16] };
    }

    pub static fn splat(x: M32): M32x16 {
        return M32x16 { v: [x; 16] };
    }

    pub static fn fromArray(arr: [16]M32): M32x16 {
        return M32x16 { v: arr };
    }

    pub static fn loadSlice(src: []const M32): M32x16 {
        let out = M32x16.zero();
        let lim: usize = if (src.len < 16) { src.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M32) {
        let lim: usize = if (dst.len < 16) { dst.len } else { 16 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M32x16): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}

pub struct M64x8 {
    pub v: [8]M64,

    pub static fn zero(): M64x8 {
        return M64x8 { v: [M64.new(false); 8] };
    }

    pub static fn splat(x: M64): M64x8 {
        return M64x8 { v: [x; 8] };
    }

    pub static fn fromArray(arr: [8]M64): M64x8 {
        return M64x8 { v: arr };
    }

    pub static fn loadSlice(src: []const M64): M64x8 {
        let out = M64x8.zero();
        let lim: usize = if (src.len < 8) { src.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            out.v[i] = src[i];
        }
        return out;
    }

    pub fn storeSlice(dst: []M64) {
        let lim: usize = if (dst.len < 8) { dst.len } else { 8 };
        let i: usize = 0;
        while (i < lim) : (i += 1) {
            dst[i] = _.v[i];
        }
    }

    pub fn eq(other: M64x8): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (!_.v[i].eq(other.v[i])) { return false; }
        }
        return true;
    }
}
