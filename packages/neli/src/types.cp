// Core buffer, cursor, bitflags, and multicast group utilities (mirrors neli/src/types.rs & utils.rs).
const std = @import("std");
import { NLMSG_ALIGNTO, alignPadding, nlmsgAlign } from "./consts_nl.cp";

/// Core error set for neli serialization, deserialization, socket, and router operations.
pub const NeliErr = error{
    UnexpectedEof,
    BufferTooSmall,
    InvalidLength,
    InvalidHeader,
    InvalidAttribute,
    InvalidPayload,
    InvalidUtf8,
    InvalidCString,
    KernelError,
    NoAckReceived,
    SequenceMismatch,
    FamilyNotFound,
    GroupNotFound,
    SocketClosed,
    OutOfMemory,
    IoFailure,
};

/// Owned byte buffer matching `neli::types::Buffer`.
pub struct Buffer {
    allocator: std.mem.Allocator;
    data: std.ArrayListUnmanaged(u8);

    pub static fn init(allocator: std.mem.Allocator): Buffer {
        return .{
            .allocator = allocator,
            .data = .empty,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, bytes: []const u8): Buffer! {
        let out = Buffer.init(allocator);
        errdefer out.deinit();
        try out.data.appendSlice(allocator, bytes);
        return out;
    }

    pub fn deinit(*_) {
        _.data.deinit(_.allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): Buffer! {
        return Buffer.fromSlice(allocator, _.data.items);
    }

    pub fn len(): usize {
        return _.data.items.len;
    }

    pub fn isEmpty(): bool {
        return _.data.items.len == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.data.items;
    }

    pub fn asMutSlice(*_): []u8 {
        return _.data.items;
    }

    pub fn clear(*_) {
        _.data.clearRetainingCapacity();
    }

    pub fn appendSlice(*_, bytes: []const u8): void! {
        try _.data.appendSlice(_.allocator, bytes);
    }

    pub fn appendByte(*_, b: u8): void! {
        try _.data.append(_.allocator, b);
    }

    pub fn appendU16Le(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .little);
        try _.data.appendSlice(_.allocator, &tmp);
    }

    pub fn appendU32Le(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .little);
        try _.data.appendSlice(_.allocator, &tmp);
    }

    pub fn appendI32Le(*_, v: i32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(i32, &tmp, v, .little);
        try _.data.appendSlice(_.allocator, &tmp);
    }

    pub fn appendU64Le(*_, v: u64): void! {
        let tmp: [8]u8 = undefined;
        std.mem.writeInt(u64, &tmp, v, .little);
        try _.data.appendSlice(_.allocator, &tmp);
    }

    pub fn appendU16Be(*_, v: u16): void! {
        let tmp: [2]u8 = undefined;
        std.mem.writeInt(u16, &tmp, v, .big);
        try _.data.appendSlice(_.allocator, &tmp);
    }

    pub fn appendU32Be(*_, v: u32): void! {
        let tmp: [4]u8 = undefined;
        std.mem.writeInt(u32, &tmp, v, .big);
        try _.data.appendSlice(_.allocator, &tmp);
    }

    /// Append a NUL-terminated C string.
    pub fn appendCString(*_, s: []const u8): void! {
        try _.data.appendSlice(_.allocator, s);
        try _.data.append(_.allocator, 0);
    }

    /// Pad the buffer length to the next 4-byte Netlink alignment boundary with zero bytes.
    pub fn padToAlign(*_): void! {
        const pad = alignPadding(_.data.items.len);
        let i: usize = 0;
        while (i < pad) {
            try _.data.append(_.allocator, 0);
            i += 1;
        }
    }

    pub fn eqlSlice(other: []const u8): bool {
        return std.mem.eql(u8, _.data.items, other);
    }
}

/// Zero-copy binary reader cursor over a byte slice.
pub struct ByteReader {
    data: []const u8;
    pos: usize = 0;

    pub static fn init(data: []const u8): ByteReader {
        return .{ .data = data, .pos = 0 };
    }

    pub fn remaining(): usize {
        return _.data.len - _.pos;
    }

    pub fn isEmpty(): bool {
        return _.pos >= _.data.len;
    }

    pub fn position(): usize {
        return _.pos;
    }

    pub fn remainingSlice(): []const u8 {
        return _.data[_.pos..];
    }

    pub fn readBytes(*_, n: usize): ([]const u8)! {
        if (_.remaining() < n) {
            return NeliErr.UnexpectedEof;
        }
        const out = _.data[_.pos.._.pos + n];
        _.pos += n;
        return out;
    }

    pub fn readU8(*_): u8! {
        const b = try _.readBytes(1);
        return b[0];
    }

