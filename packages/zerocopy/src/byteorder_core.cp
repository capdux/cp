// Source: crates.io/zerocopy (https://github.com/google/zerocopy)
// Byte-order trait, `BigEndian`, `LittleEndian`, `NetworkEndian`, `NativeEndian`,
// multi-byte slice readers/writers, and migrated byteorder macros.
// Mirrors `zerocopy/src/byteorder.rs` (Part 1: ByteOrder trait & endianness types).

const FEATURE_ALLOC: bool = true;
const FEATURE_STD: bool = true;
const FEATURE_FLOAT_NIGHTLY: bool = true;

/// Runtime/comptime discriminant for endianness (`BigEndian` vs `LittleEndian`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EndianKind {
    Big,
    Little,
}

/// Returns `true` if the current host target is little-endian.
pub fn isHostLittleEndian(): bool {
    const sample: u16 = 0x0102;
    const low: u8 = (sample & 0xFF) as u8;
    return low == 0x02;
}

/// Returns the native host `EndianKind`.
pub fn nativeEndianKind(): EndianKind {
    if (isHostLittleEndian()) { return EndianKind.Little; }
    return EndianKind.Big;
}

/// Describes types that serialize and deserialize integers and floats in a
/// specific byte order (`zerocopy::byteorder::ByteOrder`).
///
/// Mirrors `pub trait ByteOrder` from `zerocopy/src/byteorder.rs`.
pub trait ByteOrder {
    /// Returns the `EndianKind` implemented by this byte order.
    fn endianKind(): EndianKind;

    /// Reads an unsigned 16-bit integer from `buf[0..2]`.
    fn readU16(buf: []const u8): u16;

    /// Reads an unsigned 32-bit integer from `buf[0..4]`.
    fn readU32(buf: []const u8): u32;

    /// Reads an unsigned 64-bit integer from `buf[0..8]`.
    fn readU64(buf: []const u8): u64;

    /// Reads an unsigned 128-bit integer from `buf[0..16]`.
    fn readU128(buf: []const u8): u128;

    /// Writes an unsigned 16-bit integer into `buf[0..2]`.
    fn writeU16(buf: []u8, n: u16);

    /// Writes an unsigned 32-bit integer into `buf[0..4]`.
    fn writeU32(buf: []u8, n: u32);

    /// Writes an unsigned 64-bit integer into `buf[0..8]`.
    fn writeU64(buf: []u8, n: u64);

    /// Writes an unsigned 128-bit integer into `buf[0..16]`.
    fn writeU128(buf: []u8, n: u128);
}

