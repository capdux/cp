// Source: cp/lib/cbor/cbor.cp (RFC 8949 CBOR Encoder & Decoder)
// Pure CP RFC 8949 Concise Binary Object Representation (CBOR) codec supporting
// all 8 major types (0-7), minimal integer & shortest IEEE 754 float encoding,
// Float16/Float32/Float64 decoding, semantic tags, indefinite-length decoding,
// max nesting depth 64 guard, and strict EOF / trailing-bytes validation.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    BinError,
    BinTag,
    BinMapEntry,
    BinValue,
    BinDocument,
    CborError,
    CborMapEntry,
    CborTag,
    CborValue,
} from "./value.cp";

pub const CBOR_MAX_DEPTH: usize = 64;

pub const CBOR_TAG_DATETIME_TEXT: u64 = 0;
pub const CBOR_TAG_EPOCH_TIME: u64 = 1;
pub const CBOR_TAG_ENCODED_CBOR: u64 = 24;
pub const CBOR_TAG_SELF_DESCRIBE: u64 = 55799;

struct CborReader {
    src: []const u8 = "",
    pos: usize = 0,
    alloc: std.mem.Allocator = undefined,

    fn remaining(): usize {
        if (_.pos >= _.src.len) return 0;
        return _.src.len - _.pos;
    }

    fn readByte(*_): u8! {
        if (_.pos >= _.src.len) {
            return err.UnexpectedEof;
        }
        const b = _.src[_.pos];
        _.pos += 1;
        return b;
    }

