// Multiaddr protocol codes, Protocol enum, binary & string codecs (crates.io/multiaddr@0.19.1)
// Mirrors upstream `src/protocol.rs`. Reuses `unsigned-varint`, `bs58`, and `cap:ascii`.

const std = @import("std");
import { encodeUleb128, decodeUleb128 } from "unsigned-varint";
import { encodeBase58, decodeBase58 } from "bs58";
import { MultiaddrError } from "./errors.cp";
import { Ipv4Addr, Ipv6Addr, parseU16Dec, parseU64Dec, appendU64Dec } from "./ip.cp";
import { Onion3Addr, decodeBase32, encodeBase32Lower } from "./onion_addr.cp";

// ---------------------------------------------------------------------------
// Standard Multiformats Protocol Codes (protocols.csv)
// ---------------------------------------------------------------------------

pub const CODE_IP4: u32 = 4;
pub const CODE_TCP: u32 = 6;
pub const CODE_DCCP: u32 = 33;
pub const CODE_IP6: u32 = 41;
pub const CODE_IP6ZONE: u32 = 42;
pub const CODE_IPCIDR: u32 = 43;
pub const CODE_DNS: u32 = 53;
pub const CODE_DNS4: u32 = 54;
pub const CODE_DNS6: u32 = 55;
pub const CODE_DNSADDR: u32 = 56;
pub const CODE_SCTP: u32 = 132;
pub const CODE_UDP: u32 = 273;
pub const CODE_P2P_WEBRTC_STAR: u32 = 275;
pub const CODE_P2P_WEBRTC_DIRECT: u32 = 276;
pub const CODE_P2P_STARDUST: u32 = 277;
pub const CODE_WEBRTC_DIRECT: u32 = 280;
pub const CODE_WEBRTC: u32 = 281;
pub const CODE_P2P_CIRCUIT: u32 = 290;
pub const CODE_UDT: u32 = 301;
pub const CODE_UTP: u32 = 302;
pub const CODE_UNIX: u32 = 400;
pub const CODE_P2P: u32 = 421;
pub const CODE_HTTPS: u32 = 443;
pub const CODE_ONION: u32 = 444;
pub const CODE_ONION3: u32 = 445;
pub const CODE_GARLIC64: u32 = 446;
pub const CODE_GARLIC32: u32 = 447;
pub const CODE_TLS: u32 = 448;
pub const CODE_SNI: u32 = 449;
pub const CODE_NOISE: u32 = 454;
pub const CODE_QUIC: u32 = 460;
pub const CODE_QUIC_V1: u32 = 461;
pub const CODE_WEBTRANSPORT: u32 = 465;
pub const CODE_CERTHASH: u32 = 466;
pub const CODE_WS: u32 = 477;
pub const CODE_WSS: u32 = 478;
pub const CODE_P2P_WEBSOCKET_STAR: u32 = 479;
pub const CODE_HTTP: u32 = 480;
pub const CODE_HTTP_PATH: u32 = 481;
pub const CODE_MEMORY: u32 = 777;

// ---------------------------------------------------------------------------
// PeerId (inline multihash bytes, Base58BTC string representation)
// ---------------------------------------------------------------------------

/// Compact libp2p PeerId holding raw multihash bytes (up to 64 bytes).
pub struct PeerId {
    pub bytes: [64]u8,
    pub len: u8,

    pub static fn fromBytes(raw: []const u8): MultiaddrError!PeerId {
        if (raw.len < 2 || raw.len > 64) {
            return MultiaddrError.InvalidPeerId;
        }
        let buf: [64]u8 = undefined;
        for (i of 0..raw.len) {
            buf[i] = raw[i];
        }
        return PeerId{
            bytes: buf,
            len: @intCast(raw.len),
        };
    }

    pub static fn fromBase58(s: []const u8): MultiaddrError!PeerId {
        let tmp: [64]u8 = undefined;
        const decoded = decodeBase58(s, &tmp) ?? return MultiaddrError.InvalidBase58;
        return try PeerId.fromBytes(decoded);
    }

