// Linux NETLINK_SOCK_DIAG (inet_diag & unix_diag) socket inspection codec.
const std = @import("std");
import { NlmF } from "./consts_nl.cp";
import { AttrList } from "./attr.cp";
import { Nlmsghdr } from "./nl.cp";
import { Buffer, ByteReader, NeliErr, NlmFFlags } from "./types.cp";

/// `SOCK_DIAG_BY_FAMILY` message type (`<linux/sock_diag.h>`).
pub const SOCK_DIAG_BY_FAMILY: u16 = 20;
pub const SOCK_DESTROY: u16 = 21;

/// Linux TCP socket states (`TCP_*` from `<netinet/tcp.h>`).
pub const TcpState = struct {
    pub const ESTABLISHED: u8 = 1;
    pub const SYN_SENT: u8 = 2;
    pub const SYN_RECV: u8 = 3;
    pub const FIN_WAIT1: u8 = 4;
    pub const FIN_WAIT2: u8 = 5;
    pub const TIME_WAIT: u8 = 6;
    pub const CLOSE: u8 = 7;
    pub const CLOSE_WAIT: u8 = 8;
    pub const LAST_ACK: u8 = 9;
    pub const LISTEN: u8 = 10;
    pub const CLOSING: u8 = 11;
    pub const ALL_STATES_MASK: u32 = 0xFFFF;

    pub static fn name(state: u8): []const u8 {
        return switch (state) {
            ESTABLISHED => "ESTABLISHED",
            SYN_SENT => "SYN_SENT",
            SYN_RECV => "SYN_RECV",
            FIN_WAIT1 => "FIN_WAIT1",
            FIN_WAIT2 => "FIN_WAIT2",
            TIME_WAIT => "TIME_WAIT",
            CLOSE => "CLOSE",
            CLOSE_WAIT => "CLOSE_WAIT",
            LAST_ACK => "LAST_ACK",
            LISTEN => "LISTEN",
            CLOSING => "CLOSING",
            else => "UNKNOWN",
        };
    }
};

/// `inet_diag_ext` extension bitmask constants.
pub const InetDiagExt = struct {
    pub const MEMINFO: u8 = 1 << 0;
    pub const INFO: u8 = 1 << 1;
    pub const VEGASINFO: u8 = 1 << 2;
    pub const CONG: u8 = 1 << 3;
    pub const TOS: u8 = 1 << 4;
    pub const TCLASS: u8 = 1 << 5;
    pub const SKMEMINFO: u8 = 1 << 6;
    pub const SHUTDOWN: u8 = 1 << 7;
};

/// 48-byte `struct inet_diag_sockid` (ports in network byte order, addresses 16 bytes each).
pub struct InetDiagSockId {
    sport: u16 = 0;
    dport: u16 = 0;
    src: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    dst: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    ifindex: u32 = 0;
    cookie: [2]u32 = [0, 0];

    pub const WIRE_SIZE: usize = 48;

    pub fn serialize(dst_buf: *Buffer): void! {
        try dst_buf.appendU16Be(_.sport);
        try dst_buf.appendU16Be(_.dport);
        try dst_buf.appendSlice(&_.src);
        try dst_buf.appendSlice(&_.dst);
        try dst_buf.appendU32Le(_.ifindex);
        try dst_buf.appendU32Le(_.cookie[0]);
        try dst_buf.appendU32Le(_.cookie[1]);
    }

    pub static fn deserialize(r: *ByteReader): InetDiagSockId! {
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        const sport = try r.readU16Be();
        const dport = try r.readU16Be();
        const src_raw = try r.readBytes(16);
        const dst_raw = try r.readBytes(16);
        let src: [16]u8 = undefined;
        let dst: [16]u8 = undefined;
        @memcpy(&src, src_raw);
        @memcpy(&dst, dst_raw);
        const ifindex = try r.readU32Le();
        const c0 = try r.readU32Le();
        const c1 = try r.readU32Le();
        return .{
            .sport = sport,
            .dport = dport,
            .src = src,
            .dst = dst,
            .ifindex = ifindex,
            .cookie = .{ c0, c1 },
        };
    }
}

/// 56-byte `struct inet_diag_req_v2` for querying TCP/UDP sockets via `NETLINK_SOCK_DIAG`.
pub struct InetDiagReqV2 {
    sdiag_family: u8 = 2; // AF_INET
    sdiag_protocol: u8 = 6; // IPPROTO_TCP
    idiag_ext: u8 = 0;
    pad: u8 = 0;
    idiag_states: u32 = TcpState.ALL_STATES_MASK;
    id: InetDiagSockId = .{},

