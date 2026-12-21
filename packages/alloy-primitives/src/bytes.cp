// Dynamic byte buffer `Bytes` & `BytesMut` for alloy-primitives
// Ported from alloy-primitives/src/bytes/{mod,rlp,borsh,serde,rkyv}.rs
const std = @import("std");
import {
    AlloyErr, Ordering, cmpBytes, eqlBytes, ctEqlBytes, isZeroBytes,
    rlpEncodeBytes, rlpDecodeBytes,
} from "./errors.cp";
import {
    hexEncode, hexEncodeUpper, hexEncodePrefixed, hexEncodePrefixedUpper,
    hexDecode, hexDecodeStrict, hexEncodeTruncated, parseHexLiteral,
} from "./hex_codec.cp";
import { keccak256Raw, fnv1a64 } from "./keccak.cp";

pub struct Bytes {
    pub data: []u8 = &.{},
    pub alloc: std.mem.Allocator? = null;

    pub static fn empty(): Bytes {
        return Bytes{};
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, src: []const u8): !Bytes {
        if (src.len == 0) {
            return Bytes{ data: &.{}, alloc: alloc };
        }
        let buf = unsafe { alloc.alloc(u8, src.len) }?;
        @memcpy(buf, src);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub static fn fromOwned(alloc: std.mem.Allocator, owned: []u8): Bytes {
        return Bytes{ data: owned, alloc: alloc };
    }

    pub static fn fromByte(alloc: std.mem.Allocator, b: u8): !Bytes {
        let buf = unsafe { alloc.alloc(u8, 1) }?;
        buf[0] = b;
        return Bytes{ data: buf, alloc: alloc };
    }

    pub static fn repeat(alloc: std.mem.Allocator, b: u8, count: usize): !Bytes {
        if (count == 0) {
            return Bytes{ data: &.{}, alloc: alloc };
        }
        let buf = unsafe { alloc.alloc(u8, count) }?;
        @memset(buf, b);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub static fn zeroes(alloc: std.mem.Allocator, count: usize): !Bytes {
        return Bytes.repeat(alloc, 0, count);
    }

    pub static fn fromHex(alloc: std.mem.Allocator, hex_str: string): !Bytes {
        const decoded = hexDecode(alloc, hex_str)?;
        return Bytes{ data: decoded, alloc: alloc };
    }

    pub static fn fromHexStrict(alloc: std.mem.Allocator, hex_str: string): !Bytes {
        const decoded = hexDecodeStrict(alloc, hex_str)?;
        return Bytes{ data: decoded, alloc: alloc };
    }

    pub static fn fromHexLiteral(alloc: std.mem.Allocator, lit: string): !Bytes {
        const decoded = parseHexLiteral(alloc, lit)?;
        return Bytes{ data: decoded, alloc: alloc };
    }

    pub static fn fromU64Be(alloc: std.mem.Allocator, val: u64): !Bytes {
        let buf = unsafe { alloc.alloc(u8, 8) }?;
        std.mem.writeInt(u64, buf[0..8], val, .big);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub static fn fromU64Le(alloc: std.mem.Allocator, val: u64): !Bytes {
        let buf = unsafe { alloc.alloc(u8, 8) }?;
        std.mem.writeInt(u64, buf[0..8], val, .little);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub static fn fromU32Be(alloc: std.mem.Allocator, val: u32): !Bytes {
        let buf = unsafe { alloc.alloc(u8, 4) }?;
        std.mem.writeInt(u32, buf[0..4], val, .big);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub static fn fromU32Le(alloc: std.mem.Allocator, val: u32): !Bytes {
        let buf = unsafe { alloc.alloc(u8, 4) }?;
        std.mem.writeInt(u32, buf[0..4], val, .little);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub static fn concat(alloc: std.mem.Allocator, slices: []const []const u8): !Bytes {
        let total: usize = 0;
        let i: usize = 0;
        while (i < slices.len) {
            total += slices[i].len;
            i += 1;
        }
        if (total == 0) {
            return Bytes{ data: &.{}, alloc: alloc };
        }
        let buf = unsafe { alloc.alloc(u8, total) }?;
        let pos: usize = 0;
        i = 0;
        while (i < slices.len) {
            const s = slices[i];
            if (s.len > 0) {
                @memcpy(buf[pos..(pos + s.len)], s);
                pos += s.len;
            }
            i += 1;
        }
        return Bytes{ data: buf, alloc: alloc };
    }

    pub fn deinit(*_) {
        if (a := _.alloc) {
            if (_.data.len > 0) {
                a.free(_.data);
            }
        }
        _.data = &.{};
        _.alloc = null;
    }

    pub fn clone(alloc: std.mem.Allocator): !Bytes {
        return Bytes.fromSlice(alloc, _.data);
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn isZero(): bool {
        return isZeroBytes(_.data);
    }

    pub fn asSlice(): []const u8 {
        return _.data;
    }

    pub fn asMutSlice(*_): []u8 {
        return _.data;
    }

    pub fn get(index: usize): u8? {
        if (index >= _.data.len) {
            return null;
        }
        return _.data[index];
    }

    pub fn first(): u8? {
        if (_.data.len == 0) { return null; }
        return _.data[0];
    }

    pub fn last(): u8? {
        if (_.data.len == 0) { return null; }
        return _.data[_.data.len - 1];
    }

    pub fn slice(alloc: std.mem.Allocator, start: usize, end: usize): !Bytes {
        if (start > end || end > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        return Bytes.fromSlice(alloc, _.data[start..end]);
    }

    pub fn sliceView(start: usize, end: usize): ![]const u8 {
        if (start > end || end > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        return _.data[start..end];
    }

    pub fn startsWith(prefix: []const u8): bool {
        if (prefix.len > _.data.len) {
            return false;
        }
        return std.mem.eql(u8, _.data[0..prefix.len], prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        if (suffix.len > _.data.len) {
            return false;
        }
        return std.mem.eql(u8, _.data[(_.data.len - suffix.len)..], suffix);
    }

    pub fn contains(needle: []const u8): bool {
        return std.mem.indexOf(u8, _.data, needle) != null;
    }

    pub fn indexOf(needle: []const u8): usize? {
        return std.mem.indexOf(u8, _.data, needle);
    }

    pub fn indexOfByte(b: u8): usize? {
        return std.mem.indexOfScalar(u8, _.data, b);
    }

    pub fn lastIndexOfByte(b: u8): usize? {
        return std.mem.lastIndexOfScalar(u8, _.data, b);
    }

    pub fn eql(other: Bytes): bool {
        return eqlBytes(_.data, other.data);
    }

    pub fn eqlSlice(other: []const u8): bool {
        return eqlBytes(_.data, other);
    }

    pub fn ctEql(other: Bytes): bool {
        return ctEqlBytes(_.data, other.data);
    }

    pub fn cmp(other: Bytes): Ordering {
        return cmpBytes(_.data, other.data);
    }

    pub fn hash64(): u64 {
        return fnv1a64(_.data);
    }

    pub fn keccak256(): [32]u8 {
        return keccak256Raw(_.data);
    }

    pub fn toHex(alloc: std.mem.Allocator): ![]u8 {
        return hexEncodePrefixed(alloc, _.data);
    }

    pub fn toHexNoPrefix(alloc: std.mem.Allocator): ![]u8 {
        return hexEncode(alloc, _.data);
    }

    pub fn toHexUpper(alloc: std.mem.Allocator): ![]u8 {
        return hexEncodePrefixedUpper(alloc, _.data);
    }

    pub fn toHexUpperNoPrefix(alloc: std.mem.Allocator): ![]u8 {
        return hexEncodeUpper(alloc, _.data);
    }

    pub fn toHexTruncated(alloc: std.mem.Allocator, max_bytes: usize): ![]u8 {
        return hexEncodeTruncated(alloc, _.data, max_bytes);
    }

    pub fn leftPad(alloc: std.mem.Allocator, target_len: usize): !Bytes {
        if (_.data.len >= target_len) {
            return Bytes.fromSlice(alloc, _.data);
        }
        let buf = unsafe { alloc.alloc(u8, target_len) }?;
        const pad = target_len - _.data.len;
        @memset(buf[0..pad], 0);
        @memcpy(buf[pad..target_len], _.data);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub fn rightPad(alloc: std.mem.Allocator, target_len: usize): !Bytes {
        if (_.data.len >= target_len) {
            return Bytes.fromSlice(alloc, _.data);
        }
        let buf = unsafe { alloc.alloc(u8, target_len) }?;
        @memcpy(buf[0.._.data.len], _.data);
        @memset(buf[_.data.len..target_len], 0);
        return Bytes{ data: buf, alloc: alloc };
    }

    pub fn trimLeadingZeros(): []const u8 {
        let i: usize = 0;
        while (i < _.data.len && _.data[i] == 0) {
            i += 1;
        }
        return _.data[i..];
    }

    pub fn trimTrailingZeros(): []const u8 {
        let end = _.data.len;
        while (end > 0 && _.data[end - 1] == 0) {
            end -= 1;
        }
        return _.data[0..end];
    }

    pub fn xorWith(alloc: std.mem.Allocator, other: Bytes): !Bytes {
        if (_.data.len != other.data.len) {
            return AlloyErr.InvalidFixedBytesLength;
        }
        let buf = unsafe { alloc.alloc(u8, _.data.len) }?;
        let i: usize = 0;
        while (i < _.data.len) {
            buf[i] = _.data[i] ^ other.data[i];
            i += 1;
        }
        return Bytes{ data: buf, alloc: alloc };
    }

    pub fn rlpEncode(alloc: std.mem.Allocator): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        rlpEncodeBytes(_.data, &out, alloc)?;
        return out.toOwnedSlice(alloc);
    }

    pub static fn rlpDecode(alloc: std.mem.Allocator, input: []const u8): !Bytes {
        const decoded = rlpDecodeBytes(input)?;
        return Bytes.fromSlice(alloc, decoded.payload);
    }

    pub fn borshEncode(alloc: std.mem.Allocator): ![]u8 {
        let buf = unsafe { alloc.alloc(u8, 4 + _.data.len) }?;
        std.mem.writeInt(u32, buf[0..4], _.data.len as u32, .little);
        if (_.data.len > 0) {
            @memcpy(buf[4..], _.data);
        }
        return buf;
    }

    pub static fn borshDecode(alloc: std.mem.Allocator, input: []const u8): !Bytes {
        if (input.len < 4) {
            return AlloyErr.BorshUnexpectedEof;
        }
        const n = std.mem.readInt(u32, input[0..4], .little) as usize;
        if (input.len < 4 + n) {
            return AlloyErr.BorshUnexpectedEof;
        }
        return Bytes.fromSlice(alloc, input[4..(4 + n)]);
    }

    pub fn toJsonString(alloc: std.mem.Allocator): ![]u8 {
        let out = unsafe { alloc.alloc(u8, _.data.len * 2 + 4) }?;
        out[0] = '"';
        out[1] = '0';
        out[2] = 'x';
        const hex_part = hexEncode(alloc, _.data)?;
        defer { unsafe { alloc.free(hex_part); } }
        @memcpy(out[3..(3 + hex_part.len)], hex_part);
        out[3 + hex_part.len] = '"';
        return out;
    }

    pub static fn fromJsonString(alloc: std.mem.Allocator, json_str: string): !Bytes {
        if (json_str.len < 2 || json_str[0] != '"' || json_str[json_str.len - 1] != '"') {
            return AlloyErr.InvalidHexCharacter;
        }
        return Bytes.fromHex(alloc, json_str[1..(json_str.len - 1)]);
    }

    pub fn toUtf8String(): !string {
        if (!std.unicode.utf8ValidateSlice(_.data)) {
            return AlloyErr.InvalidUtf8;
        }
        return _.data;
    }

    pub fn countByte(b: u8): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.data.len) {
            if (_.data[i] == b) {
                c += 1;
            }
            i += 1;
        }
        return c;
    }

    pub fn countOnes(): usize {
        let c: usize = 0;
        let i: usize = 0;
        while (i < _.data.len) {
            c += @popCount(_.data[i]) as usize;
            i += 1;
        }
        return c;
    }
}

pub struct BytesMut {
    pub list: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    pub alloc: std.mem.Allocator;

    pub static fn init(alloc: std.mem.Allocator): BytesMut {
        return BytesMut{ list: std.ArrayListUnmanaged(u8).empty, alloc: alloc };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !BytesMut {
        let l: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
        l.ensureTotalCapacity(alloc, cap)?;
        return BytesMut{ list: l, alloc: alloc };
    }

    pub fn deinit(*_) {
        _.list.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.list.items.len;
    }

    pub fn isEmpty(): bool {
        return _.list.items.len == 0;
    }

    pub fn capacity(): usize {
        return _.list.capacity;
    }

    pub fn clear(*_) {
        _.list.clearRetainingCapacity();
    }

    pub fn reserve(*_, additional: usize): !void {
        _.list.ensureUnusedCapacity(_.alloc, additional)?;
    }

    pub fn putU8(*_, v: u8): !void {
        _.list.append(_.alloc, v)?;
    }

    pub fn putU16Be(*_, v: u16): !void {
        let buf: [2]u8 = [0; 2];
        std.mem.writeInt(u16, &buf, v, .big);
        _.list.appendSlice(_.alloc, &buf)?;
    }

    pub fn putU16Le(*_, v: u16): !void {
        let buf: [2]u8 = [0; 2];
        std.mem.writeInt(u16, &buf, v, .little);
        _.list.appendSlice(_.alloc, &buf)?;
    }

    pub fn putU32Be(*_, v: u32): !void {
        let buf: [4]u8 = [0; 4];
        std.mem.writeInt(u32, &buf, v, .big);
        _.list.appendSlice(_.alloc, &buf)?;
    }

    pub fn putU32Le(*_, v: u32): !void {
        let buf: [4]u8 = [0; 4];
        std.mem.writeInt(u32, &buf, v, .little);
        _.list.appendSlice(_.alloc, &buf)?;
    }

    pub fn putU64Be(*_, v: u64): !void {
        let buf: [8]u8 = [0; 8];
        std.mem.writeInt(u64, &buf, v, .big);
        _.list.appendSlice(_.alloc, &buf)?;
    }

    pub fn putU64Le(*_, v: u64): !void {
        let buf: [8]u8 = [0; 8];
        std.mem.writeInt(u64, &buf, v, .little);
        _.list.appendSlice(_.alloc, &buf)?;
    }

    pub fn putSlice(*_, data: []const u8): !void {
        _.list.appendSlice(_.alloc, data)?;
    }

    pub fn putZeros(*_, count: usize): !void {
        _.list.appendNTimes(_.alloc, 0, count)?;
    }

    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.list.items.len) {
            _.list.shrinkRetainingCapacity(new_len);
        }
    }

    pub fn asSlice(): []const u8 {
        return _.list.items;
    }

    pub fn freeze(*_): !Bytes {
        const owned = _.list.toOwnedSlice(_.alloc)?;
        return Bytes{ data: owned, alloc: _.alloc };
    }
}

pub struct ByteCursor {
    pub data: []const u8;
    pub pos: usize = 0;

    pub static fn init(data: []const u8): ByteCursor {
        return ByteCursor{ data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn hasRemaining(): bool {
        return _.pos < _.data.len;
    }

    pub fn remainingSlice(): []const u8 {
        return _.data[_.pos..];
    }

    pub fn advance(*_, n: usize): !void {
        if (_.pos + n > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        _.pos += n;
    }

    pub fn readU8(*_): !u8 {
        if (_.pos + 1 > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readU16Be(*_): !u16 {
        if (_.pos + 2 > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        const v = std.mem.readInt(u16, _.data[_.pos..(_.pos + 2)][0..2], .big);
        _.pos += 2;
        return v;
    }

    pub fn readU32Be(*_): !u32 {
        if (_.pos + 4 > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        const v = std.mem.readInt(u32, _.data[_.pos..(_.pos + 4)][0..4], .big);
        _.pos += 4;
        return v;
    }

    pub fn readU64Be(*_): !u64 {
        if (_.pos + 8 > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        const v = std.mem.readInt(u64, _.data[_.pos..(_.pos + 8)][0..8], .big);
        _.pos += 8;
        return v;
    }

    pub fn readSlice(*_, n: usize): ![]const u8 {
        if (_.pos + n > _.data.len) {
            return AlloyErr.OutOfBounds;
        }
        const s = _.data[_.pos..(_.pos + n)];
        _.pos += n;
        return s;
    }
}