    pub fn asBytes(): []const u8 {
        return _.bytes[0..@as(usize, _.len)];
    }

    pub fn toBase58(out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
        let tmp: [128]u8 = undefined;
        const enc = encodeBase58(_.asBytes(), &tmp) ?? return MultiaddrError.BufferTooSmall;
        try out.appendSlice(alloc, enc);
    }

    pub fn eql(other: PeerId): bool {
        if (_.len != other.len) return false;
        const n: usize = @as(usize, _.len);
        for (i of 0..n) {
            if (_.bytes[i] != other.bytes[i]) return false;
        }
        return true;
    }
}

/// Tor Onion v2 address payload (10-byte hash + u16 port).
pub struct Onion2Addr {
    pub hash: [10]u8,
    pub port: u16,

    pub fn eql(other: Onion2Addr): bool {
        if (_.port != other.port) return false;
        for (i of 0..10) {
            if (_.hash[i] != other.hash[i]) return false;
        }
        return true;
    }
}

// ---------------------------------------------------------------------------
// Protocol Tagged Union (mirrors Rust `Protocol<'a>`)
// ---------------------------------------------------------------------------

pub enum ProtocolTag: u8 {
    Dccp,
    Dns,
    Dns4,
    Dns6,
    Dnsaddr,
    Http,
    Https,
    Ip4,
    Ip6,
    P2pWebRtcDirect,
    P2pWebRtcStar,
    WebRTCDirect,
    Certhash,
    P2pWebSocketStar,
    Memory,
    Onion,
    Onion3,
    P2p,
    P2pCircuit,
    Quic,
    QuicV1,
    Sctp,
    Tcp,
    Tls,
    Noise,
    Udp,
    Udt,
    Unix,
    Utp,
    WebTransport,
    Ws,
    Wss,
    Ip6zone,
    Ipcidr,
    Garlic64,
    Garlic32,
    Sni,
    P2pStardust,
    WebRTC,
    HttpPath,
}

pub union(ProtocolTag) Protocol {
    Dccp: u16,
    Dns: []const u8,
    Dns4: []const u8,
    Dns6: []const u8,
    Dnsaddr: []const u8,
    Http: void,
    Https: void,
    Ip4: Ipv4Addr,
    Ip6: Ipv6Addr,
    P2pWebRtcDirect: void,
    P2pWebRtcStar: void,
    WebRTCDirect: void,
    Certhash: []const u8,
    P2pWebSocketStar: void,
    Memory: u64,
    Onion: Onion2Addr,
    Onion3: Onion3Addr,
    P2p: PeerId,
    P2pCircuit: void,
    Quic: void,
    QuicV1: void,
    Sctp: u16,
    Tcp: u16,
    Tls: void,
    Noise: void,
    Udp: u16,
    Udt: void,
    Unix: []const u8,
    Utp: void,
    WebTransport: void,
    Ws: []const u8,
    Wss: []const u8,
    Ip6zone: []const u8,
    Ipcidr: u8,
    Garlic64: []const u8,
    Garlic32: []const u8,
    Sni: []const u8,
    P2pStardust: void,
    WebRTC: void,
    HttpPath: []const u8,
}

