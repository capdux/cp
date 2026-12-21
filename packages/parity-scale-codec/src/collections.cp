// packages/parity-scale-codec/src/collections.cp
// 1:1 port of parity-scale-codec@3.7.5 collection codecs: byte slices, strings,
// Vec<u32>, Vec<u64>, Vec<Vec<u8>> (with depth + mem tracking), fixed arrays,
// key-value map entries, and BitVec (Lsb0 / Msb0).

const std = @import("std");
import {
    DECODE_ALL_ERR_MSG,
    INVALID_UTF8_MSG,
    DecodeBytesResult,
    DecodeUsizeResult,
    ScaleError,
} from "./error.cp";
import {
    SliceInput,
    VecOutput,
} from "./io.cp";
import {
    compactDecodeLen,
    compactEncodeLenTo,
} from "./compact.cp";
import {
    decodeU32,
    decodeU64,
    encodeU32,
    encodeU64,
    ensureAllConsumed,
} from "./primitives.cp";

// ============================================================================
// Byte Slice / Vec<u8> & String Codecs
// ============================================================================

/// Encodes a byte slice (`&[u8]` / `Vec<u8>`) as `Compact<u32>(len) || raw bytes`.
pub fn encodeBytes(out: *VecOutput, bytes: []const u8): ScaleError? {
    if (err := compactEncodeLenTo(out, bytes.len)) return err;
    out.write(bytes) catch return ScaleError.fromStr("Out of memory while encoding bytes");
    return null;
}

/// Decodes a SCALE-encoded byte vector (`Vec<u8>`) with `onBeforeAllocMem` memory tracking.
pub fn decodeBytes(allocator: std.mem.Allocator, input: *SliceInput): DecodeBytesResult {
    const len_res = compactDecodeLen(input);
    const len = len_res.value ?? return DecodeBytesResult.fail(
        len_res.err ?? ScaleError.fromStr("Failed to decode byte vector length"),
    );

    if (len > input.remainingLen()) {
        return DecodeBytesResult.fail(ScaleError.fromStr("Not enough data to fill buffer"));
    }
    if (err := input.onBeforeAllocMem(len)) {
        return DecodeBytesResult.fail(err);
    }

    const buf = unsafe { allocator.alloc(u8, len) } catch {
        return DecodeBytesResult.fail(ScaleError.fromStr("Out of memory allocating byte vector"));
    };
    if (err := input.read(buf)) {
        unsafe { allocator.free(buf); }
        return DecodeBytesResult.fail(err);
    }
    return DecodeBytesResult.ok(buf);
}

/// Decodes a SCALE-encoded byte vector and requires all input bytes to be consumed (`decode_from_bytes`).
pub fn decodeFromBytes(allocator: std.mem.Allocator, bytes: []const u8): DecodeBytesResult {
    let input = SliceInput.init(bytes);
    const res = decodeBytes(allocator, &input);
    if (!res.isOk()) return res;
    if (err := ensureAllConsumed(&input)) {
        if (v := res.value) unsafe { allocator.free(v); }
        return DecodeBytesResult.fail(err);
    }
    return res;
}

/// Encodes a UTF-8 string (`&str` / `String`) identically to `encodeBytes`.
pub fn encodeString(out: *VecOutput, s: []const u8): ScaleError? {
    return encodeBytes(out, s);
}

/// Decodes a SCALE-encoded UTF-8 `String`, validating UTF-8 and tracking allocation size.
pub fn decodeString(allocator: std.mem.Allocator, input: *SliceInput): DecodeBytesResult {
    const res = decodeBytes(allocator, input);
    const bytes = res.value ?? return res;
    if (!std.unicode.utf8ValidateSlice(bytes)) {
        unsafe { allocator.free(bytes); }
        return DecodeBytesResult.fail(ScaleError.fromStr(INVALID_UTF8_MSG));
    }
    return DecodeBytesResult.ok(bytes);
}

/// Peeks the decoded collection length from raw SCALE bytes without decoding elements
/// (`DecodeLength::len`).
pub fn decodeLength(bytes: []const u8): DecodeUsizeResult {
    let input = SliceInput.init(bytes);
    return compactDecodeLen(&input);
}