    fn peekByte(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn readSlice(*_, n: usize): ([]const u8)! {
        if (n > _.remaining()) {
            return err.UnexpectedEof;
        }
        const s = _.src[_.pos .. _.pos + n];
        _.pos += n;
        return s;
    }

    fn readUint16(*_): u16! {
        const s = _.readSlice(2)?;
        return ((s[0] as u16) << 8) | (s[1] as u16);
    }

    fn readUint32(*_): u32! {
        const s = _.readSlice(4)?;
        return ((s[0] as u32) << 24) |
            ((s[1] as u32) << 16) |
            ((s[2] as u32) << 8) |
            (s[3] as u32);
    }

    fn readUint64(*_): u64! {
        const s = _.readSlice(8)?;
        return ((s[0] as u64) << 56) |
            ((s[1] as u64) << 48) |
            ((s[2] as u64) << 40) |
            ((s[3] as u64) << 32) |
            ((s[4] as u64) << 24) |
            ((s[5] as u64) << 16) |
            ((s[6] as u64) << 8) |
            (s[7] as u64);
    }

    fn readArg(*_, ai: u8): u64! {
        if (ai < 24) {
            return ai as u64;
        }
        if (ai == 24) {
            return (_.readByte()?) as u64;
        }
        if (ai == 25) {
            return (_.readUint16()?) as u64;
        }
        if (ai == 26) {
            return (_.readUint32()?) as u64;
        }
        if (ai == 27) {
            return _.readUint64()?;
        }
        return err.InvalidFormat;
    }

    fn readDefiniteBytes(*_, ai: u8): ([]const u8)! {
        const len_u64 = _.readArg(ai)?;
        if (len_u64 > (_.remaining() as u64)) {
            return err.UnexpectedEof;
        }
        const raw = _.readSlice(len_u64 as usize)?;
        unsafe {
            return _.alloc.dupe(u8, raw) catch return err.OutOfMemory;
        }
    }

    fn readIndefiniteChunks(*_, expected_major: u8, validate_utf8: bool): ([]const u8)! {
        let out = OwnedBytes.init(_.alloc);
        errdefer out.deinit();

        while (true) {
            const next_b = _.peekByte() ?? return err.UnexpectedEof;
            if (next_b == 0xFF) {
                * = _.readByte()?;
                break;
            }
            const chunk_ib = _.readByte()?;
            const chunk_major = chunk_ib >> 5;
            const chunk_ai = chunk_ib & 0x1F;
            if (chunk_major != expected_major || chunk_ai == 31) {
                return err.InvalidFormat;
            }
            const len_u64 = _.readArg(chunk_ai)?;
            if (len_u64 > (_.remaining() as u64)) {
                return err.UnexpectedEof;
            }
            const chunk = _.readSlice(len_u64 as usize)?;
            if (validate_utf8 && !std.unicode.utf8ValidateSlice(chunk)) {
                return err.InvalidFormat;
            }
            out.appendSlice(chunk) catch return err.OutOfMemory;
        }

        return out.toOwnedSlice() catch return err.OutOfMemory;
    }

    fn readValue(*_, depth: usize): BinValue! {
        const ib = _.readByte()?;
        const major = ib >> 5;
        const ai = ib & 0x1F;

        switch (major) {
            0 => {
                if (ai == 31) return err.InvalidFormat;
                const v = _.readArg(ai)?;
                return BinValue.Uint(v);
            },
            1 => {
                if (ai == 31) return err.InvalidFormat;
                const n = _.readArg(ai)?;
                if (n > 9223372036854775807) {
                    return err.UnsupportedFeature;
                }
                return BinValue.Int(-1 - (n as i64));
            },
            2 => {
                if (ai == 31) {
                    const joined = _.readIndefiniteChunks(2, false)?;
                    return BinValue.Bytes(joined);
                }
                const duped = _.readDefiniteBytes(ai)?;
                return BinValue.Bytes(duped);
            },
            3 => {
                if (ai == 31) {
                    const joined = _.readIndefiniteChunks(3, true)?;
                    return BinValue.Text(joined);
                }
                const len_u64 = _.readArg(ai)?;
                if (len_u64 > (_.remaining() as u64)) {
                    return err.UnexpectedEof;
                }
                const raw = _.readSlice(len_u64 as usize)?;
                if (!std.unicode.utf8ValidateSlice(raw)) {
                    return err.InvalidFormat;
                }
                unsafe {
                    const duped = _.alloc.dupe(u8, raw) catch return err.OutOfMemory;
                    return BinValue.Text(duped);
                }
            },
            4 => {
                if (depth >= CBOR_MAX_DEPTH) {
                    return err.MaxDepthExceeded;
                }
                if (ai == 31) {
                    let list = ManagedVec<BinValue>.init(_.alloc);
                    defer list.deinit();
                    while (true) {
                        const next_b = _.peekByte() ?? return err.UnexpectedEof;
                        if (next_b == 0xFF) {
                            * = _.readByte()?;
                            break;
                        }
                        const item = _.readValue(depth + 1)?;
                        list.push(item) catch return err.OutOfMemory;
                    }
                    unsafe {
                        const items = _.alloc.dupe(BinValue, list.asSlice()) catch return err.OutOfMemory;
                        return BinValue.Array(items);
                    }
                }
                const count_u64 = _.readArg(ai)?;
                if (count_u64 > (_.remaining() as u64)) {
                    return err.UnexpectedEof;
                }
                const count = count_u64 as usize;
                let items: []BinValue = undefined;
                unsafe {
                    items = _.alloc.alloc(BinValue, count) catch return err.OutOfMemory;
                }
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    items[i] = _.readValue(depth + 1)?;
                }
                return BinValue.Array(items);
            },
            5 => {
                if (depth >= CBOR_MAX_DEPTH) {
                    return err.MaxDepthExceeded;
                }
                if (ai == 31) {
                    let list = ManagedVec<BinMapEntry>.init(_.alloc);
                    defer list.deinit();
                    while (true) {
                        const next_b = _.peekByte() ?? return err.UnexpectedEof;
                        if (next_b == 0xFF) {
                            * = _.readByte()?;
                            break;
                        }
                        const k = _.readValue(depth + 1)?;
                        const v = _.readValue(depth + 1)?;
                        list.push(BinMapEntry{ key: k, val: v }) catch return err.OutOfMemory;
                    }
                    unsafe {
                        const entries = _.alloc.dupe(BinMapEntry, list.asSlice()) catch return err.OutOfMemory;
                        return BinValue.Map(entries);
                    }
                }
                const count_u64 = _.readArg(ai)?;
                if (count_u64 > ((_.remaining() / 2) as u64)) {
                    return err.UnexpectedEof;
                }
                const count = count_u64 as usize;
                let entries: []BinMapEntry = undefined;
                unsafe {
                    entries = _.alloc.alloc(BinMapEntry, count) catch return err.OutOfMemory;
                }
                let i: usize = 0;
                while (i < count) : (i += 1) {
                    const k = _.readValue(depth + 1)?;
                    const v = _.readValue(depth + 1)?;
                    entries[i] = BinMapEntry{ key: k, val: v };
                }
                return BinValue.Map(entries);
            },
            6 => {
                if (depth >= CBOR_MAX_DEPTH) {
                    return err.MaxDepthExceeded;
                }
                if (ai == 31) return err.InvalidFormat;
                const tag_num = _.readArg(ai)?;
                const inner = _.readValue(depth + 1)?;
                return BinValue.allocTag(_.alloc, tag_num, inner);
            },
            7 => {
                if (ai < 20) {
                    return err.UnsupportedFeature;
                }
                if (ai == 20) return BinValue.Bool(false);
                if (ai == 21) return BinValue.Bool(true);
                if (ai == 22 || ai == 23) return BinValue.Null;
                if (ai == 24) {
                    const s = _.readByte()?;
                    if (s < 32) return err.InvalidFormat;
                    return err.UnsupportedFeature;
                }
                if (ai == 25) {
                    const bits = _.readUint16()?;
                    let f: f64 = 0.0;
                    zig {
                        const h: f16 = @bitCast(bits);
                        f = @floatCast(h);
                    }
                    return BinValue.Float(f);
                }
                if (ai == 26) {
                    const bits = _.readUint32()?;
                    let f: f64 = 0.0;
                    zig {
                        const s: f32 = @bitCast(bits);
                        f = @floatCast(s);
                    }
                    return BinValue.Float(f);
                }
                if (ai == 27) {
                    const bits = _.readUint64()?;
                    let f: f64 = 0.0;
                    zig {
                        f = @bitCast(bits);
                    }
                    return BinValue.Float(f);
                }
                return err.InvalidFormat;
            },
            else => return err.InvalidFormat,
        }
    }
}

