// Linux NETLINK_XFRM IPsec security association & policy header codec.
const std = @import("std");
import { Buffer, ByteReader, NeliErr } from "./types.cp";

/// XFRM Netlink message types (`XFRM_MSG_*` from `<linux/xfrm.h>`).
pub const XfrmMsgType = struct {
    pub const NEWSA: u16 = 16;
    pub const DELSA: u16 = 17;
    pub const GETSA: u16 = 18;
    pub const NEWPOLICY: u16 = 19;
    pub const DELPOLICY: u16 = 20;
    pub const GETPOLICY: u16 = 21;
    pub const ALLOCSPI: u16 = 22;
    pub const ACQUIRE: u16 = 23;
    pub const EXPIRE: u16 = 24;
    pub const UPDPOLICY: u16 = 25;
    pub const UPDSA: u16 = 26;
    pub const POLEXPIRE: u16 = 27;
    pub const FLUSHSA: u16 = 28;
    pub const FLUSHPOLICY: u16 = 29;
    pub const NEWAE: u16 = 30;
    pub const GETAE: u16 = 31;
    pub const REPORT: u16 = 32;
    pub const MIGRATE: u16 = 33;
    pub const NEWSADINFO: u16 = 34;
    pub const GETSADINFO: u16 = 35;
    pub const NEWSPDINFO: u16 = 36;
    pub const GETSPDINFO: u16 = 37;
    pub const MAPPING: u16 = 38;
};

/// XFRM Netlink attribute types (`XFRMA_*`).
pub const XfrmAttr = struct {
    pub const UNSPEC: u16 = 0;
    pub const ALG_AUTH: u16 = 1;
    pub const ALG_CRYPT: u16 = 2;
    pub const ALG_COMP: u16 = 3;
    pub const ENCAP: u16 = 4;
    pub const TMPL: u16 = 5;
    pub const SA: u16 = 6;
    pub const POLICY: u16 = 7;
    pub const SEC_CTX: u16 = 8;
    pub const LTIME_VAL: u16 = 9;
    pub const REPLAY_VAL: u16 = 10;
    pub const REPLAY_THRESH: u16 = 11;
    pub const ETIMER_THRESH: u16 = 12;
    pub const SRCADDR: u16 = 13;
    pub const COADDR: u16 = 14;
    pub const LASTUSED: u16 = 15;
    pub const POLICY_TYPE: u16 = 16;
    pub const MIGRATE: u16 = 17;
    pub const ALG_AEAD: u16 = 18;
    pub const KMADDRESS: u16 = 19;
    pub const ALG_AUTH_TRUNC: u16 = 20;
    pub const MARK: u16 = 21;
    pub const TFCPAD: u16 = 22;
    pub const REPLAY_ESN_VAL: u16 = 23;
    pub const SA_EXTRA_FLAGS: u16 = 24;
    pub const PROTO: u16 = 25;
    pub const ADDRESS_FILTER: u16 = 26;
    pub const PAD: u16 = 27;
    pub const OFFLOAD_DEV: u16 = 28;
    pub const SET_MARK: u16 = 29;
    pub const SET_MARK_MASK: u16 = 30;
    pub const IF_ID: u16 = 31;
};

/// XFRM IPsec policy direction (`XFRM_POLICY_*`).
pub const XfrmPolicyDir = enum(u8) {
    in = 0,
    out = 1,
    fwd = 2,
};

/// XFRM IPsec mode (`XFRM_MODE_*`).
pub const XfrmMode = enum(u8) {
    transport = 0,
    tunnel = 1,
    routeoptimization = 2,
    in_trigger = 3,
    beet = 4,
};

/// 24-byte `struct xfrm_id` (16-byte dst address + 4-byte SPI big-endian + proto + 3 pad bytes).
pub struct XfrmId {
    daddr: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    spi: u32 = 0;
    proto: u8 = 50; // IPPROTO_ESP

