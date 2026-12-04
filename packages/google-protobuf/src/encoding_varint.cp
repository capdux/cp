// Source: crates.io/prost (https://github.com/tokio-rs/prost)
// Varint LEB128 codec, length-delimiter codec, ZigZag helpers, and Buf/BufMut
// abstractions (1:1 port of prost/src/encoding/{varint.rs, length_delimiter.rs}).

import {
    DecodeError,
    DecodeResult,
    EncodeError,
    EncodeStatus,
} from "./error.cp";

/// Maximum value of `usize` on the target platform (safe bit-invert without `~0 as usize`).
pub const USIZE_MAX: usize = ~(0 as usize);

/// Read-only cursor trait mirroring `bytes::Buf`.
pub trait Buf {
    /// Returns the number of bytes between the current position and the end of the buffer.
    fn remaining(): usize;
    /// Returns true if there are any more bytes to consume.
    fn has_remaining(): bool;
    /// Returns a slice starting at the current position.
    fn chunk(): []const u8;
    /// Advances the internal cursor by `cnt` bytes.
    fn advance(*_, cnt: usize);
    /// Gets an unsigned 8-bit integer from the buffer and advances by 1.
    fn get_u8(*_): u8;
    /// Gets an unsigned 32-bit integer in little-endian byte order and advances by 4.
    fn get_u32_le(*_): u32;
    /// Gets an unsigned 64-bit integer in little-endian byte order and advances by 8.
    fn get_u64_le(*_): u64;
    /// Gets a signed 32-bit integer in little-endian byte order and advances by 4.
    fn get_i32_le(*_): i32;
    /// Gets a signed 64-bit integer in little-endian byte order and advances by 8.
    fn get_i64_le(*_): i64;
    /// Gets an IEEE-754 32-bit float in little-endian byte order and advances by 4.
    fn get_f32_le(*_): f32;
    /// Gets an IEEE-754 64-bit float in little-endian byte order and advances by 8.
    fn get_f64_le(*_): f64;
}

/// Write-only cursor trait mirroring `bytes::BufMut`.
pub trait BufMut {
    /// Returns the number of bytes that can be written from the current position until the end.
    fn remaining_mut(): usize;
    /// Writes an unsigned 8-bit integer to the buffer.
    fn put_u8(*_, n: u8);
    /// Transfers all bytes from `src` into the buffer.
    fn put_slice(*_, src: []const u8);
    /// Writes an unsigned 32-bit integer in little-endian byte order.
    fn put_u32_le(*_, n: u32);
    /// Writes an unsigned 64-bit integer in little-endian byte order.
    fn put_u64_le(*_, n: u64);
    /// Writes a signed 32-bit integer in little-endian byte order.
    fn put_i32_le(*_, n: i32);
    /// Writes a signed 64-bit integer in little-endian byte order.
    fn put_i64_le(*_, n: i64);
    /// Writes an IEEE-754 32-bit float in little-endian byte order.
    fn put_f32_le(*_, n: f32);
    /// Writes an IEEE-754 64-bit float in little-endian byte order.
    fn put_f64_le(*_, n: f64);
}

/// Zero-copy immutable byte buffer mirroring `bytes::Bytes`.
@[Copy, Clone, Debug]
pub struct Bytes {
    /// Underlying read-only byte slice.
    pub data: []const u8 = "";
    /// Current read offset when consumed as a `Buf`.
    pub cursor: usize = 0;

    /// Creates an empty `Bytes` instance.
    pub static fn empty(): Bytes {
        return Bytes{ data: "", cursor: 0 };
    }

    /// Creates a `Bytes` view over `slice`.
    pub static fn from_slice(slice: []const u8): Bytes {
        return Bytes{ data: slice, cursor: 0 };
    }

    /// Returns the number of unread bytes.
    pub fn len(): usize {
        if (_.cursor >= _.data.len) {
            return 0;
        }
        return _.data.len - _.cursor;
    }

    /// Returns true if no bytes remain.
    pub fn is_empty(): bool {
        return _.len() == 0;
    }

    /// Returns the unread byte slice.
    pub fn as_slice(): []const u8 {
        if (_.cursor >= _.data.len) {
            return "";
        }
        return _.data[_.cursor.._.data.len];
    }