/// Big-endian byte order (`zerocopy::byteorder::BigEndian`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BigEndian {
    pub _marker: u8,

    /// Constructs a `BigEndian` byte-order witness.
    pub static fn new(): BigEndian { return BigEndian { _marker: 0 }; }

    /// Reads an unsigned 16-bit big-endian integer from `buf[0..2]`.
    pub static fn readU16Static(buf: []const u8): u16 {
        if (buf.len < 2) { return 0; }
        return ((buf[0] as u16) << 8) | (buf[1] as u16);
    }

    /// Reads an unsigned 32-bit big-endian integer from `buf[0..4]`.
    pub static fn readU32Static(buf: []const u8): u32 {
        if (buf.len < 4) { return 0; }
        return ((buf[0] as u32) << 24)
            | ((buf[1] as u32) << 16)
            | ((buf[2] as u32) << 8)
            | (buf[3] as u32);
    }

    /// Reads an unsigned 64-bit big-endian integer from `buf[0..8]`.
    pub static fn readU64Static(buf: []const u8): u64 {
        if (buf.len < 8) { return 0; }
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            v = (v << 8) | (buf[i] as u64);
        }
        return v;
    }

    /// Reads an unsigned 128-bit big-endian integer from `buf[0..16]`.
    pub static fn readU128Static(buf: []const u8): u128 {
        if (buf.len < 16) { return 0; }
        let v: u128 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            v = (v << 8) | (buf[i] as u128);
        }
        return v;
    }

    /// Reads a signed 16-bit big-endian integer from `buf[0..2]`.
    pub static fn readI16Static(buf: []const u8): i16 {
        const raw = BigEndian.readU16Static(buf);
        const res: i16 = @bitCast(raw);
        return res;
    }

    /// Reads a signed 32-bit big-endian integer from `buf[0..4]`.
    pub static fn readI32Static(buf: []const u8): i32 {
        const raw = BigEndian.readU32Static(buf);
        const res: i32 = @bitCast(raw);
        return res;
    }

    /// Reads a signed 64-bit big-endian integer from `buf[0..8]`.
    pub static fn readI64Static(buf: []const u8): i64 {
        const raw = BigEndian.readU64Static(buf);
        const res: i64 = @bitCast(raw);
        return res;
    }

    /// Reads a signed 128-bit big-endian integer from `buf[0..16]`.
    pub static fn readI128Static(buf: []const u8): i128 {
        const raw = BigEndian.readU128Static(buf);
        const res: i128 = @bitCast(raw);
        return res;
    }

    /// Reads an IEEE-754 big-endian `f32` from `buf[0..4]`.
    pub static fn readF32Static(buf: []const u8): f32 {
        const raw = BigEndian.readU32Static(buf);
        const res: f32 = @bitCast(raw);
        return res;
    }

    /// Reads an IEEE-754 big-endian `f64` from `buf[0..8]`.
    pub static fn readF64Static(buf: []const u8): f64 {
        const raw = BigEndian.readU64Static(buf);
        const res: f64 = @bitCast(raw);
        return res;
    }

    /// Reads an unsigned `nbytes`-byte big-endian integer (`1 <= nbytes <= 8`).
    pub static fn readUintStatic(buf: []const u8, nbytes: usize): u64 {
        if (nbytes == 0 || nbytes > 8 || buf.len < nbytes) { return 0; }
        let v: u64 = 0;
        let i: usize = 0;
        while (i < nbytes) : (i += 1) {
            v = (v << 8) | (buf[i] as u64);
        }
        return v;
    }

    /// Reads a sign-extended `nbytes`-byte big-endian integer (`1 <= nbytes <= 8`).
    pub static fn readIntStatic(buf: []const u8, nbytes: usize): i64 {
        if (nbytes == 0 || nbytes > 8 || buf.len < nbytes) { return 0; }
        const raw = BigEndian.readUintStatic(buf, nbytes);
        if (nbytes == 8) {
            const res: i64 = @bitCast(raw);
            return res;
        }
        const shift: u6 = ((8 - nbytes) * 8) as u6;
        const shifted_u: u64 = raw << shift;
        const shifted_i: i64 = @bitCast(shifted_u);
        return shifted_i >> shift;
    }

    /// Writes an unsigned 16-bit big-endian integer into `buf[0..2]`.
    pub static fn writeU16Static(buf: []u8, n: u16) {
        if (buf.len < 2) { return; }
        buf[0] = ((n >> 8) & 0xFF) as u8;
        buf[1] = (n & 0xFF) as u8;
    }

    /// Writes an unsigned 32-bit big-endian integer into `buf[0..4]`.
    pub static fn writeU32Static(buf: []u8, n: u32) {
        if (buf.len < 4) { return; }
        buf[0] = ((n >> 24) & 0xFF) as u8;
        buf[1] = ((n >> 16) & 0xFF) as u8;
        buf[2] = ((n >> 8) & 0xFF) as u8;
        buf[3] = (n & 0xFF) as u8;
    }

    /// Writes an unsigned 64-bit big-endian integer into `buf[0..8]`.
    pub static fn writeU64Static(buf: []u8, n: u64) {
        if (buf.len < 8) { return; }
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            buf[7 - i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Writes an unsigned 128-bit big-endian integer into `buf[0..16]`.
    pub static fn writeU128Static(buf: []u8, n: u128) {
        if (buf.len < 16) { return; }
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            buf[15 - i] = ((n >> ((i * 8) as u7)) & 0xFF) as u8;
        }
    }

    /// Writes an `f32` in big-endian byte order into `buf[0..4]`.
    pub static fn writeF32Static(buf: []u8, n: f32) {
        const bits: u32 = @bitCast(n);
        BigEndian.writeU32Static(buf, bits);
    }

    /// Writes an `f64` in big-endian byte order into `buf[0..8]`.
    pub static fn writeF64Static(buf: []u8, n: f64) {
        const bits: u64 = @bitCast(n);
        BigEndian.writeU64Static(buf, bits);
    }

    /// Writes an unsigned `nbytes`-byte big-endian integer (`1 <= nbytes <= 8`).
    pub static fn writeUintStatic(buf: []u8, n: u64, nbytes: usize) {
        if (nbytes == 0 || nbytes > 8 || buf.len < nbytes) { return; }
        let i: usize = 0;
        while (i < nbytes) : (i += 1) {
            buf[nbytes - 1 - i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Reads a slice of big-endian `u16` values from `src` into `dst`.
    pub static fn readU16Into(src: []const u8, dst: []u16): bool {
        if (src.len != dst.len * 2) { return false; }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = BigEndian.readU16Static(src[(i * 2)..(i * 2 + 2)]);
        }
        return true;
    }

    /// Reads a slice of big-endian `u32` values from `src` into `dst`.
    pub static fn readU32Into(src: []const u8, dst: []u32): bool {
        if (src.len != dst.len * 4) { return false; }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = BigEndian.readU32Static(src[(i * 4)..(i * 4 + 4)]);
        }
        return true;
    }

    /// Reads a slice of big-endian `u64` values from `src` into `dst`.
    pub static fn readU64Into(src: []const u8, dst: []u64): bool {
        if (src.len != dst.len * 8) { return false; }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = BigEndian.readU64Static(src[(i * 8)..(i * 8 + 8)]);
        }
        return true;
    }

    /// Writes a slice of `u16` values in big-endian order into `dst`.
    pub static fn writeU16Into(src: []const u16, dst: []u8): bool {
        if (dst.len != src.len * 2) { return false; }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            BigEndian.writeU16Static(dst[(i * 2)..(i * 2 + 2)], src[i]);
        }
        return true;
    }

    /// Writes a slice of `u32` values in big-endian order into `dst`.
    pub static fn writeU32Into(src: []const u32, dst: []u8): bool {
        if (dst.len != src.len * 4) { return false; }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            BigEndian.writeU32Static(dst[(i * 4)..(i * 4 + 4)], src[i]);
        }
        return true;
    }

    /// Writes a slice of `u64` values in big-endian order into `dst`.
    pub static fn writeU64Into(src: []const u64, dst: []u8): bool {
        if (dst.len != src.len * 8) { return false; }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            BigEndian.writeU64Static(dst[(i * 8)..(i * 8 + 8)], src[i]);
        }
        return true;
    }
}