pub struct Cbor {
    static fn writeTypeAndArg(
        out: *OwnedBytes,
        major: u8,
        arg: u64,
    ): ! {
        const major_bits: u8 = (major & 0x07) << 5;
        if (arg <= 23) {
            out.appendByte(major_bits | (arg as u8)) catch return err.OutOfMemory;
            return;
        }
        if (arg <= 0xFF) {
            let buf: [2]u8 = [major_bits | 24, arg as u8];
            out.appendSlice(buf[0..2]) catch return err.OutOfMemory;
            return;
        }
        if (arg <= 0xFFFF) {
            let buf: [3]u8 = [
                major_bits | 25,
                ((arg >> 8) & 0xFF) as u8,
                (arg & 0xFF) as u8,
            ];
            out.appendSlice(buf[0..3]) catch return err.OutOfMemory;
            return;
        }
        if (arg <= 0xFFFF_FFFF) {
            let buf: [5]u8 = [
                major_bits | 26,
                ((arg >> 24) & 0xFF) as u8,
                ((arg >> 16) & 0xFF) as u8,
                ((arg >> 8) & 0xFF) as u8,
                (arg & 0xFF) as u8,
            ];
            out.appendSlice(buf[0..5]) catch return err.OutOfMemory;
            return;
        }
        let buf: [9]u8 = [
            major_bits | 27,
            ((arg >> 56) & 0xFF) as u8,
            ((arg >> 48) & 0xFF) as u8,
            ((arg >> 40) & 0xFF) as u8,
            ((arg >> 32) & 0xFF) as u8,
            ((arg >> 24) & 0xFF) as u8,
            ((arg >> 16) & 0xFF) as u8,
            ((arg >> 8) & 0xFF) as u8,
            (arg & 0xFF) as u8,
        ];
        out.appendSlice(buf[0..9]) catch return err.OutOfMemory;
    }