    /// Resets the buffer to empty.
    pub fn clear(*_) {
        _.data = "";
        _.cursor = 0;
    }

    /// Returns a sub-slice view `[start..end]` relative to the current cursor.
    pub fn slice_range(start: usize, end: usize): Bytes {
        let s = _.as_slice();
        if (start >= end || end > s.len) {
            return Bytes.empty();
        }
        return Bytes.from_slice(s[start..end]);
    }

    /// Byte-wise equality comparison.
    pub fn equals(other: Bytes): bool {
        let a = _.as_slice();
        let b = other.as_slice();
        if (a.len != b.len) {
            return false;
        }
        let i: usize = 0;
        while (i < a.len) {
            if (a[i] != b[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

/// Zero-allocation read cursor over a `[]const u8` slice (mirrors `&[u8]` implementing `bytes::Buf`).
@[Copy, Clone, Debug]
pub struct SliceBuf {
    /// Underlying immutable byte slice.
    pub data: []const u8 = "";
    /// Current byte offset.
    pub pos: usize = 0;

    /// Creates a new `SliceBuf` positioned at index 0.
    pub static fn new(data: []const u8): SliceBuf {
        return SliceBuf{ data: data, pos: 0 };
    }

    /// Creates a `SliceBuf` starting at `offset` within `data`.
    pub static fn from_offset(data: []const u8, offset: usize): SliceBuf {
        let p = if (offset > data.len) data.len else offset;
        return SliceBuf{ data: data, pos: p };
    }

    /// Returns a bounded sub-view of at most `limit` bytes without advancing the parent cursor.
    pub fn take_view(limit: usize): SliceBuf {
        let rem = _.remaining();
        let n = if (limit < rem) limit else rem;
        return SliceBuf.new(_.data[_.pos..(_.pos + n)]);
    }

    /// Consumes `len` bytes and returns them as a zero-copy `Bytes` view.
    pub fn copy_to_bytes(*_, len: usize): Bytes {
        let rem = _.remaining();
        let n = if (len < rem) len else rem;
        let out = Bytes.from_slice(_.data[_.pos..(_.pos + n)]);
        _.pos += n;
        return out;
    }
}

impl Buf for SliceBuf {
    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Returns `true` if at least one byte remains.
    pub fn has_remaining(): bool {
        return _.pos < _.data.len;
    }

    /// Returns the unread tail slice.
    pub fn chunk(): []const u8 {
        if (_.pos >= _.data.len) {
            return _.data[_.data.len.._.data.len];
        }
        return _.data[_.pos.._.data.len];
    }

    /// Advances the cursor by `cnt` bytes, clamped to buffer length.
    pub fn advance(*_, cnt: usize) {
        let rem = _.remaining();
        if (cnt >= rem) {
            _.pos = _.data.len;
        } else {
            _.pos += cnt;
        }
    }

    /// Reads one byte and advances by 1.
    pub fn get_u8(*_): u8 {
        if (_.pos >= _.data.len) {
            return 0;
        }
        let b = _.data[_.pos];
        _.pos += 1;
        return b;
    }

    /// Reads a little-endian `u32` and advances by 4.
    pub fn get_u32_le(*_): u32 {
        let b0: u32 = _.get_u8() as u32;
        let b1: u32 = (_.get_u8() as u32) << 8;
        let b2: u32 = (_.get_u8() as u32) << 16;
        let b3: u32 = (_.get_u8() as u32) << 24;
        return b0 | b1 | b2 | b3;
    }

    /// Reads a little-endian `u64` and advances by 8.
    pub fn get_u64_le(*_): u64 {
        let lo: u64 = _.get_u32_le() as u64;
        let hi: u64 = _.get_u32_le() as u64;
        return lo | (hi << 32);
    }

    /// Reads a little-endian `i32` and advances by 4.
    pub fn get_i32_le(*_): i32 {
        return @bitCast(_.get_u32_le());
    }

    /// Reads a little-endian `i64` and advances by 8.
    pub fn get_i64_le(*_): i64 {
        return @bitCast(_.get_u64_le());
    }

    /// Reads a little-endian IEEE-754 `f32` and advances by 4.
    pub fn get_f32_le(*_): f32 {
        return @bitCast(_.get_u32_le());
    }

    /// Reads a little-endian IEEE-754 `f64` and advances by 8.
    pub fn get_f64_le(*_): f64 {
        return @bitCast(_.get_u64_le());
    }
}

/// Zero-allocation write cursor over a mutable `[]u8` slice (mirrors `&mut [u8]` implementing `bytes::BufMut`).
@[Debug]
pub struct SliceBufMut {
    /// Target writable byte slice.
    pub data: []u8;
    /// Current write position (bytes written so far).
    pub pos: usize = 0;

    /// Creates a new `SliceBufMut` positioned at index 0.
    pub static fn new(data: []u8): SliceBufMut {
        return SliceBufMut{ data: data, pos: 0 };
    }

    /// Returns the number of bytes written so far.
    pub fn written(): usize {
        return _.pos;
    }

    /// Returns the slice of bytes written so far.
    pub fn as_written(): []const u8 {
        return _.data[0.._.pos];
    }

    /// Resets the write position back to 0.
    pub fn reset(*_) {
        _.pos = 0;
    }
}

impl BufMut for SliceBufMut {
    /// Returns remaining writable capacity.
    pub fn remaining_mut(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Writes a single byte if capacity permits.
    pub fn put_u8(*_, n: u8) {
        if (_.pos < _.data.len) {
            _.data[_.pos] = n;
            _.pos += 1;
        }
    }

    /// Writes a byte slice into the buffer.
    pub fn put_slice(*_, src: []const u8) {
        let i: usize = 0;
        while (i < src.len && _.pos < _.data.len) {
            _.data[_.pos] = src[i];
            _.pos += 1;
            i += 1;
        }
    }

    /// Writes a little-endian `u32`.
    pub fn put_u32_le(*_, n: u32) {
        _.put_u8((n & 0xFF) as u8);
        _.put_u8(((n >> 8) & 0xFF) as u8);
        _.put_u8(((n >> 16) & 0xFF) as u8);
        _.put_u8(((n >> 24) & 0xFF) as u8);
    }

    /// Writes a little-endian `u64`.
    pub fn put_u64_le(*_, n: u64) {
        _.put_u32_le((n & 0xFFFFFFFF) as u32);
        _.put_u32_le(((n >> 32) & 0xFFFFFFFF) as u32);
    }

    /// Writes a little-endian `i32`.
    pub fn put_i32_le(*_, n: i32) {
        let bits: u32 = @bitCast(n);
        _.put_u32_le(bits);
    }

    /// Writes a little-endian `i64`.
    pub fn put_i64_le(*_, n: i64) {
        let bits: u64 = @bitCast(n);
        _.put_u64_le(bits);
    }

    /// Writes a little-endian IEEE-754 `f32`.
    pub fn put_f32_le(*_, n: f32) {
        let bits: u32 = @bitCast(n);
        _.put_u32_le(bits);
    }

    /// Writes a little-endian IEEE-754 `f64`.
    pub fn put_f64_le(*_, n: f64) {
        let bits: u64 = @bitCast(n);
        _.put_u64_le(bits);
    }
}

/// Growable heap-backed byte vector mirroring `Vec<u8>` / `bytes::BytesMut`.
pub struct ByteVec {
    /// Underlying unmanaged byte list.
    pub items: std.ArrayListUnmanaged(u8) = .empty;
    /// Allocator used for growth and deallocation.
    pub allocator: std.mem.Allocator = std.heap.page_allocator;

    /// Creates an empty `ByteVec` using the default page allocator.
    pub static fn new(): ByteVec {
        return ByteVec{ items: .empty, allocator: std.heap.page_allocator };
    }

    /// Creates a `ByteVec` with a custom allocator.
    pub static fn init(allocator: std.mem.Allocator): ByteVec {
        return ByteVec{ items: .empty, allocator: allocator };
    }

    /// Creates a `ByteVec` pre-allocated with capacity for at least `cap` bytes.
    pub static fn with_capacity(cap: usize): ByteVec {
        let v = ByteVec.new();
        v.reserve(cap);
        return v;
    }

    /// Frees the underlying allocation.
    pub fn deinit(*_) {
        _.items.deinit(_.allocator);
    }

    /// Returns the number of bytes stored.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Returns true if the vector contains no bytes.
    pub fn is_empty(): bool {
        return _.items.items.len == 0;
    }

    /// Returns an immutable slice of stored bytes.
    pub fn as_slice(): []const u8 {
        return _.items.items;
    }

    /// Returns a `SliceBuf` cursor over the stored bytes.
    pub fn as_buf(): SliceBuf {
        return SliceBuf.new(_.items.items);
    }

    /// Freezes the current contents into an immutable `Bytes` view.
    pub fn freeze(): Bytes {
        return Bytes.from_slice(_.items.items);
    }

    /// Clears all stored bytes while retaining allocated capacity.
    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }

    /// Reserves capacity for at least `additional` more bytes.
    pub fn reserve(*_, additional: usize) {
        _.items.ensureUnusedCapacity(_.allocator, additional) catch {};
    }

    /// Appends a single byte.
    pub fn push(*_, b: u8) {
        _.items.append(_.allocator, b) catch {};
    }

    /// Appends all bytes from `src`.
    pub fn extend_from_slice(*_, src: []const u8) {
        _.items.appendSlice(_.allocator, src) catch {};
    }

    /// Replaces the entire buffer contents with `src`.
    pub fn replace_slice(*_, src: []const u8) {
        _.clear();
        _.extend_from_slice(src);
    }
}

impl BufMut for ByteVec {
    /// Returns `USIZE_MAX - len` mirroring `Vec<u8>::remaining_mut()`.
    pub fn remaining_mut(): usize {
        return USIZE_MAX - _.items.items.len;
    }

    /// Writes a single byte.
    pub fn put_u8(*_, n: u8) {
        _.push(n);
    }

    /// Writes a byte slice.
    pub fn put_slice(*_, src: []const u8) {
        _.extend_from_slice(src);
    }

    /// Writes a little-endian `u32`.
    pub fn put_u32_le(*_, n: u32) {
        let tmp: [4]u8 = [
            (n & 0xFF) as u8,
            ((n >> 8) & 0xFF) as u8,
            ((n >> 16) & 0xFF) as u8,
            ((n >> 24) & 0xFF) as u8,
        ];
        _.extend_from_slice(tmp[0..4]);
    }

    /// Writes a little-endian `u64`.
    pub fn put_u64_le(*_, n: u64) {
        _.put_u32_le((n & 0xFFFFFFFF) as u32);
        _.put_u32_le(((n >> 32) & 0xFFFFFFFF) as u32);
    }

    /// Writes a little-endian `i32`.
    pub fn put_i32_le(*_, n: i32) {
        let bits: u32 = @bitCast(n);
        _.put_u32_le(bits);
    }

    /// Writes a little-endian `i64`.
    pub fn put_i64_le(*_, n: i64) {
        let bits: u64 = @bitCast(n);
        _.put_u64_le(bits);
    }

    /// Writes a little-endian IEEE-754 `f32`.
    pub fn put_f32_le(*_, n: f32) {
        let bits: u32 = @bitCast(n);
        _.put_u32_le(bits);
    }

    /// Writes a little-endian IEEE-754 `f64`.
    pub fn put_f64_le(*_, n: f64) {
        let bits: u64 = @bitCast(n);
        _.put_u64_le(bits);
    }
}

/// Validates that `data` contains strictly well-formed UTF-8 (RFC 3629).
pub fn is_valid_utf8(data: []const u8): bool {
    let i: usize = 0;
    let n: usize = data.len;
    while (i < n) {
        let b0: u8 = data[i];
        if (b0 < 0x80) {
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= n) {
                return false;
            }
            let b1: u8 = data[i + 1];
            if ((b1 & 0xC0) != 0x80) {
                return false;
            }
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= n) {
                return false;
            }
            let b1: u8 = data[i + 1];
            let b2: u8 = data[i + 2];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) {
                return false;
            }
            if (b0 == 0xE0 && b1 < 0xA0) {
                return false;
            }
            if (b0 == 0xED && b1 >= 0xA0) {
                return false;
            }
            i += 3;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= n) {
                return false;
            }
            let b1: u8 = data[i + 1];
            let b2: u8 = data[i + 2];
            let b3: u8 = data[i + 3];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) {
                return false;
            }
            if (b0 == 0xF0 && b1 < 0x90) {
                return false;
            }
            if (b0 == 0xF4 && b1 >= 0x90) {
                return false;
            }
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

/// Owned UTF-8 string buffer mirroring Rust `String` for Protobuf string fields.
pub struct StringBuf {
    /// Backing byte storage guaranteed to hold valid UTF-8.
    pub raw: ByteVec = ByteVec.new();

    /// Creates an empty `StringBuf`.
    pub static fn new(): StringBuf {
        return StringBuf{ raw: ByteVec.new() };
    }

    /// Creates a `StringBuf` copied from a UTF-8 `string` slice.
    pub static fn from_str(s: string): StringBuf {
        let out = StringBuf.new();
        out.raw.extend_from_slice(s);
        return out;
    }

    /// Frees the underlying storage.
    pub fn deinit(*_) {
        _.raw.deinit();
    }

    /// Returns the byte length of the string.
    pub fn len(): usize {
        return _.raw.len();
    }

    /// Returns true if the string has length 0.
    pub fn is_empty(): bool {
        return _.raw.is_empty();
    }

    /// Returns the string contents as a `string` slice.
    pub fn as_str(): string {
        return _.raw.as_slice();
    }

    /// Returns the underlying UTF-8 bytes.
    pub fn as_bytes(): []const u8 {
        return _.raw.as_slice();
    }

    /// Clears the string to empty.
    pub fn clear(*_) {
        _.raw.clear();
    }

    /// Appends a UTF-8 string slice.
    pub fn push_str(*_, s: string) {
        _.raw.extend_from_slice(s);
    }

    /// Compares two `StringBuf` instances for byte-wise equality.
    pub fn equals(other: StringBuf): bool {
        let a = _.as_bytes();
        let b = other.as_bytes();
        if (a.len != b.len) {
            return false;
        }
        let i: usize = 0;
        while (i < a.len) {
            if (a[i] != b[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

// ===========================================================================
// Varint LEB128 Codec (1:1 port of prost/src/encoding/varint.rs)
// ===========================================================================

/// Result of `decode_varint_slice`: decoded `u64` value and number of bytes consumed.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct VarintSliceResult {
    pub value: u64 = 0;
    pub advance: usize = 0;
}

/// Encodes an integer value into LEB128 variable length format, and writes it to `buf`.
/// The buffer must have enough remaining space (maximum 10 bytes).
@inline
pub fn encode_varint(value: u64, buf: *SliceBufMut) {
    let v: u64 = value;
    // Varints are never more than 10 bytes
    let i: usize = 0;
    while (i < 10) {
        if (v < 0x80) {
            buf.put_u8(v as u8);
            break;
        } else {
            buf.put_u8(((v & 0x7F) | 0x80) as u8);
            v >>= 7;
        }
        i += 1;
    }
}

/// Encodes an integer value into LEB128 variable length format, appending to a `ByteVec`.
@inline
pub fn encode_varint_vec(value: u64, buf: *ByteVec) {
    let v: u64 = value;
    let i: usize = 0;
    while (i < 10) {
        if (v < 0x80) {
            buf.put_u8(v as u8);
            break;
        } else {
            buf.put_u8(((v & 0x7F) | 0x80) as u8);
            v >>= 7;
        }
        i += 1;
    }
}

/// Returns the encoded length of `value` in LEB128 variable length format.
/// The returned value will be between 1 and 10, inclusive.
///
/// Based on Protobuf `VarintSize64`: `((ilog2(value | 1) * 9 + (64 + 9)) / 64)`.
@inline
pub fn encoded_len_varint(value: u64): usize {
    let nonzero: u64 = value | 1;
    let lz: u32 = @clz(nonzero) as u32;
    let log2value: u32 = 63 - lz;
    return ((log2value * 9 + (64 + 9)) / 64) as usize;
}

/// Decodes a LEB128-encoded variable length integer from `buf`.
@inline
pub fn decode_varint(buf: *SliceBuf): DecodeResult<u64> {
    let bytes = buf.chunk();
    let len = bytes.len;
    if (len == 0) {
        return DecodeResult<u64>.fail(DecodeError.new("invalid varint"), 0);
    }

    let byte = bytes[0];
    if (byte < 0x80) {
        buf.advance(1);
        return DecodeResult<u64>.ok(byte as u64);
    } else if (len > 10 || bytes[len - 1] < 0x80) {
        let res = decode_varint_slice(bytes);
        if (!res.is_ok) {
            return DecodeResult<u64>.fail(res.err, 0);
        }
        buf.advance(res.value.advance);
        return DecodeResult<u64>.ok(res.value.value);
    } else {
        return decode_varint_slow(buf);
    }
}

/// Decodes a LEB128-encoded variable length integer from `bytes`, returning the value
/// and the number of bytes read.
///
/// Fully unrolled 10-byte fast path matching `prost::encoding::varint::decode_varint_slice`,
/// based loosely on `ReadVarint64FromArray` with a `u64::MAX` overflow check from `ConsumeVarint`.
@inline
pub fn decode_varint_slice(bytes: []const u8): DecodeResult<VarintSliceResult> {
    let empty_res = VarintSliceResult{ value: 0, advance: 0 };
    if (bytes.len == 0) {
        return DecodeResult<VarintSliceResult>.fail(DecodeError.new("invalid varint"), empty_res);
    }
    if (!(bytes.len > 10 || bytes[bytes.len - 1] < 0x80)) {
        return DecodeResult<VarintSliceResult>.fail(DecodeError.new("invalid varint"), empty_res);
    }

    let b: u8 = bytes[0];
    let part0: u32 = b as u32;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{ value: part0 as u64, advance: 1 });
    }
    part0 -= 0x80;
    b = bytes[1];
    part0 += (b as u32) << 7;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{ value: part0 as u64, advance: 2 });
    }
    part0 -= 0x80 << 7;
    b = bytes[2];
    part0 += (b as u32) << 14;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{ value: part0 as u64, advance: 3 });
    }
    part0 -= 0x80 << 14;
    b = bytes[3];
    part0 += (b as u32) << 21;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{ value: part0 as u64, advance: 4 });
    }
    part0 -= 0x80 << 21;
    let value0: u64 = part0 as u64;

    b = bytes[4];
    let part1: u32 = b as u32;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{
            value: value0 + ((part1 as u64) << 28),
            advance: 5,
        });
    }
    part1 -= 0x80;
    b = bytes[5];
    part1 += (b as u32) << 7;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{
            value: value0 + ((part1 as u64) << 28),
            advance: 6,
        });
    }
    part1 -= 0x80 << 7;
    b = bytes[6];
    part1 += (b as u32) << 14;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{
            value: value0 + ((part1 as u64) << 28),
            advance: 7,
        });
    }
    part1 -= 0x80 << 14;
    b = bytes[7];
    part1 += (b as u32) << 21;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{
            value: value0 + ((part1 as u64) << 28),
            advance: 8,
        });
    }
    part1 -= 0x80 << 21;
    let value1: u64 = value0 + ((part1 as u64) << 28);

    b = bytes[8];
    let part2: u32 = b as u32;
    if (b < 0x80) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{
            value: value1 + ((part2 as u64) << 56),
            advance: 9,
        });
    }
    part2 -= 0x80;
    b = bytes[9];
    part2 += (b as u32) << 7;
    // Check for u64::MAX overflow (10th byte must be 0x00 or 0x01).
    if (b < 0x02) {
        return DecodeResult<VarintSliceResult>.ok(VarintSliceResult{
            value: value1 + ((part2 as u64) << 56),
            advance: 10,
        });
    }

    // Overran the maximum size of a varint (10 bytes) or final byte caused overflow.
    return DecodeResult<VarintSliceResult>.fail(DecodeError.new("invalid varint"), empty_res);
}