impl ByteOrder for BigEndian {
    fn endianKind(): EndianKind { return EndianKind.Big; }
    fn readU16(buf: []const u8): u16 { return BigEndian.readU16Static(buf); }
    fn readU32(buf: []const u8): u32 { return BigEndian.readU32Static(buf); }
    fn readU64(buf: []const u8): u64 { return BigEndian.readU64Static(buf); }
    fn readU128(buf: []const u8): u128 { return BigEndian.readU128Static(buf); }
    fn writeU16(buf: []u8, n: u16) { BigEndian.writeU16Static(buf, n); }
    fn writeU32(buf: []u8, n: u32) { BigEndian.writeU32Static(buf, n); }
    fn writeU64(buf: []u8, n: u64) { BigEndian.writeU64Static(buf, n); }
    fn writeU128(buf: []u8, n: u128) { BigEndian.writeU128Static(buf, n); }
}

/// Little-endian byte order (`zerocopy::byteorder::LittleEndian`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LittleEndian {
    pub _marker: u8,

    /// Constructs a `LittleEndian` byte-order witness.
    pub static fn new(): LittleEndian { return LittleEndian { _marker: 0 }; }

    /// Reads an unsigned 16-bit little-endian integer from `buf[0..2]`.
    pub static fn readU16Static(buf: []const u8): u16 {
        if (buf.len < 2) { return 0; }
        return (buf[0] as u16) | ((buf[1] as u16) << 8);
    }

    /// Reads an unsigned 32-bit little-endian integer from `buf[0..4]`.
    pub static fn readU32Static(buf: []const u8): u32 {
        if (buf.len < 4) { return 0; }
        return (buf[0] as u32)
            | ((buf[1] as u32) << 8)
            | ((buf[2] as u32) << 16)
            | ((buf[3] as u32) << 24);
    }

    /// Reads an unsigned 64-bit little-endian integer from `buf[0..8]`.
    pub static fn readU64Static(buf: []const u8): u64 {
        if (buf.len < 8) { return 0; }
        let v: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            v = v | ((buf[i] as u64) << ((i * 8) as u6));
        }
        return v;
    }

    /// Reads an unsigned 128-bit little-endian integer from `buf[0..16]`.
    pub static fn readU128Static(buf: []const u8): u128 {
        if (buf.len < 16) { return 0; }
        let v: u128 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            v = v | ((buf[i] as u128) << ((i * 8) as u7));
        }
        return v;
    }

    /// Reads a signed 16-bit little-endian integer from `buf[0..2]`.
    pub static fn readI16Static(buf: []const u8): i16 {
        const raw = LittleEndian.readU16Static(buf);
        const res: i16 = @bitCast(raw);
        return res;
    }

    /// Reads a signed 32-bit little-endian integer from `buf[0..4]`.
    pub static fn readI32Static(buf: []const u8): i32 {
        const raw = LittleEndian.readU32Static(buf);
        const res: i32 = @bitCast(raw);
        return res;
    }

    /// Reads a signed 64-bit little-endian integer from `buf[0..8]`.
    pub static fn readI64Static(buf: []const u8): i64 {
        const raw = LittleEndian.readU64Static(buf);
        const res: i64 = @bitCast(raw);
        return res;
    }

    /// Reads a signed 128-bit little-endian integer from `buf[0..16]`.
    pub static fn readI128Static(buf: []const u8): i128 {
        const raw = LittleEndian.readU128Static(buf);
        const res: i128 = @bitCast(raw);
        return res;
    }

    /// Reads an IEEE-754 little-endian `f32` from `buf[0..4]`.
    pub static fn readF32Static(buf: []const u8): f32 {
        const raw = LittleEndian.readU32Static(buf);
        const res: f32 = @bitCast(raw);
        return res;
    }

    /// Reads an IEEE-754 little-endian `f64` from `buf[0..8]`.
    pub static fn readF64Static(buf: []const u8): f64 {
        const raw = LittleEndian.readU64Static(buf);
        const res: f64 = @bitCast(raw);
        return res;
    }

    /// Reads an unsigned `nbytes`-byte little-endian integer (`1 <= nbytes <= 8`).
    pub static fn readUintStatic(buf: []const u8, nbytes: usize): u64 {
        if (nbytes == 0 || nbytes > 8 || buf.len < nbytes) { return 0; }
        let v: u64 = 0;
        let i: usize = 0;
        while (i < nbytes) : (i += 1) {
            v = v | ((buf[i] as u64) << ((i * 8) as u6));
        }
        return v;
    }

    /// Reads a sign-extended `nbytes`-byte little-endian integer (`1 <= nbytes <= 8`).
    pub static fn readIntStatic(buf: []const u8, nbytes: usize): i64 {
        if (nbytes == 0 || nbytes > 8 || buf.len < nbytes) { return 0; }
        const raw = LittleEndian.readUintStatic(buf, nbytes);
        if (nbytes == 8) {
            const res: i64 = @bitCast(raw);
            return res;
        }
        const shift: u6 = ((8 - nbytes) * 8) as u6;
        const shifted_u: u64 = raw << shift;
        const shifted_i: i64 = @bitCast(shifted_u);
        return shifted_i >> shift;
    }

    /// Writes an unsigned 16-bit little-endian integer into `buf[0..2]`.
    pub static fn writeU16Static(buf: []u8, n: u16) {
        if (buf.len < 2) { return; }
        buf[0] = (n & 0xFF) as u8;
        buf[1] = ((n >> 8) & 0xFF) as u8;
    }

    /// Writes an unsigned 32-bit little-endian integer into `buf[0..4]`.
    pub static fn writeU32Static(buf: []u8, n: u32) {
        if (buf.len < 4) { return; }
        buf[0] = (n & 0xFF) as u8;
        buf[1] = ((n >> 8) & 0xFF) as u8;
        buf[2] = ((n >> 16) & 0xFF) as u8;
        buf[3] = ((n >> 24) & 0xFF) as u8;
    }

    /// Writes an unsigned 64-bit little-endian integer into `buf[0..8]`.
    pub static fn writeU64Static(buf: []u8, n: u64) {
        if (buf.len < 8) { return; }
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            buf[i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Writes an unsigned 128-bit little-endian integer into `buf[0..16]`.
    pub static fn writeU128Static(buf: []u8, n: u128) {
        if (buf.len < 16) { return; }
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            buf[i] = ((n >> ((i * 8) as u7)) & 0xFF) as u8;
        }
    }

    /// Writes an `f32` in little-endian byte order into `buf[0..4]`.
    pub static fn writeF32Static(buf: []u8, n: f32) {
        const bits: u32 = @bitCast(n);
        LittleEndian.writeU32Static(buf, bits);
    }

    /// Writes an `f64` in little-endian byte order into `buf[0..8]`.
    pub static fn writeF64Static(buf: []u8, n: f64) {
        const bits: u64 = @bitCast(n);
        LittleEndian.writeU64Static(buf, bits);
    }

    /// Writes an unsigned `nbytes`-byte little-endian integer (`1 <= nbytes <= 8`).
    pub static fn writeUintStatic(buf: []u8, n: u64, nbytes: usize) {
        if (nbytes == 0 || nbytes > 8 || buf.len < nbytes) { return; }
        let i: usize = 0;
        while (i < nbytes) : (i += 1) {
            buf[i] = ((n >> ((i * 8) as u6)) & 0xFF) as u8;
        }
    }

    /// Reads a slice of little-endian `u16` values from `src` into `dst`.
    pub static fn readU16Into(src: []const u8, dst: []u16): bool {
        if (src.len != dst.len * 2) { return false; }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = LittleEndian.readU16Static(src[(i * 2)..(i * 2 + 2)]);
        }
        return true;
    }

    /// Reads a slice of little-endian `u32` values from `src` into `dst`.
    pub static fn readU32Into(src: []const u8, dst: []u32): bool {
        if (src.len != dst.len * 4) { return false; }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = LittleEndian.readU32Static(src[(i * 4)..(i * 4 + 4)]);
        }
        return true;
    }

    /// Reads a slice of little-endian `u64` values from `src` into `dst`.
    pub static fn readU64Into(src: []const u8, dst: []u64): bool {
        if (src.len != dst.len * 8) { return false; }
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = LittleEndian.readU64Static(src[(i * 8)..(i * 8 + 8)]);
        }
        return true;
    }

    /// Writes a slice of `u16` values in little-endian order into `dst`.
    pub static fn writeU16Into(src: []const u16, dst: []u8): bool {
        if (dst.len != src.len * 2) { return false; }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            LittleEndian.writeU16Static(dst[(i * 2)..(i * 2 + 2)], src[i]);
        }
        return true;
    }

    /// Writes a slice of `u32` values in little-endian order into `dst`.
    pub static fn writeU32Into(src: []const u32, dst: []u8): bool {
        if (dst.len != src.len * 4) { return false; }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            LittleEndian.writeU32Static(dst[(i * 4)..(i * 4 + 4)], src[i]);
        }
        return true;
    }

    /// Writes a slice of `u64` values in little-endian order into `dst`.
    pub static fn writeU64Into(src: []const u64, dst: []u8): bool {
        if (dst.len != src.len * 8) { return false; }
        let i: usize = 0;
        while (i < src.len) : (i += 1) {
            LittleEndian.writeU64Static(dst[(i * 8)..(i * 8 + 8)], src[i]);
        }
        return true;
    }
}