    static fn writeFloat(
        out: *OwnedBytes,
        v: f64,
    ): ! {
        zig {
            if (std.math.isNan(v)) {
                out.appendSlice(&[_]u8{ 0xF9, 0x7E, 0x00 }) catch return error.OutOfMemory;
                return;
            }
            const bits64: u64 = @bitCast(v);
            const f16_v: f16 = @floatCast(v);
            if (@as(u64, @bitCast(@as(f64, @floatCast(f16_v)))) == bits64) {
                const b16: u16 = @bitCast(f16_v);
                const buf = [3]u8{
                    0xF9,
                    @intCast((b16 >> 8) & 0xFF),
                    @intCast(b16 & 0xFF),
                };
                out.appendSlice(&buf) catch return error.OutOfMemory;
                return;
            }
            const f32_v: f32 = @floatCast(v);
            if (@as(u64, @bitCast(@as(f64, @floatCast(f32_v)))) == bits64) {
                const b32: u32 = @bitCast(f32_v);
                const buf = [5]u8{
                    0xFA,
                    @intCast((b32 >> 24) & 0xFF),
                    @intCast((b32 >> 16) & 0xFF),
                    @intCast((b32 >> 8) & 0xFF),
                    @intCast(b32 & 0xFF),
                };
                out.appendSlice(&buf) catch return error.OutOfMemory;
                return;
            }
            const buf = [9]u8{
                0xFB,
                @intCast((bits64 >> 56) & 0xFF),
                @intCast((bits64 >> 48) & 0xFF),
                @intCast((bits64 >> 40) & 0xFF),
                @intCast((bits64 >> 32) & 0xFF),
                @intCast((bits64 >> 24) & 0xFF),
                @intCast((bits64 >> 16) & 0xFF),
                @intCast((bits64 >> 8) & 0xFF),
                @intCast(bits64 & 0xFF),
            };
            out.appendSlice(&buf) catch return error.OutOfMemory;
        }
    }

    static fn encodeValue(
        out: *OwnedBytes,
        val: BinValue,
        depth: usize,
    ): ! {
        switch (val) {
            .Null => {
                out.appendByte(0xF6) catch return err.OutOfMemory;
            },
            .Bool b => {
                out.appendByte(if (b) 0xF5 else 0xF4) catch return err.OutOfMemory;
            },
            .Uint u => {
                Cbor.writeTypeAndArg(out, 0, u)?;
            },
            .Int i => {
                if (i >= 0) {
                    Cbor.writeTypeAndArg(out, 0, i as u64)?;
                } else {
                    let n: u64 = 0;
                    zig {
                        n = @intCast(-(i +% 1));
                    }
                    Cbor.writeTypeAndArg(out, 1, n)?;
                }
            },
            .Float f => {
                Cbor.writeFloat(out, f)?;
            },
            .Bytes bs => {
                Cbor.writeTypeAndArg(out, 2, bs.len as u64)?;
                out.appendSlice(bs) catch return err.OutOfMemory;
            },
            .Text s => {
                Cbor.writeTypeAndArg(out, 3, s.len as u64)?;
                out.appendSlice(s) catch return err.OutOfMemory;
            },
            .Array items => {
                if (depth >= CBOR_MAX_DEPTH) {
                    return err.MaxDepthExceeded;
                }
                Cbor.writeTypeAndArg(out, 4, items.len as u64)?;
                for (item of items) {
                    Cbor.encodeValue(out, item, depth + 1)?;
                }
            },
            .Map entries => {
                if (depth >= CBOR_MAX_DEPTH) {
                    return err.MaxDepthExceeded;
                }
                Cbor.writeTypeAndArg(out, 5, entries.len as u64)?;
                for (entry of entries) {
                    Cbor.encodeValue(out, entry.key, depth + 1)?;
                    Cbor.encodeValue(out, entry.val, depth + 1)?;
                }
            },
            .Tag t => {
                if (depth >= CBOR_MAX_DEPTH) {
                    return err.MaxDepthExceeded;
                }
                Cbor.writeTypeAndArg(out, 6, t.tag)?;
                Cbor.encodeValue(out, t.value.*, depth + 1)?;
            },
        }
    }