/// Decodes a LEB128-encoded variable length integer from `buf`, advancing the buffer as necessary.
///
/// Cold slow-path containing the `u64::MAX` overflow check from `ConsumeVarint`.
pub fn decode_varint_slow(buf: *SliceBuf): DecodeResult<u64> {
    let value: u64 = 0;
    let rem = buf.remaining();
    let max_count: usize = if (rem < 10) rem else 10;
    let count: usize = 0;
    while (count < max_count) {
        let byte = buf.get_u8();
        let shift: u6 = (count * 7) as u6;
        value |= ((byte & 0x7F) as u64) << shift;
        if (byte <= 0x7F) {
            // Check for u64::MAX overflow.
            if (count == 9 && byte >= 0x02) {
                return DecodeResult<u64>.fail(DecodeError.new("invalid varint"), 0);
            } else {
                return DecodeResult<u64>.ok(value);
            }
        }
        count += 1;
    }
    return DecodeResult<u64>.fail(DecodeError.new("invalid varint"), 0);
}

// ===========================================================================
// ZigZag Encoding Helpers (sint32 / sint64)
// ===========================================================================

/// ZigZag-encodes a signed 32-bit integer into an unsigned 64-bit varint payload.
@inline
pub fn zigzag_encode_i32(value: i32): u64 {
    let shifted: i32 = (value << 1) ^ (value >> 31);
    let bits: u32 = @bitCast(shifted);
    return bits as u64;
}

