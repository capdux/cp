// Protobuf & gRPC definitions for `fsutil.types`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/fsutil.types.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_FSUTIL_TYPES: []const u8 = "fsutil.types";

pub enum FsutilPacketPacketType {
    PacketStat,
    PacketReq,
    PacketData,
    PacketFin,
    PacketErr,

    pub static fn default(): FsutilPacketPacketType {
        return FsutilPacketPacketType.PacketStat;
    }

    pub fn toI32(): i32 {
        switch (_) {
            FsutilPacketPacketType.PacketStat => return 0,
            FsutilPacketPacketType.PacketReq => return 1,
            FsutilPacketPacketType.PacketData => return 2,
            FsutilPacketPacketType.PacketFin => return 3,
            FsutilPacketPacketType.PacketErr => return 4,
        }
    }

    pub static fn fromI32(val: i32): FsutilPacketPacketType? {
        switch (val) {
            0 => return FsutilPacketPacketType.PacketStat,
            1 => return FsutilPacketPacketType.PacketReq,
            2 => return FsutilPacketPacketType.PacketData,
            3 => return FsutilPacketPacketType.PacketFin,
            4 => return FsutilPacketPacketType.PacketErr,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            FsutilPacketPacketType.PacketStat => return "PacketStat",
            FsutilPacketPacketType.PacketReq => return "PacketReq",
            FsutilPacketPacketType.PacketData => return "PacketData",
            FsutilPacketPacketType.PacketFin => return "PacketFin",
            FsutilPacketPacketType.PacketErr => return "PacketErr",
        }
    }
}

pub struct FsutilStat {
    pub path: []const u8;
    pub mode: u32;
    pub uid: u32;
    pub gid: u32;
    pub size: i64;
    pub mod_time: i64;
    /// int32 typeflag = 7;
    pub linkname: []const u8;
    pub devmajor: i64;
    pub devminor: i64;
    pub xattrs: []const ProtoKeyValue;

    pub static fn default(): FsutilStat {
        return FsutilStat{
            .path = "",
            .mode = 0,
            .uid = 0,
            .gid = 0,
            .size = 0,
            .mod_time = 0,
            .linkname = "",
            .devmajor = 0,
            .devminor = 0,
            .xattrs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "fsutil.types.Stat";
    }

    pub static fn fieldCount(): usize {
        return 10;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.path);
        try w.writeInt64Field(alloc, 5, _.size);
        try w.writeInt64Field(alloc, 6, _.mod_time);
        try w.writeStringField(alloc, 7, _.linkname);
        try w.writeInt64Field(alloc, 8, _.devmajor);
        try w.writeInt64Field(alloc, 9, _.devminor);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FsutilPacket {
    pub type_: i32;
    pub stat: ([]const u8)?;
    pub id: u32;
    pub data: []const u8;

    pub static fn default(): FsutilPacket {
        return FsutilPacket{
            .type_ = 0,
            .stat = null,
            .id = 0,
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "fsutil.types.Packet";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.type_);
        try w.writeStringField(alloc, 4, _.data);
        return try w.toOwnedSlice(alloc);
    }
}