    pub static fn encode(alloc: std.mem.Allocator, val: BinValue): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        Cbor.encodeValue(&out, val, 0)?;
        return out.toOwnedSlice() catch return err.OutOfMemory;
    }

    pub static fn encodeDocument(alloc: std.mem.Allocator, doc: BinDocument): ([]u8)! {
        return Cbor.encode(alloc, doc.root);
    }

    /// Decodes CBOR bytes into a `BinValue` allocated directly from `alloc` (intended for Arena allocators).
    pub static fn decodeValue(alloc: std.mem.Allocator, bytes: []const u8): BinValue! {
        if (bytes.len == 0) {
            return err.UnexpectedEof;
        }
        let reader = CborReader{
            src: bytes,
            pos: 0,
            alloc: alloc,
        };
        const root = reader.readValue(0)?;
        if (reader.pos < reader.src.len) {
            return err.TrailingBytes;
        }
        return root;
    }

    /// Decodes CBOR bytes into an Arena-owned `BinDocument`. Call `doc.deinit()` when finished.
    pub static fn decode(alloc: std.mem.Allocator, bytes: []const u8): BinDocument! {
        let doc = BinDocument.create(alloc)?;
        errdefer doc.deinit();

        const arena_alloc = doc.allocator() ?? return err.OutOfMemory;
        doc.root = Cbor.decodeValue(arena_alloc, bytes)?;
        return doc;
    }
}

// ============================================================================
// RFC 8949 CborValue & Deterministic Canonical Encoding API (Section 4.2)
// ============================================================================

struct CanonicalMapItem {
    key_bytes: []u8 = "",
    val_bytes: []u8 = "",
}

fn canonicalItemLessThan(_: void, a: CanonicalMapItem, b: CanonicalMapItem): bool {
    return std.mem.order(u8, a.key_bytes, b.key_bytes) == .lt;
}