    pub const WIRE_SIZE: usize = 56;

    pub static fn tcpV4All(): InetDiagReqV2 {
        return .{
            .sdiag_family = 2,
            .sdiag_protocol = 6,
            .idiag_ext = 0,
            .pad = 0,
            .idiag_states = TcpState.ALL_STATES_MASK,
            .id = .{},
        };
    }

    pub static fn udpV4All(): InetDiagReqV2 {
        return .{
            .sdiag_family = 2,
            .sdiag_protocol = 17,
            .idiag_ext = 0,
            .pad = 0,
            .idiag_states = TcpState.ALL_STATES_MASK,
            .id = .{},
        };
    }

    pub fn serialize(dst_buf: *Buffer): void! {
        try dst_buf.appendByte(_.sdiag_family);
        try dst_buf.appendByte(_.sdiag_protocol);
        try dst_buf.appendByte(_.idiag_ext);
        try dst_buf.appendByte(_.pad);
        try dst_buf.appendU32Le(_.idiag_states);
        try _.id.serialize(dst_buf);
    }

    pub fn toNlmsghdr(allocator: std.mem.Allocator, seq: u32): Nlmsghdr! {
        let buf = Buffer.init(allocator);
        errdefer buf.deinit();
        try _.serialize(&buf);
        const flags = NlmFFlags.fromBits(NlmF.REQUEST | NlmF.DUMP);
        return Nlmsghdr.init(SOCK_DIAG_BY_FAMILY, flags, seq, 0, .{ .payload = buf });
    }

    pub static fn deserialize(bytes: []const u8): InetDiagReqV2! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        return .{
            .sdiag_family = try r.readU8(),
            .sdiag_protocol = try r.readU8(),
            .idiag_ext = try r.readU8(),
            .pad = try r.readU8(),
            .idiag_states = try r.readU32Le(),
            .id = try InetDiagSockId.deserialize(&r),
        };
    }
}

/// 72-byte `struct inet_diag_msg` response header + optional trailing NLAs.
pub struct InetDiagMsg {
    idiag_family: u8 = 0;
    idiag_state: u8 = 0;
    idiag_timer: u8 = 0;
    idiag_retrans: u8 = 0;
    id: InetDiagSockId = .{},
    idiag_expires: u32 = 0;
    idiag_rqueue: u32 = 0;
    idiag_wqueue: u32 = 0;
    idiag_uid: u32 = 0;
    idiag_inode: u32 = 0;
    attrs: AttrList;

    pub const WIRE_SIZE: usize = 72;

    pub static fn init(allocator: std.mem.Allocator): InetDiagMsg {
        return .{ .attrs = AttrList.init(allocator) };
    }

    pub fn deinit(*_) {
        _.attrs.deinit();
    }

    pub fn serialize(dst_buf: *Buffer): void! {
        try dst_buf.appendByte(_.idiag_family);
        try dst_buf.appendByte(_.idiag_state);
        try dst_buf.appendByte(_.idiag_timer);
        try dst_buf.appendByte(_.idiag_retrans);
        try _.id.serialize(dst_buf);
        try dst_buf.appendU32Le(_.idiag_expires);
        try dst_buf.appendU32Le(_.idiag_rqueue);
        try dst_buf.appendU32Le(_.idiag_wqueue);
        try dst_buf.appendU32Le(_.idiag_uid);
        try dst_buf.appendU32Le(_.idiag_inode);
        try _.attrs.serializeAll(dst_buf);
    }

    pub static fn deserialize(allocator: std.mem.Allocator, bytes: []const u8): InetDiagMsg! {
        let r = ByteReader.init(bytes);
        if (r.remaining() < WIRE_SIZE) return NeliErr.UnexpectedEof;
        const family = try r.readU8();
        const state = try r.readU8();
        const timer = try r.readU8();
        const retrans = try r.readU8();
        const id = try InetDiagSockId.deserialize(&r);
        const expires = try r.readU32Le();
        const rqueue = try r.readU32Le();
        const wqueue = try r.readU32Le();
        const uid = try r.readU32Le();
        const inode = try r.readU32Le();
        const attrs = try AttrList.parseAll(allocator, r.remainingSlice());
        return .{
            .idiag_family = family,
            .idiag_state = state,
            .idiag_timer = timer,
            .idiag_retrans = retrans,
            .id = id,
            .idiag_expires = expires,
            .idiag_rqueue = rqueue,
            .idiag_wqueue = wqueue,
            .idiag_uid = uid,
            .idiag_inode = inode,
            .attrs = attrs,
        };
    }

    pub fn stateName(): []const u8 {
        return TcpState.name(_.idiag_state);
    }
}