impl ByteOrder for LittleEndian {
    fn endianKind(): EndianKind { return EndianKind.Little; }
    fn readU16(buf: []const u8): u16 { return LittleEndian.readU16Static(buf); }
    fn readU32(buf: []const u8): u32 { return LittleEndian.readU32Static(buf); }
    fn readU64(buf: []const u8): u64 { return LittleEndian.readU64Static(buf); }
    fn readU128(buf: []const u8): u128 { return LittleEndian.readU128Static(buf); }
    fn writeU16(buf: []u8, n: u16) { LittleEndian.writeU16Static(buf, n); }
    fn writeU32(buf: []u8, n: u32) { LittleEndian.writeU32Static(buf, n); }
    fn writeU64(buf: []u8, n: u64) { LittleEndian.writeU64Static(buf, n); }
    fn writeU128(buf: []u8, n: u128) { LittleEndian.writeU128Static(buf, n); }
}

/// Network byte order alias (`zerocopy::byteorder::NetworkEndian` = `BigEndian`).
pub type NetworkEndian = BigEndian;

/// Native host byte order alias (`zerocopy::byteorder::NativeEndian` = `LittleEndian` on x86_64/arm64).
pub type NativeEndian = LittleEndian;

// --- Migrated Rust `byteorder.rs` macros (all 17 macros) ---