fn encodeCborValue(
    out: *OwnedBytes,
    alloc: std.mem.Allocator,
    value: CborValue,
    depth: usize,
    canonical: bool,
): ! {
    switch (value) {
        .unsigned u => {
            Cbor.writeTypeAndArg(out, 0, u) catch return err.OutOfMemory;
        },
        .negative i => {
            if (i >= 0) {
                Cbor.writeTypeAndArg(out, 0, i as u64) catch return err.OutOfMemory;
            } else {
                let n: u64 = 0;
                zig {
                    n = @intCast(-(i +% 1));
                }
                Cbor.writeTypeAndArg(out, 1, n) catch return err.OutOfMemory;
            }
        },
        .bytes bs => {
            Cbor.writeTypeAndArg(out, 2, bs.len as u64) catch return err.OutOfMemory;
            out.appendSlice(bs) catch return err.OutOfMemory;
        },
        .text s => {
            Cbor.writeTypeAndArg(out, 3, s.len as u64) catch return err.OutOfMemory;
            out.appendSlice(s) catch return err.OutOfMemory;
        },
        .array items => {
            if (depth >= CBOR_MAX_DEPTH) {
                return err.MaxDepthExceeded;
            }
            Cbor.writeTypeAndArg(out, 4, items.len as u64) catch return err.OutOfMemory;
            for (item of items) {
                encodeCborValue(out, alloc, item, depth + 1, canonical)?;
            }
        },
        .map entries => {
            if (depth >= CBOR_MAX_DEPTH) {
                return err.MaxDepthExceeded;
            }
            Cbor.writeTypeAndArg(out, 5, entries.len as u64) catch return err.OutOfMemory;
            if (!canonical || entries.len <= 1) {
                for (entry of entries) {
                    encodeCborValue(out, alloc, entry.key, depth + 1, canonical)?;
                    encodeCborValue(out, alloc, entry.value, depth + 1, canonical)?;
                }
                return;
            }

            let items = ManagedVec<CanonicalMapItem>.init(alloc);
            errdefer {
                for (it of items.asSlice()) {
                    unsafe {
                        alloc.free(it.key_bytes);
                        alloc.free(it.val_bytes);
                    }
                }
                items.deinit();
            }

            for (entry of entries) {
                let kbuf = OwnedBytes.init(alloc);
                errdefer kbuf.deinit();
                encodeCborValue(&kbuf, alloc, entry.key, depth + 1, true)?;
                const kb = kbuf.toOwnedSlice() catch return err.OutOfMemory;
                errdefer unsafe { alloc.free(kb); }

                let vbuf = OwnedBytes.init(alloc);
                errdefer vbuf.deinit();
                encodeCborValue(&vbuf, alloc, entry.value, depth + 1, true)?;
                const vb = vbuf.toOwnedSlice() catch return err.OutOfMemory;
                errdefer unsafe { alloc.free(vb); }

                items.push(CanonicalMapItem{ key_bytes: kb, val_bytes: vb }) catch return err.OutOfMemory;
            }

            std.sort.pdq(CanonicalMapItem, items.asMutSlice(), {}, canonicalItemLessThan);

            for (it of items.asSlice()) {
                out.appendSlice(it.key_bytes) catch return err.OutOfMemory;
                out.appendSlice(it.val_bytes) catch return err.OutOfMemory;
            }

            for (it of items.asSlice()) {
                unsafe {
                    alloc.free(it.key_bytes);
                    alloc.free(it.val_bytes);
                }
            }
            items.deinit();
        },
        .tag t => {
            if (depth >= CBOR_MAX_DEPTH) {
                return err.MaxDepthExceeded;
            }
            Cbor.writeTypeAndArg(out, 6, t.tag) catch return err.OutOfMemory;
            encodeCborValue(out, alloc, t.value.*, depth + 1, canonical)?;
        },
        .boolean b => {
            out.appendByte(if (b) 0xF5 else 0xF4) catch return err.OutOfMemory;
        },
        .null_val => {
            out.appendByte(0xF6) catch return err.OutOfMemory;
        },
        .undefined_val => {
            out.appendByte(0xF7) catch return err.OutOfMemory;
        },
        .float f => {
            Cbor.writeFloat(out, f) catch return err.OutOfMemory;
        },
    }
}

pub fn encode(allocator: std.mem.Allocator, value: CborValue): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    encodeCborValue(&out, allocator, value, 0, false)?;
    return out.toOwnedSlice() catch return err.OutOfMemory;
}

pub fn encodeCanonical(allocator: std.mem.Allocator, value: CborValue): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    encodeCborValue(&out, allocator, value, 0, true)?;
    return out.toOwnedSlice() catch return err.OutOfMemory;
}

struct CborValueReader {
    src: []const u8 = "",
    pos: usize = 0,
    alloc: std.mem.Allocator = undefined,
    max_depth: usize = CBOR_MAX_DEPTH,

    fn remaining(): usize {
        if (_.pos >= _.src.len) return 0;
        return _.src.len - _.pos;
    }

    fn readByte(*_): u8! {
        if (_.pos >= _.src.len) {
            return err.UnexpectedEof;
        }
        const b = _.src[_.pos];
        _.pos += 1;
        return b;
    }

