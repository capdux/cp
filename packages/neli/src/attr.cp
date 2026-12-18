// Netlink attributes: Nlattr, Rtattr, AttrHandle, AttrHandleMut, and nested attribute builders
// (mirrors neli/src/attr.rs, neli/src/iter.rs, and attribute helpers in genl.rs / rtnl.rs).
const std = @import("std");
import { NLA_HDRLEN, NlaFlags, alignPadding, nlaAlign } from "./consts_nl.cp";
import { Buffer, ByteReader, NeliErr, parseCStringSlice } from "./types.cp";

/// Parsed 4-byte Netlink attribute header (`nla_len`, `nla_type` with nested/byteorder flags).
pub struct AttrHeader {
    nla_len: u16 = 4;
    nla_type: u16 = 0;

    pub static fn init(attr_type: u16, payload_len: usize, is_nested: bool, is_net_byteorder: bool): AttrHeader! {
        const total = NLA_HDRLEN + payload_len;
        if (total > 0xFFFF) {
            return NeliErr.InvalidLength;
        }
        let raw_type = attr_type & NlaFlags.TYPE_MASK;
        if (is_nested) raw_type |= NlaFlags.F_NESTED;
        if (is_net_byteorder) raw_type |= NlaFlags.F_NET_BYTEORDER;
        return .{
            .nla_len = @intCast(total),
            .nla_type = raw_type,
        };
    }

    pub fn attrType(): u16 {
        return _.nla_type & NlaFlags.TYPE_MASK;
    }

    pub fn isNested(): bool {
        return (_.nla_type & NlaFlags.F_NESTED) != 0;
    }

    pub fn isNetByteorder(): bool {
        return (_.nla_type & NlaFlags.F_NET_BYTEORDER) != 0;
    }

    pub fn payloadLen(): usize {
        if (_.nla_len < NLA_HDRLEN) return 0;
        return @as(usize, _.nla_len) - NLA_HDRLEN;
    }

    pub fn alignedTotalLen(): usize {
        return nlaAlign(@as(usize, _.nla_len));
    }
}

/// Owned Generic/RTNetlink attribute (`Nlattr` / `Rtattr`).
pub struct Nlattr {
    nla_type: u16;
    is_nested: bool = false;
    is_net_byteorder: bool = false;
    payload: Buffer;

    pub static fn initBytes(allocator: std.mem.Allocator, attr_type: u16, bytes: []const u8): Nlattr! {
        const buf = try Buffer.fromSlice(allocator, bytes);
        return .{
            .nla_type = attr_type & NlaFlags.TYPE_MASK,
            .is_nested = false,
            .is_net_byteorder = false,
            .payload = buf,
        };
    }

    pub static fn initFlag(allocator: std.mem.Allocator, attr_type: u16): Nlattr! {
        return Nlattr.initBytes(allocator, attr_type, "");
    }

    pub static fn initU8(allocator: std.mem.Allocator, attr_type: u16, val: u8): Nlattr! {
        const b: [1]u8 = [val];
        return Nlattr.initBytes(allocator, attr_type, &b);
    }

    pub static fn initU16(allocator: std.mem.Allocator, attr_type: u16, val: u16): Nlattr! {
        let b: [2]u8 = undefined;
        std.mem.writeInt(u16, &b, val, .little);
        return Nlattr.initBytes(allocator, attr_type, &b);
    }