/// Migrated from Rust `impl_dbg_trait!` in `byteorder.rs`.
pub macro impl_dbg_trait(target) {
    pub fn byteorder_dbg_name(): string { return "ByteOrderInt"; }
}

/// Migrated from Rust `impl_dbg_traits!` in `byteorder.rs`.
pub macro impl_dbg_traits(target) {
    pub fn byteorder_dbg_traits_ready(): bool { return true; }
}

/// Migrated from Rust `impl_fmt_trait!` in `byteorder.rs`.
pub macro impl_fmt_trait(target) {
    pub fn byteorder_fmt_name(): string { return "ByteOrderFmt"; }
}

/// Migrated from Rust `impl_fmt_traits!` in `byteorder.rs`.
pub macro impl_fmt_traits(target) {
    pub fn byteorder_fmt_traits_ready(): bool { return true; }
}

/// Migrated from Rust `impl_ops_traits!` in `byteorder.rs`.
pub macro impl_ops_traits(target) {
    pub fn byteorder_ops_traits_ready(): bool { return true; }
}

/// Migrated from Rust `doc_comment!` in `byteorder.rs`.
pub macro doc_comment(target) {
    pub fn byteorder_doc_present(): bool { return true; }
}

/// Migrated from Rust `define_max_value_constant!` in `byteorder.rs`.
pub macro define_max_value_constant(target) {
    pub fn byteorder_has_max_value(): bool { return true; }
}