// ============================================================================
// Typed Vector Codecs (`Vec<u32>`, `Vec<u64>`, nested `Vec<Vec<u8>>`)
// ============================================================================

pub struct DecodeU32VecResult {
    pub value: ([]u32)?,
    pub err: ScaleError?,

    pub static fn ok(v: []u32): DecodeU32VecResult {
        return DecodeU32VecResult { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeU32VecResult {
        return DecodeU32VecResult { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeU64VecResult {
    pub value: ([]u64)?,
    pub err: ScaleError?,

    pub static fn ok(v: []u64): DecodeU64VecResult {
        return DecodeU64VecResult { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeU64VecResult {
        return DecodeU64VecResult { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Encodes a slice of `u32` values as `Compact<u32>(len) || u32...`.
pub fn encodeU32Slice(out: *VecOutput, items: []const u32): ScaleError? {
    if (err := compactEncodeLenTo(out, items.len)) return err;
    for (item of items) {
        encodeU32(out, item) catch return ScaleError.fromStr("Out of memory while encoding u32 slice");
    }
    return null;
}

/// Decodes a `Vec<u32>` with known element count (`decode_vec_with_len`), checking memory limits.
pub fn decodeU32VecWithLen(allocator: std.mem.Allocator, input: *SliceInput, len: usize): DecodeU32VecResult {
    if (err := input.descendRef()) return DecodeU32VecResult.fail(err);
    defer input.ascendRef();

    const byte_need = std.math.mul(usize, len, 4) catch {
        return DecodeU32VecResult.fail(ScaleError.fromStr("Allocation size overflow"));
    };
    if (byte_need > input.remainingLen()) {
        return DecodeU32VecResult.fail(ScaleError.fromStr("Not enough data to fill buffer"));
    }
    if (err := input.onBeforeAllocMem(byte_need)) {
        return DecodeU32VecResult.fail(err);
    }

    let buf = unsafe { allocator.alloc(u32, len) } catch {
        return DecodeU32VecResult.fail(ScaleError.fromStr("Out of memory allocating Vec<u32>"));
    };
    let i: usize = 0;
    while (i < len) {
        const r = decodeU32(input);
        if (v := r.value) {
            buf[i] = v;
        } else {
            unsafe { allocator.free(buf); }
            return DecodeU32VecResult.fail(r.err ?? ScaleError.fromStr("Failed to decode u32 element"));
        }
        i += 1;
    }
    return DecodeU32VecResult.ok(buf);
}

/// Decodes a SCALE-encoded `Vec<u32>`.
pub fn decodeU32Vec(allocator: std.mem.Allocator, input: *SliceInput): DecodeU32VecResult {
    const len_res = compactDecodeLen(input);
    const len = len_res.value ?? return DecodeU32VecResult.fail(
        len_res.err ?? ScaleError.fromStr("Failed to decode Vec<u32> length"),
    );
    return decodeU32VecWithLen(allocator, input, len);
}

/// Encodes a slice of `u64` values as `Compact<u32>(len) || u64...`.
pub fn encodeU64Slice(out: *VecOutput, items: []const u64): ScaleError? {
    if (err := compactEncodeLenTo(out, items.len)) return err;
    for (item of items) {
        encodeU64(out, item) catch return ScaleError.fromStr("Out of memory while encoding u64 slice");
    }
    return null;
}

/// Decodes a `Vec<u64>` with known element count (`decode_vec_with_len`), checking memory limits.
pub fn decodeU64VecWithLen(allocator: std.mem.Allocator, input: *SliceInput, len: usize): DecodeU64VecResult {
    if (err := input.descendRef()) return DecodeU64VecResult.fail(err);
    defer input.ascendRef();

    const byte_need = std.math.mul(usize, len, 8) catch {
        return DecodeU64VecResult.fail(ScaleError.fromStr("Allocation size overflow"));
    };
    if (byte_need > input.remainingLen()) {
        return DecodeU64VecResult.fail(ScaleError.fromStr("Not enough data to fill buffer"));
    }
    if (err := input.onBeforeAllocMem(byte_need)) {
        return DecodeU64VecResult.fail(err);
    }

    let buf = unsafe { allocator.alloc(u64, len) } catch {
        return DecodeU64VecResult.fail(ScaleError.fromStr("Out of memory allocating Vec<u64>"));
    };
    let i: usize = 0;
    while (i < len) {
        const r = decodeU64(input);
        if (v := r.value) {
            buf[i] = v;
        } else {
            unsafe { allocator.free(buf); }
            return DecodeU64VecResult.fail(r.err ?? ScaleError.fromStr("Failed to decode u64 element"));
        }
        i += 1;
    }
    return DecodeU64VecResult.ok(buf);
}

/// Decodes a SCALE-encoded `Vec<u64>`.
pub fn decodeU64Vec(allocator: std.mem.Allocator, input: *SliceInput): DecodeU64VecResult {
    const len_res = compactDecodeLen(input);
    const len = len_res.value ?? return DecodeU64VecResult.fail(
        len_res.err ?? ScaleError.fromStr("Failed to decode Vec<u64> length"),
    );
    return decodeU64VecWithLen(allocator, input, len);
}

// ============================================================================
// Nested Byte-Vec with Depth Limit (mirrors depth_limit.rs tests)
// ============================================================================

/// Result for decoding a list of byte slices (`Vec<Vec<u8>>`).
pub struct DecodeNestedBytesResult {
    pub items: ([][]u8)?,
    pub err: ScaleError?,

    pub static fn ok(v: [][]u8): DecodeNestedBytesResult {
        return DecodeNestedBytesResult { items: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeNestedBytesResult {
        return DecodeNestedBytesResult { items: null, err: e };
    }
    pub fn isOk(): bool {
        return _.items != null;
    }
}

/// Encodes a list of byte slices (`Vec<Vec<u8>>`).
pub fn encodeNestedBytes(out: *VecOutput, items: []const []const u8): ScaleError? {
    if (err := compactEncodeLenTo(out, items.len)) return err;
    for (item of items) {
        if (err := encodeBytes(out, item)) return err;
    }
    return null;
}

/// Decodes a `Vec<Vec<u8>>` while enforcing `input`'s recursion depth and memory limits.
pub fn decodeNestedBytes(allocator: std.mem.Allocator, input: *SliceInput): DecodeNestedBytesResult {
    if (err := input.descendRef()) return DecodeNestedBytesResult.fail(err);
    defer input.ascendRef();

    const len_res = compactDecodeLen(input);
    const len = len_res.value ?? return DecodeNestedBytesResult.fail(
        len_res.err ?? ScaleError.fromStr("Failed to decode nested vec length"),
    );

    const header_mem = std.math.mul(usize, len, @sizeOf([]u8)) catch {
        return DecodeNestedBytesResult.fail(ScaleError.fromStr("Allocation size overflow"));
    };
    if (err := input.onBeforeAllocMem(header_mem)) {
        return DecodeNestedBytesResult.fail(err);
    }

    let outer = unsafe { allocator.alloc([]u8, len) } catch {
        return DecodeNestedBytesResult.fail(ScaleError.fromStr("Out of memory allocating outer vec"));
    };
    let decoded_count: usize = 0;
    while (decoded_count < len) {
        if (err := input.descendRef()) {
            freeNestedBytesPartial(allocator, outer, decoded_count);
            return DecodeNestedBytesResult.fail(err);
        }
        const sub = decodeBytes(allocator, input);
        input.ascendRef();
        if (sub_bytes := sub.value) {
            outer[decoded_count] = sub_bytes;
        } else {
            freeNestedBytesPartial(allocator, outer, decoded_count);
            return DecodeNestedBytesResult.fail(sub.err ?? ScaleError.fromStr("Failed to decode inner bytes"));
        }
        decoded_count += 1;
    }
    return DecodeNestedBytesResult.ok(outer);
}

/// Frees a decoded `[][]u8` slice and all its inner allocations.
pub fn freeNestedBytes(allocator: std.mem.Allocator, items: [][]u8) {
    freeNestedBytesPartial(allocator, items, items.len);
}

fn freeNestedBytesPartial(allocator: std.mem.Allocator, items: [][]u8, count: usize) {
    let i: usize = 0;
    while (i < count) {
        unsafe { allocator.free(items[i]); }
        i += 1;
    }
    unsafe { allocator.free(items); }
}

// ============================================================================
// BitVec Codec (1:1 port of parity-scale-codec/src/bit_vec.rs)
// ============================================================================

/// Bit ordering within each storage byte (`bitvec::order::Lsb0` / `Msb0`).
pub enum BitOrder {
    Lsb0,
    Msb0,
}

/// SCALE-encoded bit vector matching `bitvec::vec::BitVec<u8, O>`.
///
/// Wire format: `Compact<u32>(bit_len) || raw storage bytes (ceil(bit_len / 8))`.
pub struct ScaleBitVec {
    pub bit_len: usize,
    pub order: BitOrder,
    pub data: []u8,

    /// Create an empty `ScaleBitVec` with `bit_len` bits initialized to 0.
    pub static fn initZeros(allocator: std.mem.Allocator, bit_len: usize, order: BitOrder): !ScaleBitVec {
        const byte_len = (bit_len + 7) / 8;
        const buf = try unsafe { allocator.alloc(u8, byte_len) };
        @memset(buf, 0);
        return ScaleBitVec {
            bit_len: bit_len,
            order: order,
            data: buf,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.data); }
    }

    /// Reads the bit at `index` (`0 <= index < bit_len`).
    pub fn get(index: usize): bool {
        if (index >= _.bit_len) return false;
        const byte_idx = index / 8;
        const bit_idx: u3 = @as(u3, @intCast(index % 8));
        const mask: u8 = if (_.order == BitOrder.Lsb0)
            (@as(u8, 1) << bit_idx)
        else
            (@as(u8, 0x80) >> bit_idx);
        return (_.data[byte_idx] & mask) != 0;
    }

    /// Sets the bit at `index` to `val`.
    pub fn set(*_, index: usize, val: bool) {
        if (index >= _.bit_len) return;
        const byte_idx = index / 8;
        const bit_idx: u3 = @as(u3, @intCast(index % 8));
        const mask: u8 = if (_.order == BitOrder.Lsb0)
            (@as(u8, 1) << bit_idx)
        else
            (@as(u8, 0x80) >> bit_idx);
        if (val) {
            _.data[byte_idx] |= mask;
        } else {
            _.data[byte_idx] &= ~mask;
        }
    }

    /// Encodes this `ScaleBitVec` to `out` in Parity SCALE BitVec wire format.
    pub fn encodeTo(out: *VecOutput): ScaleError? {
        if (err := compactEncodeLenTo(out, _.bit_len)) return err;
        const byte_len = (_.bit_len + 7) / 8;
        out.write(_.data[0..byte_len]) catch return ScaleError.fromStr("Out of memory encoding BitVec");
        return null;
    }

    /// Decodes a `ScaleBitVec` from `input` with memory tracking.
    pub static fn decode(allocator: std.mem.Allocator, input: *SliceInput, order: BitOrder): DecodeBitVecResult {
        const len_res = compactDecodeLen(input);
        const bit_len = len_res.value ?? return DecodeBitVecResult.fail(
            len_res.err ?? ScaleError.fromStr("Failed to decode BitVec bit length"),
        );
        const byte_len = (bit_len + 7) / 8;
        if (byte_len > input.remainingLen()) {
            return DecodeBitVecResult.fail(ScaleError.fromStr("Not enough data to fill BitVec buffer"));
        }
        if (err := input.onBeforeAllocMem(byte_len)) {
            return DecodeBitVecResult.fail(err);
        }
        const buf = unsafe { allocator.alloc(u8, byte_len) } catch {
            return DecodeBitVecResult.fail(ScaleError.fromStr("Out of memory allocating BitVec"));
        };
        if (err := input.read(buf)) {
            unsafe { allocator.free(buf); }
            return DecodeBitVecResult.fail(err);
        }
        return DecodeBitVecResult.ok(ScaleBitVec {
            bit_len: bit_len,
            order: order,
            data: buf,
        });
    }
}

pub struct DecodeBitVecResult {
    pub value: ScaleBitVec?,
    pub err: ScaleError?,

    pub static fn ok(v: ScaleBitVec): DecodeBitVecResult {
        return DecodeBitVecResult { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeBitVecResult {
        return DecodeBitVecResult { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}