/// Returns the canonical numeric multiformats protocol code for `p`.
pub fn protocolCode(p: Protocol): u32 {
    return switch (p) {
        .Dccp => CODE_DCCP,
        .Dns => CODE_DNS,
        .Dns4 => CODE_DNS4,
        .Dns6 => CODE_DNS6,
        .Dnsaddr => CODE_DNSADDR,
        .Http => CODE_HTTP,
        .Https => CODE_HTTPS,
        .Ip4 => CODE_IP4,
        .Ip6 => CODE_IP6,
        .P2pWebRtcDirect => CODE_P2P_WEBRTC_DIRECT,
        .P2pWebRtcStar => CODE_P2P_WEBRTC_STAR,
        .WebRTCDirect => CODE_WEBRTC_DIRECT,
        .Certhash => CODE_CERTHASH,
        .P2pWebSocketStar => CODE_P2P_WEBSOCKET_STAR,
        .Memory => CODE_MEMORY,
        .Onion => CODE_ONION,
        .Onion3 => CODE_ONION3,
        .P2p => CODE_P2P,
        .P2pCircuit => CODE_P2P_CIRCUIT,
        .Quic => CODE_QUIC,
        .QuicV1 => CODE_QUIC_V1,
        .Sctp => CODE_SCTP,
        .Tcp => CODE_TCP,
        .Tls => CODE_TLS,
        .Noise => CODE_NOISE,
        .Udp => CODE_UDP,
        .Udt => CODE_UDT,
        .Unix => CODE_UNIX,
        .Utp => CODE_UTP,
        .WebTransport => CODE_WEBTRANSPORT,
        .Ws => CODE_WS,
        .Wss => CODE_WSS,
        .Ip6zone => CODE_IP6ZONE,
        .Ipcidr => CODE_IPCIDR,
        .Garlic64 => CODE_GARLIC64,
        .Garlic32 => CODE_GARLIC32,
        .Sni => CODE_SNI,
        .P2pStardust => CODE_P2P_STARDUST,
        .WebRTC => CODE_WEBRTC,
        .HttpPath => CODE_HTTP_PATH,
    };
}

/// Returns the canonical human-readable protocol name (e.g. `"ip4"`, `"tcp"`).
pub fn protocolTag(p: Protocol): []const u8 {
    return switch (p) {
        .Dccp => "dccp",
        .Dns => "dns",
        .Dns4 => "dns4",
        .Dns6 => "dns6",
        .Dnsaddr => "dnsaddr",
        .Http => "http",
        .Https => "https",
        .Ip4 => "ip4",
        .Ip6 => "ip6",
        .P2pWebRtcDirect => "p2p-webrtc-direct",
        .P2pWebRtcStar => "p2p-webrtc-star",
        .WebRTCDirect => "webrtc-direct",
        .Certhash => "certhash",
        .P2pWebSocketStar => "p2p-websocket-star",
        .Memory => "memory",
        .Onion => "onion",
        .Onion3 => "onion3",
        .P2p => "p2p",
        .P2pCircuit => "p2p-circuit",
        .Quic => "quic",
        .QuicV1 => "quic-v1",
        .Sctp => "sctp",
        .Tcp => "tcp",
        .Tls => "tls",
        .Noise => "noise",
        .Udp => "udp",
        .Udt => "udt",
        .Unix => "unix",
        .Utp => "utp",
        .WebTransport => "webtransport",
        .Ws => "ws",
        .Wss => "wss",
        .Ip6zone => "ip6zone",
        .Ipcidr => "ipcidr",
        .Garlic64 => "garlic64",
        .Garlic32 => "garlic32",
        .Sni => "sni",
        .P2pStardust => "p2p-stardust",
        .WebRTC => "webrtc",
        .HttpPath => "http-path",
    };
}

/// Structural equality comparison between two `Protocol` values.
pub fn protocolEql(a: Protocol, b: Protocol): bool {
    if (@as(ProtocolTag, a) != @as(ProtocolTag, b)) return false;
    return switch (a) {
        .Dccp => |v| v == b.Dccp,
        .Dns => |v| std.mem.eql(u8, v, b.Dns),
        .Dns4 => |v| std.mem.eql(u8, v, b.Dns4),
        .Dns6 => |v| std.mem.eql(u8, v, b.Dns6),
        .Dnsaddr => |v| std.mem.eql(u8, v, b.Dnsaddr),
        .Ip4 => |v| v.eql(b.Ip4),
        .Ip6 => |v| v.eql(b.Ip6),
        .Certhash => |v| std.mem.eql(u8, v, b.Certhash),
        .Memory => |v| v == b.Memory,
        .Onion => |v| v.eql(b.Onion),
        .Onion3 => |v| v.eql(b.Onion3),
        .P2p => |v| v.eql(b.P2p),
        .Sctp => |v| v == b.Sctp,
        .Tcp => |v| v == b.Tcp,
        .Udp => |v| v == b.Udp,
        .Unix => |v| std.mem.eql(u8, v, b.Unix),
        .Ws => |v| std.mem.eql(u8, v, b.Ws),
        .Wss => |v| std.mem.eql(u8, v, b.Wss),
        .Ip6zone => |v| std.mem.eql(u8, v, b.Ip6zone),
        .Ipcidr => |v| v == b.Ipcidr,
        .Garlic64 => |v| std.mem.eql(u8, v, b.Garlic64),
        .Garlic32 => |v| std.mem.eql(u8, v, b.Garlic32),
        .Sni => |v| std.mem.eql(u8, v, b.Sni),
        .HttpPath => |v| std.mem.eql(u8, v, b.HttpPath),
        else => true,
    };
}