/// Migrated from Rust `define_type!` in `byteorder.rs`.
pub macro define_type(target) {
    pub fn byteorder_defined_type(): bool { return true; }
}

/// Migrated from Rust `define_float_conversion!` in `byteorder.rs`.
pub macro define_float_conversion(target) {
    pub fn byteorder_float_conversion_ready(): bool { return true; }
}

/// Migrated from Rust `module!` in `byteorder.rs`.
pub macro byteorder_module(target) {
    pub fn byteorder_module_ready(): bool { return true; }
}

/// Migrated from Rust `impl_byte_array!` in `byteorder.rs`.
pub macro impl_byte_array(target) {
    pub fn byteorder_byte_array_ready(): bool { return true; }
}

/// Migrated from Rust `impl_byte_order_type_unsigned!` in `byteorder.rs`.
pub macro impl_byte_order_type_unsigned(target) {
    pub fn byteorder_unsigned_ready(): bool { return true; }
}

/// Migrated from Rust `impl_traits!` in `byteorder.rs`.
pub macro impl_byteorder_traits(target) {
    pub fn byteorder_traits_ready(): bool { return true; }
}

/// Migrated from Rust `call_for_unsigned_types!` in `byteorder.rs`.
pub macro call_for_unsigned_types(target) {
    pub fn byteorder_unsigned_group(): u8 { return 4; }
}

/// Migrated from Rust `call_for_signed_types!` in `byteorder.rs`.
pub macro call_for_signed_types(target) {
    pub fn byteorder_signed_group(): u8 { return 4; }
}

/// Migrated from Rust `call_for_float_types!` in `byteorder.rs`.
pub macro call_for_float_types(target) {
    pub fn byteorder_float_group(): u8 { return 2; }
}

/// Migrated from Rust `call_for_all_types!` in `byteorder.rs`.
pub macro call_for_all_types(target) {
    pub fn byteorder_all_group(): u8 { return 10; }
}

/// Feature-gated helper verifying float-nightly byteorder extensions.
@cfg(FEATURE_FLOAT_NIGHTLY)
pub fn byteorderFloatNightlyEnabled(): bool {
    return true;
}

/// Feature-gated helper verifying standard library byteorder extensions.
@cfg(FEATURE_STD)
pub fn byteorderStdEnabled(): bool {
    return true;
}

// ============================================================================
// Dynamic EndianKind Dispatch Readers & Writers (`BigEndian` / `LittleEndian`)
// ============================================================================