/// ZigZag-decodes an unsigned 64-bit varint payload back into a signed 32-bit integer.
@inline
pub fn zigzag_decode_i32(value: u64): i32 {
    let v32: u32 = (value & 0xFFFFFFFF) as u32;
    let hi: i32 = (v32 >> 1) as i32;
    let lo: i32 = -((v32 & 1) as i32);
    return hi ^ lo;
}

/// ZigZag-encodes a signed 64-bit integer into an unsigned 64-bit varint payload.
@inline
pub fn zigzag_encode_i64(value: i64): u64 {
    let shifted: i64 = (value << 1) ^ (value >> 63);
    return @bitCast(shifted);
}

/// ZigZag-decodes an unsigned 64-bit varint payload back into a signed 64-bit integer.
@inline
pub fn zigzag_decode_i64(value: u64): i64 {
    let hi: i64 = (value >> 1) as i64;
    let lo: i64 = -((value & 1) as i64);
    return hi ^ lo;
}

// ===========================================================================
// Length Delimiter Codec (1:1 port of prost/src/encoding/length_delimiter.rs)
// ===========================================================================

/// Encodes a length delimiter to `buf`.
///
/// An `EncodeError` is returned if `buf` does not have sufficient capacity to encode the delimiter.
pub fn encode_length_delimiter(length: usize, buf: *SliceBufMut): EncodeStatus {
    let len_u64: u64 = length as u64;
    let required: usize = encoded_len_varint(len_u64);
    let remaining: usize = buf.remaining_mut();
    if (required > remaining) {
        return EncodeStatus.fail(EncodeError.new(required, remaining));
    }
    encode_varint(len_u64, buf);
    return EncodeStatus.ok();
}