// ---------------------------------------------------------------------------
// Binary Wire Encoding (ULEB128 code + big-endian/length-prefixed payload)
// ---------------------------------------------------------------------------

fn writeVarint(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u64): !void {
    let buf: [10]u8 = undefined;
    const n = encodeUleb128(v, &buf) ?? return MultiaddrError.BufferTooSmall;
    try out.appendSlice(alloc, buf[0..n]);
}

fn writeBeU16(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u16): !void {
    let buf: [2]u8 = [0, 0];
    std.mem.writeInt(u16, &buf, v, .big);
    try out.appendSlice(alloc, &buf);
}

fn writeBeU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, v: u64): !void {
    let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    std.mem.writeInt(u64, &buf, v, .big);
    try out.appendSlice(alloc, &buf);
}

fn writeLengthPrefixed(out: *std.ArrayList(u8), alloc: std.mem.Allocator, data: []const u8): !void {
    try writeVarint(out, alloc, @as(u64, data.len));
    try out.appendSlice(alloc, data);
}

/// Serializes a single `Protocol` component to its binary multiaddr wire format.
pub fn writeProtocolBytes(p: Protocol, out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
    try writeVarint(out, alloc, @as(u64, protocolCode(p)));
    switch (p) {
        .Ip4 => |addr| try out.appendSlice(alloc, &addr.octets),
        .Ip6 => |addr| try out.appendSlice(alloc, &addr.octets),
        .Tcp => |port| try writeBeU16(out, alloc, port),
        .Udp => |port| try writeBeU16(out, alloc, port),
        .Dccp => |port| try writeBeU16(out, alloc, port),
        .Sctp => |port| try writeBeU16(out, alloc, port),
        .Memory => |port| try writeBeU64(out, alloc, port),
        .Ipcidr => |prefix| try out.append(alloc, prefix),
        .Dns => |s| try writeLengthPrefixed(out, alloc, s),
        .Dns4 => |s| try writeLengthPrefixed(out, alloc, s),
        .Dns6 => |s| try writeLengthPrefixed(out, alloc, s),
        .Dnsaddr => |s| try writeLengthPrefixed(out, alloc, s),
        .Unix => |s| try writeLengthPrefixed(out, alloc, s),
        .Ip6zone => |s| try writeLengthPrefixed(out, alloc, s),
        .Sni => |s| try writeLengthPrefixed(out, alloc, s),
        .HttpPath => |s| try writeLengthPrefixed(out, alloc, s),
        .Certhash => |raw| try writeLengthPrefixed(out, alloc, raw),
        .Garlic64 => |raw| try writeLengthPrefixed(out, alloc, raw),
        .Garlic32 => |raw| try writeLengthPrefixed(out, alloc, raw),
        .P2p => |peer| try writeLengthPrefixed(out, alloc, peer.asBytes()),
        .Onion => |o| {
            try out.appendSlice(alloc, &o.hash);
            try writeBeU16(out, alloc, o.port);
        },
        .Onion3 => |o3| {
            try out.appendSlice(alloc, &o3.hash_bytes);
            try writeBeU16(out, alloc, o3.port_num);
        },
        else => {},
    }
}

// ---------------------------------------------------------------------------
// Binary Wire Decoding
// ---------------------------------------------------------------------------

pub struct DecodedProtocol {
    pub protocol: Protocol,
    pub rest: []const u8,
}

