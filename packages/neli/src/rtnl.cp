// RTNetlink message payloads: Ifinfomsg, Ifaddrmsg, Rtmsg, Ndmsg, Tcmsg, Rtgenmsg
// (mirrors neli/src/rtnl.rs).
const std = @import("std");
import { AttrList, Rtattr } from "./attr.cp";
import { Buffer, ByteReader, NeliErr } from "./types.cp";

/// Generic RTNetlink header (`rtgenmsg`, 1 byte family + 3 bytes padding).
pub struct Rtgenmsg {
    rtgen_family: u8 = 0;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.rtgen_family);
        try dst.padToAlign();
    }

    pub static fn deserialize(payload: []const u8): Rtgenmsg! {
        if (payload.len < 1) return NeliErr.UnexpectedEof;
        return .{ .rtgen_family = payload[0] };
    }
}

/// Link layer interface info message (`ifinfomsg`, 16-byte header + `Rtattr`s).
pub struct Ifinfomsg {
    ifi_family: u8 = 0;
    ifi_pad: u8 = 0;
    ifi_type: u16 = 0;
    ifi_index: i32 = 0;
    ifi_flags: u32 = 0;
    ifi_change: u32 = 0;
    rtattrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator): Ifinfomsg {
        return .{
            .rtattrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.rtattrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.ifi_family);
        try dst.appendByte(_.ifi_pad);
        try dst.appendU16Le(_.ifi_type);
        try dst.appendI32Le(_.ifi_index);
        try dst.appendU32Le(_.ifi_flags);
        try dst.appendU32Le(_.ifi_change);
        try _.rtattrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): Ifinfomsg! {
        let r = ByteReader.init(payload);
        if (r.remaining() < 16) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const pad = try r.readU8();
        const ifi_type = try r.readU16Le();
        const index = try r.readI32Le();
        const flags = try r.readU32Le();
        const change = try r.readU32Le();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .ifi_family = family,
            .ifi_pad = pad,
            .ifi_type = ifi_type,
            .ifi_index = index,
            .ifi_flags = flags,
            .ifi_change = change,
            .rtattrs = attrs,
        };
    }
}

/// Interface IP address message (`ifaddrmsg`, 8-byte header + `Rtattr`s).
pub struct Ifaddrmsg {
    ifa_family: u8 = 0;
    ifa_prefixlen: u8 = 0;
    ifa_flags: u8 = 0;
    ifa_scope: u8 = 0;
    ifa_index: u32 = 0;
    rtattrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator): Ifaddrmsg {
        return .{
            .rtattrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.rtattrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.ifa_family);
        try dst.appendByte(_.ifa_prefixlen);
        try dst.appendByte(_.ifa_flags);
        try dst.appendByte(_.ifa_scope);
        try dst.appendU32Le(_.ifa_index);
        try _.rtattrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): Ifaddrmsg! {
        let r = ByteReader.init(payload);
        if (r.remaining() < 8) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const prefixlen = try r.readU8();
        const flags = try r.readU8();
        const scope = try r.readU8();
        const index = try r.readU32Le();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .ifa_family = family,
            .ifa_prefixlen = prefixlen,
            .ifa_flags = flags,
            .ifa_scope = scope,
            .ifa_index = index,
            .rtattrs = attrs,
        };
    }
}

/// Routing table entry message (`rtmsg`, 12-byte header + `Rtattr`s).
pub struct Rtmsg {
    rtm_family: u8 = 0;
    rtm_dst_len: u8 = 0;
    rtm_src_len: u8 = 0;
    rtm_tos: u8 = 0;
    rtm_table: u8 = 0;
    rtm_protocol: u8 = 0;
    rtm_scope: u8 = 0;
    rtm_type: u8 = 0;
    rtm_flags: u32 = 0;
    rtattrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator): Rtmsg {
        return .{
            .rtattrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.rtattrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.rtm_family);
        try dst.appendByte(_.rtm_dst_len);
        try dst.appendByte(_.rtm_src_len);
        try dst.appendByte(_.rtm_tos);
        try dst.appendByte(_.rtm_table);
        try dst.appendByte(_.rtm_protocol);
        try dst.appendByte(_.rtm_scope);
        try dst.appendByte(_.rtm_type);
        try dst.appendU32Le(_.rtm_flags);
        try _.rtattrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): Rtmsg! {
        let r = ByteReader.init(payload);
        if (r.remaining() < 12) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const dst_len = try r.readU8();
        const src_len = try r.readU8();
        const tos = try r.readU8();
        const table = try r.readU8();
        const protocol = try r.readU8();
        const scope = try r.readU8();
        const rtm_type = try r.readU8();
        const flags = try r.readU32Le();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .rtm_family = family,
            .rtm_dst_len = dst_len,
            .rtm_src_len = src_len,
            .rtm_tos = tos,
            .rtm_table = table,
            .rtm_protocol = protocol,
            .rtm_scope = scope,
            .rtm_type = rtm_type,
            .rtm_flags = flags,
            .rtattrs = attrs,
        };
    }
}