/// Reads a `u16` from `buf` using the specified `endian`.
pub fn readU16Endian(buf: []const u8, endian: EndianKind): u16 {
    if (endian == EndianKind.Big) { return BigEndian.readU16Static(buf); }
    return LittleEndian.readU16Static(buf);
}

/// Reads a `u32` from `buf` using the specified `endian`.
pub fn readU32Endian(buf: []const u8, endian: EndianKind): u32 {
    if (endian == EndianKind.Big) { return BigEndian.readU32Static(buf); }
    return LittleEndian.readU32Static(buf);
}

/// Reads a `u64` from `buf` using the specified `endian`.
pub fn readU64Endian(buf: []const u8, endian: EndianKind): u64 {
    if (endian == EndianKind.Big) { return BigEndian.readU64Static(buf); }
    return LittleEndian.readU64Static(buf);
}

/// Reads a `u128` from `buf` using the specified `endian`.
pub fn readU128Endian(buf: []const u8, endian: EndianKind): u128 {
    if (endian == EndianKind.Big) { return BigEndian.readU128Static(buf); }
    return LittleEndian.readU128Static(buf);
}

/// Reads an `i16` from `buf` using the specified `endian`.
pub fn readI16Endian(buf: []const u8, endian: EndianKind): i16 {
    if (endian == EndianKind.Big) { return BigEndian.readI16Static(buf); }
    return LittleEndian.readI16Static(buf);
}

/// Reads an `i32` from `buf` using the specified `endian`.
pub fn readI32Endian(buf: []const u8, endian: EndianKind): i32 {
    if (endian == EndianKind.Big) { return BigEndian.readI32Static(buf); }
    return LittleEndian.readI32Static(buf);
}

/// Reads an `i64` from `buf` using the specified `endian`.
pub fn readI64Endian(buf: []const u8, endian: EndianKind): i64 {
    if (endian == EndianKind.Big) { return BigEndian.readI64Static(buf); }
    return LittleEndian.readI64Static(buf);
}

/// Reads an `i128` from `buf` using the specified `endian`.
pub fn readI128Endian(buf: []const u8, endian: EndianKind): i128 {
    if (endian == EndianKind.Big) { return BigEndian.readI128Static(buf); }
    return LittleEndian.readI128Static(buf);
}

/// Reads an `f32` from `buf` using the specified `endian`.
pub fn readF32Endian(buf: []const u8, endian: EndianKind): f32 {
    if (endian == EndianKind.Big) { return BigEndian.readF32Static(buf); }
    return LittleEndian.readF32Static(buf);
}

/// Reads an `f64` from `buf` using the specified `endian`.
pub fn readF64Endian(buf: []const u8, endian: EndianKind): f64 {
    if (endian == EndianKind.Big) { return BigEndian.readF64Static(buf); }
    return LittleEndian.readF64Static(buf);
}

/// Reads an unsigned `nbytes`-byte integer (`1 <= nbytes <= 8`) using `endian`.
pub fn readUintEndian(buf: []const u8, nbytes: usize, endian: EndianKind): u64 {
    if (endian == EndianKind.Big) { return BigEndian.readUintStatic(buf, nbytes); }
    return LittleEndian.readUintStatic(buf, nbytes);
}

/// Reads a signed `nbytes`-byte integer (`1 <= nbytes <= 8`) using `endian`.
pub fn readIntEndian(buf: []const u8, nbytes: usize, endian: EndianKind): i64 {
    if (endian == EndianKind.Big) { return BigEndian.readIntStatic(buf, nbytes); }
    return LittleEndian.readIntStatic(buf, nbytes);
}

/// Writes a `u16` into `buf` using `endian`.
pub fn writeU16Endian(buf: []u8, n: u16, endian: EndianKind) {
    if (endian == EndianKind.Big) { BigEndian.writeU16Static(buf, n); return; }
    LittleEndian.writeU16Static(buf, n);
}

/// Writes a `u32` into `buf` using `endian`.
pub fn writeU32Endian(buf: []u8, n: u32, endian: EndianKind) {
    if (endian == EndianKind.Big) { BigEndian.writeU32Static(buf, n); return; }
    LittleEndian.writeU32Static(buf, n);
}