fn readSlice(input: []const u8, n: usize): MultiaddrError![]const u8 {
    if (input.len < n) return MultiaddrError.DataLessThanLen;
    return input[0..n];
}

fn readLenPrefixed(input: []const u8): MultiaddrError!struct { data: []const u8, rest: []const u8 } {
    const decoded = decodeUleb128(input);
    if (!decoded.ok) return MultiaddrError.InvalidUvar;
    const after_len = input[decoded.bytes_read..];
    const n: usize = @intCast(decoded.value);
    if (after_len.len < n) return MultiaddrError.DataLessThanLen;
    return .{ data: after_len[0..n], rest: after_len[n..] };
}

/// Decodes one `Protocol` component from the start of a binary multiaddr slice.
pub fn protocolFromBytes(input: []const u8): MultiaddrError!DecodedProtocol {
    if (input.len == 0) return MultiaddrError.DataLessThanLen;
    const id_dec = decodeUleb128(input);
    if (!id_dec.ok) return MultiaddrError.InvalidUvar;
    const code: u32 = @intCast(id_dec.value);
    const rem = input[id_dec.bytes_read..];

    return switch (code) {
        CODE_IP4 => {
            const b = try readSlice(rem, 4);
            return DecodedProtocol{
                protocol: Protocol{ .Ip4 = Ipv4Addr.fromBytes([b[0], b[1], b[2], b[3]]) },
                rest: rem[4..],
            };
        },
        CODE_IP6 => {
            const b = try readSlice(rem, 16);
            let octs: [16]u8 = undefined;
            for (i of 0..16) { octs[i] = b[i]; }
            return DecodedProtocol{
                protocol: Protocol{ .Ip6 = Ipv6Addr.fromBytes(octs) },
                rest: rem[16..],
            };
        },
        CODE_TCP => {
            const b = try readSlice(rem, 2);
            return DecodedProtocol{
                protocol: Protocol{ .Tcp = (@as(u16, b[0]) << 8) | @as(u16, b[1]) },
                rest: rem[2..],
            };
        },
        CODE_UDP => {
            const b = try readSlice(rem, 2);
            return DecodedProtocol{
                protocol: Protocol{ .Udp = (@as(u16, b[0]) << 8) | @as(u16, b[1]) },
                rest: rem[2..],
            };
        },
        CODE_DCCP => {
            const b = try readSlice(rem, 2);
            return DecodedProtocol{
                protocol: Protocol{ .Dccp = (@as(u16, b[0]) << 8) | @as(u16, b[1]) },
                rest: rem[2..],
            };
        },
        CODE_SCTP => {
            const b = try readSlice(rem, 2);
            return DecodedProtocol{
                protocol: Protocol{ .Sctp = (@as(u16, b[0]) << 8) | @as(u16, b[1]) },
                rest: rem[2..],
            };
        },
        CODE_MEMORY => {
            const b = try readSlice(rem, 8);
            let arr: [8]u8 = [b[0], b[1], b[2], b[3], b[4], b[5], b[6], b[7]];
            return DecodedProtocol{
                protocol: Protocol{ .Memory = std.mem.readInt(u64, &arr, .big) },
                rest: rem[8..],
            };
        },
        CODE_IPCIDR => {
            const b = try readSlice(rem, 1);
            return DecodedProtocol{
                protocol: Protocol{ .Ipcidr = b[0] },
                rest: rem[1..],
            };
        },
        CODE_DNS => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Dns = lp.data }, rest: lp.rest };
        },
        CODE_DNS4 => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Dns4 = lp.data }, rest: lp.rest };
        },
        CODE_DNS6 => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Dns6 = lp.data }, rest: lp.rest };
        },
        CODE_DNSADDR => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Dnsaddr = lp.data }, rest: lp.rest };
        },
        CODE_UNIX => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Unix = lp.data }, rest: lp.rest };
        },
        CODE_IP6ZONE => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Ip6zone = lp.data }, rest: lp.rest };
        },
        CODE_SNI => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Sni = lp.data }, rest: lp.rest };
        },
        CODE_HTTP_PATH => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .HttpPath = lp.data }, rest: lp.rest };
        },
        CODE_CERTHASH => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Certhash = lp.data }, rest: lp.rest };
        },
        CODE_GARLIC64 => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Garlic64 = lp.data }, rest: lp.rest };
        },
        CODE_GARLIC32 => {
            const lp = try readLenPrefixed(rem);
            return DecodedProtocol{ protocol: Protocol{ .Garlic32 = lp.data }, rest: lp.rest };
        },
        CODE_P2P => {
            const lp = try readLenPrefixed(rem);
            const peer = try PeerId.fromBytes(lp.data);
            return DecodedProtocol{ protocol: Protocol{ .P2p = peer }, rest: lp.rest };
        },
        CODE_ONION => {
            const b = try readSlice(rem, 12);
            let h: [10]u8 = undefined;
            for (i of 0..10) { h[i] = b[i]; }
            const port: u16 = (@as(u16, b[10]) << 8) | @as(u16, b[11]);
            return DecodedProtocol{
                protocol: Protocol{ .Onion = Onion2Addr{ hash: h, port: port } },
                rest: rem[12..],
            };
        },
        CODE_ONION3 => {
            const b = try readSlice(rem, 37);
            let h: [35]u8 = undefined;
            for (i of 0..35) { h[i] = b[i]; }
            const port: u16 = (@as(u16, b[35]) << 8) | @as(u16, b[36]);
            return DecodedProtocol{
                protocol: Protocol{ .Onion3 = Onion3Addr.fromParts(h, port) },
                rest: rem[37..],
            };
        },
        CODE_HTTP => DecodedProtocol{ protocol: Protocol{ .Http = {} }, rest: rem },
        CODE_HTTPS => DecodedProtocol{ protocol: Protocol{ .Https = {} }, rest: rem },
        CODE_TLS => DecodedProtocol{ protocol: Protocol{ .Tls = {} }, rest: rem },
        CODE_NOISE => DecodedProtocol{ protocol: Protocol{ .Noise = {} }, rest: rem },
        CODE_QUIC => DecodedProtocol{ protocol: Protocol{ .Quic = {} }, rest: rem },
        CODE_QUIC_V1 => DecodedProtocol{ protocol: Protocol{ .QuicV1 = {} }, rest: rem },
        CODE_UDT => DecodedProtocol{ protocol: Protocol{ .Udt = {} }, rest: rem },
        CODE_UTP => DecodedProtocol{ protocol: Protocol{ .Utp = {} }, rest: rem },
        CODE_WS => DecodedProtocol{ protocol: Protocol{ .Ws = "/" }, rest: rem },
        CODE_WSS => DecodedProtocol{ protocol: Protocol{ .Wss = "/" }, rest: rem },
        CODE_P2P_CIRCUIT => DecodedProtocol{ protocol: Protocol{ .P2pCircuit = {} }, rest: rem },
        CODE_WEBTRANSPORT => DecodedProtocol{ protocol: Protocol{ .WebTransport = {} }, rest: rem },
        CODE_WEBRTC => DecodedProtocol{ protocol: Protocol{ .WebRTC = {} }, rest: rem },
        CODE_WEBRTC_DIRECT => DecodedProtocol{ protocol: Protocol{ .WebRTCDirect = {} }, rest: rem },
        CODE_P2P_WEBRTC_DIRECT => DecodedProtocol{ protocol: Protocol{ .P2pWebRtcDirect = {} }, rest: rem },
        CODE_P2P_WEBRTC_STAR => DecodedProtocol{ protocol: Protocol{ .P2pWebRtcStar = {} }, rest: rem },
        CODE_P2P_WEBSOCKET_STAR => DecodedProtocol{ protocol: Protocol{ .P2pWebSocketStar = {} }, rest: rem },
        CODE_P2P_STARDUST => DecodedProtocol{ protocol: Protocol{ .P2pStardust = {} }, rest: rem },
        else => MultiaddrError.UnknownProtocolId,
    };
}

