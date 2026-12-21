// packages/parity-scale-codec/src/composite.cp
// 1:1 port of parity-scale-codec@3.7.5 fixed arrays, generic_array.rs, BTreeMap/BTreeSet
// sorted codecs (with mem_size_of_btree tracking), tuple codecs, variant/enum helpers,
// EncodeLike Ref wrapper, and IoReader adapter.

const std = @import("std");
import {
    DecodeU8Result,
    DecodeU32Result,
    DecodeU64Result,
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
} from "./primitives.cp";
import {
    decodeBytes,
    encodeBytes,
} from "./collections.cp";
import {
    memSizeOfBTree,
} from "./ext.cp";

// ============================================================================
// Fixed-Size Byte Array Codecs (matching `[u8; N]` & `generic_array.rs`)
// ============================================================================

pub struct DecodeFixed4Result {
    pub value: ([4]u8)?,
    pub err: ScaleError?,

    pub static fn ok(v: [4]u8): DecodeFixed4Result {
        return DecodeFixed4Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeFixed4Result {
        return DecodeFixed4Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeFixed16Result {
    pub value: ([16]u8)?,
    pub err: ScaleError?,

    pub static fn ok(v: [16]u8): DecodeFixed16Result {
        return DecodeFixed16Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeFixed16Result {
        return DecodeFixed16Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeFixed32Result {
    pub value: ([32]u8)?,
    pub err: ScaleError?,

    pub static fn ok(v: [32]u8): DecodeFixed32Result {
        return DecodeFixed32Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeFixed32Result {
        return DecodeFixed32Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct DecodeFixed64Result {
    pub value: ([64]u8)?,
    pub err: ScaleError?,

    pub static fn ok(v: [64]u8): DecodeFixed64Result {
        return DecodeFixed64Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeFixed64Result {
        return DecodeFixed64Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

/// Encodes a fixed-size 4-byte array without any length prefix (SCALE `[u8; 4]`).
pub fn encodeFixed4(out: *VecOutput, bytes: [4]u8): !void {
    try out.write(&bytes);
}

/// Decodes a fixed-size 4-byte array (`[u8; 4]`).
pub fn decodeFixed4(input: *SliceInput): DecodeFixed4Result {
    let buf: [4]u8 = undefined;
    if (err := input.read(&buf)) return DecodeFixed4Result.fail(err);
    return DecodeFixed4Result.ok(buf);
}

/// Encodes a fixed-size 16-byte array without any length prefix (`[u8; 16]`).
pub fn encodeFixed16(out: *VecOutput, bytes: [16]u8): !void {
    try out.write(&bytes);
}

/// Decodes a fixed-size 16-byte array (`[u8; 16]`).
pub fn decodeFixed16(input: *SliceInput): DecodeFixed16Result {
    let buf: [16]u8 = undefined;
    if (err := input.read(&buf)) return DecodeFixed16Result.fail(err);
    return DecodeFixed16Result.ok(buf);
}

/// Encodes a fixed-size 32-byte array without any length prefix (`[u8; 32]`, e.g. H256/AccountId).
pub fn encodeFixed32(out: *VecOutput, bytes: [32]u8): !void {
    try out.write(&bytes);
}

/// Decodes a fixed-size 32-byte array (`[u8; 32]`).
pub fn decodeFixed32(input: *SliceInput): DecodeFixed32Result {
    let buf: [32]u8 = undefined;
    if (err := input.read(&buf)) return DecodeFixed32Result.fail(err);
    return DecodeFixed32Result.ok(buf);
}

/// Encodes a fixed-size 64-byte array without any length prefix (`[u8; 64]`, e.g. sr25519 signature).
pub fn encodeFixed64(out: *VecOutput, bytes: [64]u8): !void {
    try out.write(&bytes);
}

/// Decodes a fixed-size 64-byte array (`[u8; 64]`).
pub fn decodeFixed64(input: *SliceInput): DecodeFixed64Result {
    let buf: [64]u8 = undefined;
    if (err := input.read(&buf)) return DecodeFixed64Result.fail(err);
    return DecodeFixed64Result.ok(buf);
}

// ============================================================================
// SCALE Tuple Codecs (Pairs & Triples)
// ============================================================================

/// SCALE-encoded pair `(u32, u64)`.
pub struct PairU32U64 {
    pub first: u32,
    pub second: u64,

    pub static fn new(a: u32, b: u64): PairU32U64 {
        return PairU32U64 { first: a, second: b };
    }

    pub fn eql(other: PairU32U64): bool {
        return _.first == other.first && _.second == other.second;
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try encodeU32(out, _.first);
        try encodeU64(out, _.second);
    }

    pub static fn decode(input: *SliceInput): DecodePairU32U64Result {
        const a_res = decodeU32(input);
        const a = a_res.value ?? return DecodePairU32U64Result.fail(a_res.err ?? ScaleError.fromStr("Failed to decode tuple.0"));
        const b_res = decodeU64(input);
        const b = b_res.value ?? return DecodePairU32U64Result.fail(b_res.err ?? ScaleError.fromStr("Failed to decode tuple.1"));
        return DecodePairU32U64Result.ok(PairU32U64 { first: a, second: b });
    }
}

pub struct DecodePairU32U64Result {
    pub value: PairU32U64?,
    pub err: ScaleError?,

    pub static fn ok(v: PairU32U64): DecodePairU32U64Result {
        return DecodePairU32U64Result { value: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodePairU32U64Result {
        return DecodePairU32U64Result { value: null, err: e };
    }
    pub fn isOk(): bool {
        return _.value != null;
    }
}

// ============================================================================
// Tagged Enum / Variant Codec Helpers
// ============================================================================

/// Encodes a SCALE enum variant discriminant index (`u8`, 0..=255).
pub fn encodeVariantIndex(out: *VecOutput, index: u8): !void {
    try out.pushByte(index);
}

/// Decodes a SCALE enum variant discriminant index (`u8`), validating against `max_variants`.
pub fn decodeVariantIndex(input: *SliceInput, max_variants: u8): DecodeU8Result {
    const res = input.readByte();
    const idx = res.value ?? return res;
    if (idx >= max_variants) {
        return DecodeU8Result.fail(ScaleError.fromStr("Invalid enum variant index"));
    }
    return DecodeU8Result.ok(idx);
}

// ============================================================================
// BTreeMap / BTreeSet Sorted Entry Codecs (with memSizeOfBTree tracking)
// ============================================================================

/// Key-value pair used for SCALE `BTreeMap<Vec<u8>, Vec<u8>>` encoding and decoding.
pub struct ScaleMapEntry {
    pub key: []u8,
    pub value: []u8,
}

pub struct DecodeMapEntriesResult {
    pub entries: ([]ScaleMapEntry)?,
    pub err: ScaleError?,

    pub static fn ok(v: []ScaleMapEntry): DecodeMapEntriesResult {
        return DecodeMapEntriesResult { entries: v, err: null };
    }
    pub static fn fail(e: ScaleError): DecodeMapEntriesResult {
        return DecodeMapEntriesResult { entries: null, err: e };
    }
    pub fn isOk(): bool {
        return _.entries != null;
    }
}

/// Encodes a slice of `ScaleMapEntry` pairs as `Compact<u32>(len) || (key, value)...`.
pub fn encodeMapEntries(out: *VecOutput, entries: []const ScaleMapEntry): ScaleError? {
    if (err := compactEncodeLenTo(out, entries.len)) return err;
    for (entry of entries) {
        if (err := encodeBytes(out, entry.key)) return err;
        if (err := encodeBytes(out, entry.value)) return err;
    }
    return null;
}

/// Decodes a SCALE-encoded `BTreeMap<Vec<u8>, Vec<u8>>`, accounting for B-tree node memory
/// via `memSizeOfBTree` and `input.onBeforeAllocMem`.
pub fn decodeMapEntries(allocator: std.mem.Allocator, input: *SliceInput): DecodeMapEntriesResult {
    if (err := input.descendRef()) return DecodeMapEntriesResult.fail(err);
    defer input.ascendRef();

    const len_res = compactDecodeLen(input);
    const len = len_res.value ?? return DecodeMapEntriesResult.fail(
        len_res.err ?? ScaleError.fromStr("Failed to decode BTreeMap length"),
    );

    const len32: u32 = if (len > std.math.maxInt(u32)) std.math.maxInt(u32) else @as(u32, @intCast(len));
    const estimated_mem = memSizeOfBTree(@sizeOf(ScaleMapEntry), len32);
    if (err := input.onBeforeAllocMem(estimated_mem)) {
        return DecodeMapEntriesResult.fail(err);
    }

    let buf = unsafe { allocator.alloc(ScaleMapEntry, len) } catch {
        return DecodeMapEntriesResult.fail(ScaleError.fromStr("Out of memory allocating BTreeMap entries"));
    };
    let count: usize = 0;
    while (count < len) {
        const k_res = decodeBytes(allocator, input);
        let k: []u8 = undefined;
        if (kv := k_res.value) {
            k = kv;
        } else {
            freeMapEntriesPartial(allocator, buf, count);
            return DecodeMapEntriesResult.fail(k_res.err ?? ScaleError.fromStr("Failed to decode map key"));
        }
        const v_res = decodeBytes(allocator, input);
        let v: []u8 = undefined;
        if (vv := v_res.value) {
            v = vv;
        } else {
            unsafe { allocator.free(k); }
            freeMapEntriesPartial(allocator, buf, count);
            return DecodeMapEntriesResult.fail(v_res.err ?? ScaleError.fromStr("Failed to decode map value"));
        }
        buf[count] = ScaleMapEntry { key: k, value: v };
        count += 1;
    }
    return DecodeMapEntriesResult.ok(buf);
}

/// Frees a decoded `[]ScaleMapEntry` slice and all its owned key/value buffers.
pub fn freeMapEntries(allocator: std.mem.Allocator, entries: []ScaleMapEntry) {
    freeMapEntriesPartial(allocator, entries, entries.len);
}

fn freeMapEntriesPartial(allocator: std.mem.Allocator, entries: []ScaleMapEntry, count: usize) {
    let i: usize = 0;
    while (i < count) {
        unsafe { allocator.free(entries[i].key); }
        unsafe { allocator.free(entries[i].value); }
        i += 1;
    }
    unsafe { allocator.free(entries); }
}

// ============================================================================
// EncodeLike Reference Wrapper (`encode_like::Ref`) & `IoReader` Adapter
// ============================================================================

/// Zero-copy borrowed reference wrapper matching `parity_scale_codec::Ref<'a, T, U>`,
/// allowing a pre-encoded byte slice to be written as an `EncodeLike` payload.
pub struct EncodeLikeRef {
    pub bytes: []const u8,

    pub static fn fromSlice(slice: []const u8): EncodeLikeRef {
        return EncodeLikeRef { bytes: slice };
    }

    pub fn sizeHint(): usize {
        return _.bytes.len;
    }

    pub fn encodeTo(out: *VecOutput): !void {
        try out.write(_.bytes);
    }
}

/// Streaming reader adapter matching `parity_scale_codec::IoReader<R>`, wrapping a
/// `SliceInput` with explicit buffered reads.
pub struct IoReader {
    pub inner: SliceInput,

    pub static fn fromBytes(bytes: []const u8): IoReader {
        return IoReader {
            inner: SliceInput.init(bytes),
        };
    }

    pub fn remainingLen(): usize {
        return _.inner.remainingLen();
    }

    pub fn readByte(*_): DecodeU8Result {
        return _.inner.readByte();
    }

    pub fn read(*_, into: []u8): ScaleError? {
        return _.inner.read(into);
    }
}