    pub const WIRE_SIZE: usize = 24;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendSlice(&_.daddr);
        try dst.appendU32Be(_.spi);
        try dst.appendByte(_.proto);
        try dst.appendByte(0);
        try dst.appendByte(0);
        try dst.appendByte(0);
    }

    pub static fn deserialize(r: *ByteReader): XfrmId! {
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        const raw = try r.readBytes(16);
        let daddr: [16]u8 = undefined;
        @memcpy(&daddr, raw);
        const spi = try r.readU32Be();
        const proto = try r.readU8();
        try r.skip(3);
        return .{
            .daddr = daddr,
            .spi = spi,
            .proto = proto,
        };
    }
}

/// 56-byte `struct xfrm_selector` matching Linux `<linux/xfrm.h>`.
pub struct XfrmSelector {
    daddr: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    saddr: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    dport: u16 = 0;
    dport_mask: u16 = 0;
    sport: u16 = 0;
    sport_mask: u16 = 0;
    family: u16 = 2;
    prefixlen_d: u8 = 0;
    prefixlen_s: u8 = 0;
    proto: u8 = 0;
    pad: u8 = 0;
    ifindex: i32 = 0;
    user: u32 = 0;

    pub const WIRE_SIZE: usize = 56;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendSlice(&_.daddr);
        try dst.appendSlice(&_.saddr);
        try dst.appendU16Be(_.dport);
        try dst.appendU16Be(_.dport_mask);
        try dst.appendU16Be(_.sport);
        try dst.appendU16Be(_.sport_mask);
        try dst.appendU16Le(_.family);
        try dst.appendByte(_.prefixlen_d);
        try dst.appendByte(_.prefixlen_s);
        try dst.appendByte(_.proto);
        try dst.appendByte(_.pad);
        try dst.appendI32Le(_.ifindex);
        try dst.appendU32Le(_.user);
    }

    pub static fn deserialize(r: *ByteReader): XfrmSelector! {
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        const d_raw = try r.readBytes(16);
        const s_raw = try r.readBytes(16);
        let daddr: [16]u8 = undefined;
        let saddr: [16]u8 = undefined;
        @memcpy(&daddr, d_raw);
        @memcpy(&saddr, s_raw);
        return .{
            .daddr = daddr,
            .saddr = saddr,
            .dport = try r.readU16Be(),
            .dport_mask = try r.readU16Be(),
            .sport = try r.readU16Be(),
            .sport_mask = try r.readU16Be(),
            .family = try r.readU16Le(),
            .prefixlen_d = try r.readU8(),
            .prefixlen_s = try r.readU8(),
            .proto = try r.readU8(),
            .pad = try r.readU8(),
            .ifindex = try r.readI32Le(),
            .user = try r.readU32Le(),
        };
    }
}

/// 64-byte `struct xfrm_lifetime_cfg` (soft/hard byte/packet/add/use limits).
pub struct XfrmLifetimeCfg {
    soft_byte_limit: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    hard_byte_limit: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    soft_packet_limit: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    hard_packet_limit: u64 = 0xFFFF_FFFF_FFFF_FFFF;
    soft_add_expires_seconds: u64 = 0;
    hard_add_expires_seconds: u64 = 0;
    soft_use_expires_seconds: u64 = 0;
    hard_use_expires_seconds: u64 = 0;

    pub const WIRE_SIZE: usize = 64;

    pub fn serialize(dst: *Buffer): void! {
        try dst.appendU64Le(_.soft_byte_limit);
        try dst.appendU64Le(_.hard_byte_limit);
        try dst.appendU64Le(_.soft_packet_limit);
        try dst.appendU64Le(_.hard_packet_limit);
        try dst.appendU64Le(_.soft_add_expires_seconds);
        try dst.appendU64Le(_.hard_add_expires_seconds);
        try dst.appendU64Le(_.soft_use_expires_seconds);
        try dst.appendU64Le(_.hard_use_expires_seconds);
    }

    pub static fn deserialize(r: *ByteReader): XfrmLifetimeCfg! {
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        return .{
            .soft_byte_limit = try r.readU64Le(),
            .hard_byte_limit = try r.readU64Le(),
            .soft_packet_limit = try r.readU64Le(),
            .hard_packet_limit = try r.readU64Le(),
            .soft_add_expires_seconds = try r.readU64Le(),
            .hard_add_expires_seconds = try r.readU64Le(),
            .soft_use_expires_seconds = try r.readU64Le(),
            .hard_use_expires_seconds = try r.readU64Le(),
        };
    }
}