// ---------------------------------------------------------------------------
// Human-Readable String Parsing & Formatting
// ---------------------------------------------------------------------------

/// Slash-delimited segment iterator for parsing multiaddr strings.
pub struct SlashIter {
    data: []const u8,
    pos: usize,

    pub static fn init(s: []const u8): SlashIter {
        return SlashIter{ data: s, pos: 0 };
    }

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.data.len) return null;
        let end = _.pos;
        while (end < _.data.len && _.data[end] != '/') {
            end += 1;
        }
        const seg = _.data[_.pos..end];
        _.pos = if (end < _.data.len) end + 1 else _.data.len;
        return seg;
    }

    pub fn remainder(): []const u8 {
        if (_.pos >= _.data.len) return "";
        return _.data[_.pos..];
    }

    pub fn consumeAll(*_): []const u8 {
        const rem = _.remainder();
        _.pos = _.data.len;
        return rem;
    }
}

/// Parses one `Protocol` from a slash-delimited string iterator.
pub fn protocolFromStrParts(it: *SlashIter): MultiaddrError!Protocol {
    const name = it.next() ?? return MultiaddrError.InvalidProtocolString;

    if (std.mem.eql(u8, name, "ip4")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Ip4 = try Ipv4Addr.parse(s) };
    }
    if (std.mem.eql(u8, name, "ip6")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Ip6 = try Ipv6Addr.parse(s) };
    }
    if (std.mem.eql(u8, name, "tcp")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Tcp = try parseU16Dec(s) };
    }
    if (std.mem.eql(u8, name, "udp")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Udp = try parseU16Dec(s) };
    }
    if (std.mem.eql(u8, name, "dccp")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Dccp = try parseU16Dec(s) };
    }
    if (std.mem.eql(u8, name, "sctp")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Sctp = try parseU16Dec(s) };
    }
    if (std.mem.eql(u8, name, "memory")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Memory = try parseU64Dec(s) };
    }
    if (std.mem.eql(u8, name, "ipcidr")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        const v = try parseU16Dec(s);
        if (v > 255) return MultiaddrError.InvalidCidr;
        return Protocol{ .Ipcidr = @intCast(v) };
    }
    if (std.mem.eql(u8, name, "dns")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Dns = s };
    }
    if (std.mem.eql(u8, name, "dns4")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Dns4 = s };
    }
    if (std.mem.eql(u8, name, "dns6")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Dns6 = s };
    }
    if (std.mem.eql(u8, name, "dnsaddr")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Dnsaddr = s };
    }
    if (std.mem.eql(u8, name, "unix")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Unix = s };
    }
    if (std.mem.eql(u8, name, "ip6zone")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        if (s.len == 0) return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Ip6zone = s };
    }
    if (std.mem.eql(u8, name, "sni")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Sni = s };
    }
    if (std.mem.eql(u8, name, "http-path")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .HttpPath = s };
    }
    if (std.mem.eql(u8, name, "p2p") || std.mem.eql(u8, name, "ipfs")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        const peer = try PeerId.fromBase58(s);
        return Protocol{ .P2p = peer };
    }
    if (std.mem.eql(u8, name, "onion3")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Onion3 = try Onion3Addr.parse(s) };
    }
    if (std.mem.eql(u8, name, "onion")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        let cpos: usize? = null;
        for (i of 0..s.len) {
            if (s[i] == ':') { cpos = i; break; }
        }
        const idx = cpos ?? return MultiaddrError.InvalidOnionAddress;
        if (idx != 16) return MultiaddrError.InvalidOnionAddress;
        let h: [10]u8 = undefined;
        const n = try decodeBase32(s[0..idx], &h);
        if (n != 10) return MultiaddrError.InvalidOnionAddress;
        const p = try parseU16Dec(s[idx + 1 ..]);
        if (p == 0) return MultiaddrError.InvalidPort;
        return Protocol{ .Onion = Onion2Addr{ hash: h, port: p } };
    }
    if (std.mem.eql(u8, name, "certhash")) {
        const s = it.next() ?? return MultiaddrError.InvalidProtocolString;
        return Protocol{ .Certhash = s };
    }
    if (std.mem.eql(u8, name, "http")) return Protocol{ .Http = {} };
    if (std.mem.eql(u8, name, "https")) return Protocol{ .Https = {} };
    if (std.mem.eql(u8, name, "tls")) return Protocol{ .Tls = {} };
    if (std.mem.eql(u8, name, "noise")) return Protocol{ .Noise = {} };
    if (std.mem.eql(u8, name, "quic")) return Protocol{ .Quic = {} };
    if (std.mem.eql(u8, name, "quic-v1")) return Protocol{ .QuicV1 = {} };
    if (std.mem.eql(u8, name, "udt")) return Protocol{ .Udt = {} };
    if (std.mem.eql(u8, name, "utp")) return Protocol{ .Utp = {} };
    if (std.mem.eql(u8, name, "ws")) return Protocol{ .Ws = "/" };
    if (std.mem.eql(u8, name, "wss")) return Protocol{ .Wss = "/" };
    if (std.mem.eql(u8, name, "p2p-circuit")) return Protocol{ .P2pCircuit = {} };
    if (std.mem.eql(u8, name, "webtransport")) return Protocol{ .WebTransport = {} };
    if (std.mem.eql(u8, name, "webrtc")) return Protocol{ .WebRTC = {} };
    if (std.mem.eql(u8, name, "webrtc-direct")) return Protocol{ .WebRTCDirect = {} };
    if (std.mem.eql(u8, name, "p2p-webrtc-direct")) return Protocol{ .P2pWebRtcDirect = {} };
    if (std.mem.eql(u8, name, "p2p-webrtc-star")) return Protocol{ .P2pWebRtcStar = {} };
    if (std.mem.eql(u8, name, "p2p-websocket-star")) return Protocol{ .P2pWebSocketStar = {} };
    if (std.mem.eql(u8, name, "p2p-stardust")) return Protocol{ .P2pStardust = {} };

    return MultiaddrError.UnknownProtocolString;
}