    pub fn readU16Le(*_): u16! {
        const b = try _.readBytes(2);
        return std.mem.readInt(u16, b[0..2], .little);
    }

    pub fn readU32Le(*_): u32! {
        const b = try _.readBytes(4);
        return std.mem.readInt(u32, b[0..4], .little);
    }

    pub fn readI32Le(*_): i32! {
        const b = try _.readBytes(4);
        return std.mem.readInt(i32, b[0..4], .little);
    }

    pub fn readU64Le(*_): u64! {
        const b = try _.readBytes(8);
        return std.mem.readInt(u64, b[0..8], .little);
    }

    pub fn readU16Be(*_): u16! {
        const b = try _.readBytes(2);
        return std.mem.readInt(u16, b[0..2], .big);
    }

    pub fn readU32Be(*_): u32! {
        const b = try _.readBytes(4);
        return std.mem.readInt(u32, b[0..4], .big);
    }

    pub fn skip(*_, n: usize): void! {
        if (_.remaining() < n) {
            return NeliErr.UnexpectedEof;
        }
        _.pos += n;
    }

    /// Skip trailing alignment padding up to the next 4-byte boundary.
    pub fn skipAlignPadding(*_, unaligned_len: usize) {
        const pad = alignPadding(unaligned_len);
        const step = @min(pad, _.remaining());
        _.pos += step;
    }
}

/// Parse a NUL-terminated string from a byte slice (stripping trailing NUL).
pub fn parseCStringSlice(raw: []const u8): []const u8 {
    if (nul := std.mem.indexOfScalar(u8, raw, 0)) {
        return raw[0..nul];
    }
    return raw;
}

/// Netlink multicast group set supporting both legacy 32-bit bitmask and extended group IDs
/// (mirrors `neli::utils::Groups`).
pub struct Groups {
    allocator: std.mem.Allocator;
    groups: std.ArrayListUnmanaged(u32);

    pub static fn empty(allocator: std.mem.Allocator): Groups {
        return .{
            .allocator = allocator,
            .groups = .empty,
        };
    }

    pub static fn fromBitmask(allocator: std.mem.Allocator, bitmask: u32): Groups! {
        let g = Groups.empty(allocator);
        errdefer g.deinit();
        let bit: u5 = 0;
        let i: u32 = 0;
        while (i < 32) {
            bit = @intCast(i);
            if ((bitmask & (@as(u32, 1) << bit)) != 0) {
                try g.addGroup(i + 1);
            }
            i += 1;
        }
        return g;
    }

    pub fn deinit(*_) {
        _.groups.deinit(_.allocator);
    }

    pub fn addGroup(*_, group_id: u32): void! {
        if (group_id == 0 || _.contains(group_id)) {
            return;
        }
        try _.groups.append(_.allocator, group_id);
    }

    pub fn removeGroup(*_, group_id: u32): bool {
        let i: usize = 0;
        while (i < _.groups.items.len) {
            if (_.groups.items[i] == group_id) {
                * = _.groups.swapRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn contains(group_id: u32): bool {
        let i: usize = 0;
        while (i < _.groups.items.len) {
            if (_.groups.items[i] == group_id) return true;
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.groups.items.len;
    }

    pub fn isEmpty(): bool {
        return _.groups.items.len == 0;
    }

    /// Convert groups `1..=32` into a legacy 32-bit `nl_groups` bind bitmask.
    pub fn asBitmask(): u32 {
        let mask: u32 = 0;
        let i: usize = 0;
        while (i < _.groups.items.len) {
            const gid = _.groups.items[i];
            if (gid >= 1 && gid <= 32) {
                const shift: u5 = @intCast(gid - 1);
                mask |= @as(u32, 1) << shift;
            }
            i += 1;
        }
        return mask;
    }

    pub fn asSlice(): []const u32 {
        return _.groups.items;
    }
}

/// 16-bit Netlink flag set helper (`neli::consts::nl::NlmFFlags`).
pub struct NlmFFlags {
    bits: u16 = 0;

    pub static fn empty(): NlmFFlags {
        return .{ .bits = 0 };
    }

    pub static fn fromBits(bits: u16): NlmFFlags {
        return .{ .bits = bits };
    }

    pub fn rawBits(): u16 {
        return _.bits;
    }

    pub fn set(*_, mask: u16) {
        _.bits |= mask;
    }

    pub fn clear(*_, mask: u16) {
        _.bits &= (~mask);
    }

    pub fn contains(mask: u16): bool {
        return (_.bits & mask) == mask;
    }

    pub fn with(mask: u16): NlmFFlags {
        return .{ .bits = _.bits | mask };
    }

    pub fn eql(other: NlmFFlags): bool {
        return _.bits == other.bits;
    }
}