    fn readSlice(*_, n: usize): ([]const u8)! {
        if (n > _.remaining()) {
            return err.UnexpectedEof;
        }
        const s = _.src[_.pos .. _.pos + n];
        _.pos += n;
        return s;
    }

    fn readUint16(*_): u16! {
        const s = _.readSlice(2)?;
        return ((s[0] as u16) << 8) | (s[1] as u16);
    }

    fn readUint32(*_): u32! {
        const s = _.readSlice(4)?;
        return ((s[0] as u32) << 24) |
            ((s[1] as u32) << 16) |
            ((s[2] as u32) << 8) |
            (s[3] as u32);
    }

    fn readUint64(*_): u64! {
        const s = _.readSlice(8)?;
        return ((s[0] as u64) << 56) |
            ((s[1] as u64) << 48) |
            ((s[2] as u64) << 40) |
            ((s[3] as u64) << 32) |
            ((s[4] as u64) << 24) |
            ((s[5] as u64) << 16) |
            ((s[6] as u64) << 8) |
            (s[7] as u64);
    }

    fn readArg(*_, ai: u8): u64! {
        if (ai < 24) {
            return ai as u64;
        }
        if (ai == 24) {
            return (_.readByte()?) as u64;
        }
        if (ai == 25) {
            return (_.readUint16()?) as u64;
        }
        if (ai == 26) {
            return (_.readUint32()?) as u64;
        }
        if (ai == 27) {
            return _.readUint64()?;
        }
        return err.InvalidAdditionalInfo;
    }