/// Formats a single `Protocol` component as `/tag[/value]` into `out`.
pub fn formatProtocol(p: Protocol, out: *std.ArrayList(u8), alloc: std.mem.Allocator): !void {
    try out.append(alloc, '/');
    try out.appendSlice(alloc, protocolTag(p));
    switch (p) {
        .Ip4 => |addr| {
            try out.append(alloc, '/');
            try addr.formatInto(out, alloc);
        },
        .Ip6 => |addr| {
            try out.append(alloc, '/');
            try addr.formatInto(out, alloc);
        },
        .Tcp => |port| {
            try out.append(alloc, '/');
            try appendU64Dec(out, alloc, @as(u64, port));
        },
        .Udp => |port| {
            try out.append(alloc, '/');
            try appendU64Dec(out, alloc, @as(u64, port));
        },
        .Dccp => |port| {
            try out.append(alloc, '/');
            try appendU64Dec(out, alloc, @as(u64, port));
        },
        .Sctp => |port| {
            try out.append(alloc, '/');
            try appendU64Dec(out, alloc, @as(u64, port));
        },
        .Memory => |port| {
            try out.append(alloc, '/');
            try appendU64Dec(out, alloc, port);
        },
        .Ipcidr => |prefix| {
            try out.append(alloc, '/');
            try appendU64Dec(out, alloc, @as(u64, prefix));
        },
        .Dns => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .Dns4 => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .Dns6 => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .Dnsaddr => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .Unix => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .Ip6zone => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .Sni => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .HttpPath => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .Certhash => |s| { try out.append(alloc, '/'); try out.appendSlice(alloc, s); },
        .P2p => |peer| {
            try out.append(alloc, '/');
            try peer.toBase58(out, alloc);
        },
        .Onion => |o| {
            try out.append(alloc, '/');
            try encodeBase32Lower(&o.hash, out, alloc);
            try out.append(alloc, ':');
            try appendU64Dec(out, alloc, @as(u64, o.port));
        },
        .Onion3 => |o3| {
            try out.append(alloc, '/');
            try o3.formatInto(out, alloc);
        },
        else => {},
    }
}