/// Neighbor discovery message (`ndmsg`, 12-byte header + `Rtattr`s).
pub struct Ndmsg {
    ndm_family: u8 = 0;
    ndm_pad1: u8 = 0;
    ndm_pad2: u16 = 0;
    ndm_ifindex: i32 = 0;
    ndm_state: u16 = 0;
    ndm_flags: u8 = 0;
    ndm_type: u8 = 0;
    rtattrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator): Ndmsg {
        return .{
            .rtattrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.rtattrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.ndm_family);
        try dst.appendByte(_.ndm_pad1);
        try dst.appendU16Le(_.ndm_pad2);
        try dst.appendI32Le(_.ndm_ifindex);
        try dst.appendU16Le(_.ndm_state);
        try dst.appendByte(_.ndm_flags);
        try dst.appendByte(_.ndm_type);
        try _.rtattrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): Ndmsg! {
        let r = ByteReader.init(payload);
        if (r.remaining() < 12) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const pad1 = try r.readU8();
        const pad2 = try r.readU16Le();
        const ifindex = try r.readI32Le();
        const state = try r.readU16Le();
        const flags = try r.readU8();
        const ndm_type = try r.readU8();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .ndm_family = family,
            .ndm_pad1 = pad1,
            .ndm_pad2 = pad2,
            .ndm_ifindex = ifindex,
            .ndm_state = state,
            .ndm_flags = flags,
            .ndm_type = ndm_type,
            .rtattrs = attrs,
        };
    }
}

/// Traffic control message (`tcmsg`, 20-byte header + `Rtattr`s).
pub struct Tcmsg {
    tcm_family: u8 = 0;
    tcm_pad1: u8 = 0;
    tcm_pad2: u16 = 0;
    tcm_ifindex: i32 = 0;
    tcm_handle: u32 = 0;
    tcm_parent: u32 = 0;
    tcm_info: u32 = 0;
    rtattrs: AttrList;

    pub static fn init(allocator: std.mem.Allocator): Tcmsg {
        return .{
            .rtattrs = AttrList.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.rtattrs.deinit();
    }

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendByte(_.tcm_family);
        try dst.appendByte(_.tcm_pad1);
        try dst.appendU16Le(_.tcm_pad2);
        try dst.appendI32Le(_.tcm_ifindex);
        try dst.appendU32Le(_.tcm_handle);
        try dst.appendU32Le(_.tcm_parent);
        try dst.appendU32Le(_.tcm_info);
        try _.rtattrs.serializeAll(dst);
    }

    pub fn toBytes(allocator: std.mem.Allocator): Buffer! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        return buf;
    }

    pub static fn deserialize(allocator: std.mem.Allocator, payload: []const u8): Tcmsg! {
        let r = ByteReader.init(payload);
        if (r.remaining() < 20) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const pad1 = try r.readU8();
        const pad2 = try r.readU16Le();
        const ifindex = try r.readI32Le();
        const handle = try r.readU32Le();
        const parent = try r.readU32Le();
        const info = try r.readU32Le();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .tcm_family = family,
            .tcm_pad1 = pad1,
            .tcm_pad2 = pad2,
            .tcm_ifindex = ifindex,
            .tcm_handle = handle,
            .tcm_parent = parent,
            .tcm_info = info,
            .rtattrs = attrs,
        };
    }
}