    fn readCborValue(*_, depth: usize): CborValue! {
        const ib = _.readByte()?;
        const major = ib >> 5;
        const ai = ib & 0x1F;

        switch (major) {
            0 => {
                if (ai == 31) return err.InvalidAdditionalInfo;
                const v = _.readArg(ai)?;
                return CborValue.makeUnsigned(v);
            },
            1 => {
                if (ai == 31) return err.InvalidAdditionalInfo;
                const n = _.readArg(ai)?;
                if (n > 9223372036854775807) {
                    return err.IntegerOverflow;
                }
                return CborValue.makeNegative(-1 - (n as i64));
            },
            2 => {
                if (ai == 31) return err.UnsupportedIndefinite;
                const len_u64 = _.readArg(ai)?;
                if (len_u64 > (_.remaining() as u64)) {
                    return err.UnexpectedEof;
                }
                const raw = _.readSlice(len_u64 as usize)?;
                unsafe {
                    const duped = _.alloc.dupe(u8, raw) catch return err.OutOfMemory;
                    return CborValue.makeBytes(duped);
                }
            },
            3 => {
                if (ai == 31) return err.UnsupportedIndefinite;
                const len_u64 = _.readArg(ai)?;
                if (len_u64 > (_.remaining() as u64)) {
                    return err.UnexpectedEof;
                }
                const raw = _.readSlice(len_u64 as usize)?;
                if (!std.unicode.utf8ValidateSlice(raw)) {
                    return err.InvalidUtf8;
                }
                unsafe {
                    const duped = _.alloc.dupe(u8, raw) catch return err.OutOfMemory;
                    return CborValue.makeText(duped);
                }
            },
            4 => {
                if (depth >= _.max_depth) {
                    return err.MaxDepthExceeded;
                }
                if (ai == 31) return err.UnsupportedIndefinite;
                const count_u64 = _.readArg(ai)?;
                if (count_u64 > (_.remaining() as u64)) {
                    return err.UnexpectedEof;
                }
                const count = count_u64 as usize;
                let items: []CborValue = undefined;
                unsafe {
                    items = _.alloc.alloc(CborValue, count) catch return err.OutOfMemory;
                }
                let decoded_count: usize = 0;
                errdefer {
                    let j: usize = 0;
                    while (j < decoded_count) : (j += 1) {
                        items[j].deinit(_.alloc);
                    }
                    unsafe { _.alloc.free(items); }
                }
                while (decoded_count < count) : (decoded_count += 1) {
                    items[decoded_count] = _.readCborValue(depth + 1)?;
                }
                return CborValue.makeArray(items);
            },
            5 => {
                if (depth >= _.max_depth) {
                    return err.MaxDepthExceeded;
                }
                if (ai == 31) return err.UnsupportedIndefinite;
                const count_u64 = _.readArg(ai)?;
                if (count_u64 > ((_.remaining() / 2) as u64)) {
                    return err.UnexpectedEof;
                }
                const count = count_u64 as usize;
                let entries: []CborMapEntry = undefined;
                unsafe {
                    entries = _.alloc.alloc(CborMapEntry, count) catch return err.OutOfMemory;
                }
                let decoded_count: usize = 0;
                errdefer {
                    let j: usize = 0;
                    while (j < decoded_count) : (j += 1) {
                        entries[j].key.deinit(_.alloc);
                        entries[j].value.deinit(_.alloc);
                    }
                    unsafe { _.alloc.free(entries); }
                }
                while (decoded_count < count) : (decoded_count += 1) {
                    let k = _.readCborValue(depth + 1)?;
                    errdefer k.deinit(_.alloc);
                    const v = _.readCborValue(depth + 1)?;
                    entries[decoded_count] = CborMapEntry{ key: k, value: v };
                }
                return CborValue.makeMap(entries);
            },
            6 => {
                if (depth >= _.max_depth) {
                    return err.MaxDepthExceeded;
                }
                if (ai == 31) return err.InvalidAdditionalInfo;
                const tag_num = _.readArg(ai)?;
                let inner = _.readCborValue(depth + 1)?;
                errdefer inner.deinit(_.alloc);
                unsafe {
                    let boxed = _.alloc.create(CborValue) catch return err.OutOfMemory;
                    boxed.* = inner;
                    return CborValue.makeTag(tag_num, boxed);
                }
            },
            7 => {
                if (ai == 20) return CborValue.makeBool(false);
                if (ai == 21) return CborValue.makeBool(true);
                if (ai == 22) return .null_val;
                if (ai == 23) return .undefined_val;
                if (ai == 24) {
                    const s = _.readByte()?;
                    if (s < 32) return err.InvalidAdditionalInfo;
                    return err.InvalidAdditionalInfo;
                }
                if (ai == 25) {
                    const bits = _.readUint16()?;
                    let f: f64 = 0.0;
                    zig {
                        const h: f16 = @bitCast(bits);
                        f = @floatCast(h);
                    }
                    return CborValue.makeFloat(f);
                }
                if (ai == 26) {
                    const bits = _.readUint32()?;
                    let f: f64 = 0.0;
                    zig {
                        const s: f32 = @bitCast(bits);
                        f = @floatCast(s);
                    }
                    return CborValue.makeFloat(f);
                }
                if (ai == 27) {
                    const bits = _.readUint64()?;
                    let f: f64 = 0.0;
                    zig {
                        f = @bitCast(bits);
                    }
                    return CborValue.makeFloat(f);
                }
                if (ai == 31) return err.InvalidBreak;
                return err.InvalidAdditionalInfo;
            },
            else => return err.InvalidAdditionalInfo,
        }
    }
}

pub fn decodeWithMaxDepth(allocator: std.mem.Allocator, bytes: []const u8, max_depth: usize): CborValue! {
    if (bytes.len == 0) {
        return err.UnexpectedEof;
    }
    let reader = CborValueReader{
        src: bytes,
        pos: 0,
        alloc: allocator,
        max_depth: max_depth,
    };
    let root = reader.readCborValue(0)?;
    if (reader.pos < reader.src.len) {
        root.deinit(allocator);
        return err.TrailingBytes;
    }
    return root;
}

pub fn decode(allocator: std.mem.Allocator, bytes: []const u8): CborValue! {
    return decodeWithMaxDepth(allocator, bytes, CBOR_MAX_DEPTH);
}