    pub static fn initU32(allocator: std.mem.Allocator, attr_type: u16, val: u32): Nlattr! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(u32, &b, val, .little);
        return Nlattr.initBytes(allocator, attr_type, &b);
    }

    pub static fn initI32(allocator: std.mem.Allocator, attr_type: u16, val: i32): Nlattr! {
        let b: [4]u8 = undefined;
        std.mem.writeInt(i32, &b, val, .little);
        return Nlattr.initBytes(allocator, attr_type, &b);
    }

    pub static fn initU64(allocator: std.mem.Allocator, attr_type: u16, val: u64): Nlattr! {
        let b: [8]u8 = undefined;
        std.mem.writeInt(u64, &b, val, .little);
        return Nlattr.initBytes(allocator, attr_type, &b);
    }

    pub static fn initString(allocator: std.mem.Allocator, attr_type: u16, text: []const u8): Nlattr! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try buf.appendCString(text);
        return .{
            .nla_type = attr_type & NlaFlags.TYPE_MASK,
            .is_nested = false,
            .is_net_byteorder = false,
            .payload = buf,
        };
    }

    pub static fn initNested(allocator: std.mem.Allocator, attr_type: u16, children: []const Nlattr): Nlattr! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        let i: usize = 0;
        while (i < children.len) {
            try children[i].serialize(&buf);
            i += 1;
        }
        return .{
            .nla_type = attr_type & NlaFlags.TYPE_MASK,
            .is_nested = true,
            .is_net_byteorder = false,
            .payload = buf,
        };
    }

    pub fn deinit(*_) {
        _.payload.deinit();
    }

    pub fn clone(allocator: std.mem.Allocator): Nlattr! {
        return .{
            .nla_type = _.nla_type,
            .is_nested = _.is_nested,
            .is_net_byteorder = _.is_net_byteorder,
            .payload = try _.payload.clone(allocator),
        };
    }

    pub fn attrType(): u16 {
        return _.nla_type;
    }

    pub fn payloadBytes(): []const u8 {
        return _.payload.asSlice();
    }

    pub fn unalignedLen(): usize {
        return NLA_HDRLEN + _.payload.len();
    }

    pub fn alignedLen(): usize {
        return nlaAlign(_.unalignedLen());
    }

    pub fn getPayloadAsU8(): u8! {
        const s = _.payload.asSlice();
        if (s.len < 1) return NeliErr.InvalidPayload;
        return s[0];
    }

    pub fn getPayloadAsU16(): u16! {
        const s = _.payload.asSlice();
        if (s.len < 2) return NeliErr.InvalidPayload;
        return std.mem.readInt(u16, s[0..2], .little);
    }

    pub fn getPayloadAsU32(): u32! {
        const s = _.payload.asSlice();
        if (s.len < 4) return NeliErr.InvalidPayload;
        return std.mem.readInt(u32, s[0..4], .little);
    }

    pub fn getPayloadAsI32(): i32! {
        const s = _.payload.asSlice();
        if (s.len < 4) return NeliErr.InvalidPayload;
        return std.mem.readInt(i32, s[0..4], .little);
    }

    pub fn getPayloadAsU64(): u64! {
        const s = _.payload.asSlice();
        if (s.len < 8) return NeliErr.InvalidPayload;
        return std.mem.readInt(u64, s[0..8], .little);
    }

    pub fn getPayloadAsString(): []const u8 {
        return parseCStringSlice(_.payload.asSlice());
    }

    /// Serialize this attribute (with 4-byte alignment padding) into `dst`.
    pub fn serialize(dst: *Buffer): void! {
        const hdr = try AttrHeader.init(_.nla_type, _.payload.len(), _.is_nested, _.is_net_byteorder);
        try dst.appendU16Le(hdr.nla_len);
        try dst.appendU16Le(hdr.nla_type);
        try dst.appendSlice(_.payload.asSlice());
        try dst.padToAlign();
    }

    /// Parse a single attribute from `reader`, advancing past trailing alignment padding.
    pub static fn deserialize(allocator: std.mem.Allocator, reader: *ByteReader): Nlattr! {
        if (reader.remaining() < NLA_HDRLEN) {
            return NeliErr.UnexpectedEof;
        }
        const nla_len = try reader.readU16Le();
        const raw_type = try reader.readU16Le();
        if (nla_len < NLA_HDRLEN) {
            return NeliErr.InvalidAttribute;
        }
        const payload_len: usize = @as(usize, nla_len) - NLA_HDRLEN;
        if (reader.remaining() < payload_len) {
            return NeliErr.UnexpectedEof;
        }
        const body = try reader.readBytes(payload_len);
        reader.skipAlignPadding(@as(usize, nla_len));

        const buf = try Buffer.fromSlice(allocator, body);
        return .{
            .nla_type = raw_type & NlaFlags.TYPE_MASK,
            .is_nested = (raw_type & NlaFlags.F_NESTED) != 0,
            .is_net_byteorder = (raw_type & NlaFlags.F_NET_BYTEORDER) != 0,
            .payload = buf,
        };
    }
}

/// Alias matching RTNetlink's `Rtattr`.
pub const Rtattr = Nlattr;

/// Collection of Netlink attributes (`GenlBuffer` / `RtBuffer` / `AttrHandle`).
pub struct AttrList {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(Nlattr);

    pub static fn init(allocator: std.mem.Allocator): AttrList {
        return .{
            .allocator = allocator,
            .items = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit();
            i += 1;
        }
        _.items.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn push(*_, attr: Nlattr): void! {
        try _.items.append(_.allocator, attr);
    }

    pub fn pushU16(*_, attr_type: u16, val: u16): void! {
        try _.push(try Nlattr.initU16(_.allocator, attr_type, val));
    }

    pub fn pushU32(*_, attr_type: u16, val: u32): void! {
        try _.push(try Nlattr.initU32(_.allocator, attr_type, val));
    }

    pub fn pushString(*_, attr_type: u16, text: []const u8): void! {
        try _.push(try Nlattr.initString(_.allocator, attr_type, text));
    }

    pub fn pushBytes(*_, attr_type: u16, bytes: []const u8): void! {
        try _.push(try Nlattr.initBytes(_.allocator, attr_type, bytes));
    }

    pub fn find(attr_type: u16): Nlattr? {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].nla_type == attr_type) {
                return _.items.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn getU16(attr_type: u16): u16?! {
        if (a := _.find(attr_type)) {
            return try a.getPayloadAsU16();
        }
        return null;
    }

    pub fn getU32(attr_type: u16): u32?! {
        if (a := _.find(attr_type)) {
            return try a.getPayloadAsU32();
        }
        return null;
    }

    pub fn getString(attr_type: u16): ([]const u8)? {
        if (a := _.find(attr_type)) {
            return a.getPayloadAsString();
        }
        return null;
    }

    /// Parse nested attributes inside attribute `attr_type`.
    pub fn getNested(allocator: std.mem.Allocator, attr_type: u16): AttrList?! {
        const a = _.find(attr_type) orelse return null;
        return try AttrList.parseAll(allocator, a.payloadBytes());
    }

    pub fn serializeAll(dst: *Buffer): void! {
        let i: usize = 0;
        while (i < _.items.items.len) {
            try _.items.items[i].serialize(dst);
            i += 1;
        }
    }

    pub static fn parseAll(allocator: std.mem.Allocator, bytes: []const u8): AttrList! {
        let list = AttrList.init(allocator);
        errdefer list.deinit();

        let reader = ByteReader.init(bytes);
        while (reader.remaining() >= NLA_HDRLEN) {
            const attr = try Nlattr.deserialize(allocator, &reader);
            try list.push(attr);
        }
        return list;
    }
}