/// Encodes a length delimiter to a growable `ByteVec`.
pub fn encode_length_delimiter_vec(length: usize, buf: *ByteVec) {
    encode_varint_vec(length as u64, buf);
}

/// Returns the encoded length of a length delimiter (between 1 and 10 bytes, inclusive).
///
/// Applications may use this method to ensure sufficient buffer capacity before calling
/// `encode_length_delimiter`.
@inline
pub fn length_delimiter_len(length: usize): usize {
    return encoded_len_varint(length as u64);
}

/// Decodes a length delimiter from `buf`.
///
/// This method allows the length delimiter to be decoded independently of the message,
/// when the message is encoded with `encode_length_delimited`.
///
/// An error may be returned in two cases:
///  * If the supplied buffer contains fewer than 10 bytes, more input is required.
///  * If the supplied buffer contains 10 bytes or more, the delimiter is corrupt.
pub fn decode_length_delimiter(buf: *SliceBuf): DecodeResult<usize> {
    let res = decode_varint(buf);
    if (!res.is_ok) {
        return DecodeResult<usize>.fail(res.err, 0);
    }
    let length: u64 = res.value;
    if (length > (USIZE_MAX as u64)) {
        return DecodeResult<usize>.fail(
            DecodeError.new("length delimiter exceeds maximum usize value"),
            0,
        );
    }
    return DecodeResult<usize>.ok(length as usize);
}