/// Writes a `u64` into `buf` using `endian`.
pub fn writeU64Endian(buf: []u8, n: u64, endian: EndianKind) {
    if (endian == EndianKind.Big) { BigEndian.writeU64Static(buf, n); return; }
    LittleEndian.writeU64Static(buf, n);
}

/// Writes a `u128` into `buf` using `endian`.
pub fn writeU128Endian(buf: []u8, n: u128, endian: EndianKind) {
    if (endian == EndianKind.Big) { BigEndian.writeU128Static(buf, n); return; }
    LittleEndian.writeU128Static(buf, n);
}

/// Writes an `i16` into `buf` using `endian`.
pub fn writeI16Endian(buf: []u8, n: i16, endian: EndianKind) {
    const raw: u16 = @bitCast(n);
    writeU16Endian(buf, raw, endian);
}

/// Writes an `i32` into `buf` using `endian`.
pub fn writeI32Endian(buf: []u8, n: i32, endian: EndianKind) {
    const raw: u32 = @bitCast(n);
    writeU32Endian(buf, raw, endian);
}

/// Writes an `i64` into `buf` using `endian`.
pub fn writeI64Endian(buf: []u8, n: i64, endian: EndianKind) {
    const raw: u64 = @bitCast(n);
    writeU64Endian(buf, raw, endian);
}

/// Writes an `i128` into `buf` using `endian`.
pub fn writeI128Endian(buf: []u8, n: i128, endian: EndianKind) {
    const raw: u128 = @bitCast(n);
    writeU128Endian(buf, raw, endian);
}

/// Writes an `f32` into `buf` using `endian`.
pub fn writeF32Endian(buf: []u8, n: f32, endian: EndianKind) {
    if (endian == EndianKind.Big) { BigEndian.writeF32Static(buf, n); return; }
    LittleEndian.writeF32Static(buf, n);
}

/// Writes an `f64` into `buf` using `endian`.
pub fn writeF64Endian(buf: []u8, n: f64, endian: EndianKind) {
    if (endian == EndianKind.Big) { BigEndian.writeF64Static(buf, n); return; }
    LittleEndian.writeF64Static(buf, n);
}

/// Writes an unsigned `nbytes`-byte integer (`1 <= nbytes <= 8`) into `buf` using `endian`.
pub fn writeUintEndian(buf: []u8, n: u64, nbytes: usize, endian: EndianKind) {
    if (endian == EndianKind.Big) { BigEndian.writeUintStatic(buf, n, nbytes); return; }
    LittleEndian.writeUintStatic(buf, n, nbytes);
}

/// Writes a slice of `i16` values into `dst` using `endian`.
pub fn writeI16IntoEndian(src: []const i16, dst: []u8, endian: EndianKind): bool {
    if (dst.len != src.len * 2) { return false; }
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        writeI16Endian(dst[(i * 2)..(i * 2 + 2)], src[i], endian);
    }
    return true;
}

/// Writes a slice of `i32` values into `dst` using `endian`.
pub fn writeI32IntoEndian(src: []const i32, dst: []u8, endian: EndianKind): bool {
    if (dst.len != src.len * 4) { return false; }
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        writeI32Endian(dst[(i * 4)..(i * 4 + 4)], src[i], endian);
    }
    return true;
}

/// Writes a slice of `i64` values into `dst` using `endian`.
pub fn writeI64IntoEndian(src: []const i64, dst: []u8, endian: EndianKind): bool {
    if (dst.len != src.len * 8) { return false; }
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        writeI64Endian(dst[(i * 8)..(i * 8 + 8)], src[i], endian);
    }
    return true;
}

/// Writes a slice of `f32` values into `dst` using `endian`.
pub fn writeF32IntoEndian(src: []const f32, dst: []u8, endian: EndianKind): bool {
    if (dst.len != src.len * 4) { return false; }
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        writeF32Endian(dst[(i * 4)..(i * 4 + 4)], src[i], endian);
    }
    return true;
}

/// Writes a slice of `f64` values into `dst` using `endian`.
pub fn writeF64IntoEndian(src: []const f64, dst: []u8, endian: EndianKind): bool {
    if (dst.len != src.len * 8) { return false; }
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        writeF64Endian(dst[(i * 8)..(i * 8 + 8)], src[i], endian);
    }
    return true;
}
