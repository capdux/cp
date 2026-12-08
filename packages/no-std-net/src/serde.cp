// packages/no-std-net/src/serde.cp
// Human-readable and compact binary serialization/deserialization (ports ser.rs, de.rs, helper.rs)

import { Ipv4Addr } from "./ipv4.cp";
import { Ipv6Addr } from "./ipv6.cp";
import { IpAddr } from "./ip.cp";
import { SocketAddr, SocketAddrV4, SocketAddrV6 } from "./addr.cp";
import { parseIpv4Addr, parseIpv6Addr, parseIpAddr, parseSocketAddrV4, parseSocketAddrV6, parseSocketAddr } from "./parser.cp";
import { readU16BE, writeU16BE } from "cap:bin";

pub error CodecError {
    BufferTooSmall,
    InvalidTag,
    InvalidSyntax,
}

/// Fixed-size stack string buffer matching `no_std_net::ser::SerDisplay` (64 bytes).
pub struct SerDisplay {
    buf: [64]u8,
    len: usize,

    static fn init(): SerDisplay {
        return SerDisplay { buf: undefined, len: 0 };
    }

    fn asStr(*_): []const u8 {
        return _.buf[0.._.len];
    }

    fn clear(*_) {
        _.len = 0;
    }

    fn writeSlice(*_, data: []const u8): bool {
        if (_.len + data.len > _.buf.len) return false;
        @memcpy(_.buf[_.len .. _.len + data.len], data);
        _.len += data.len;
        return true;
    }
}

/// Serialize Ipv4Addr in human-readable form (dotted decimal string).
pub fn serializeIpv4Human(addr: Ipv4Addr, out: []u8): ([]const u8) ! CodecError {
    const s = addr.format(out);
    if (s.len == 0) return error.BufferTooSmall;
    return s;
}

/// Serialize Ipv4Addr in compact binary form (4 octets).
pub fn serializeIpv4Binary(addr: Ipv4Addr, out: []u8): usize ! CodecError {
    if (out.len < 4) return error.BufferTooSmall;
    const o = addr.octets();
    @memcpy(out[0..4], &o);
    return 4;
}

/// Deserialize Ipv4Addr from human-readable dotted decimal string.
pub fn deserializeIpv4Human(input: []const u8): Ipv4Addr ! CodecError {
    return parseIpv4Addr(input) catch return error.InvalidSyntax;
}

/// Deserialize Ipv4Addr from 4 binary octets.
pub fn deserializeIpv4Binary(input: []const u8): Ipv4Addr ! CodecError {
    if (input.len < 4) return error.BufferTooSmall;
    return Ipv4Addr.init(input[0], input[1], input[2], input[3]);
}

/// Serialize Ipv6Addr in human-readable RFC 5952 string form.
pub fn serializeIpv6Human(addr: Ipv6Addr, out: []u8): ([]const u8) ! CodecError {
    const s = addr.format(out);
    if (s.len == 0) return error.BufferTooSmall;
    return s;
}

/// Serialize Ipv6Addr in compact binary form (16 octets).
pub fn serializeIpv6Binary(addr: Ipv6Addr, out: []u8): usize ! CodecError {
    if (out.len < 16) return error.BufferTooSmall;
    const o = addr.octets();
    @memcpy(out[0..16], &o);
    return 16;
}

/// Deserialize Ipv6Addr from human-readable string.
pub fn deserializeIpv6Human(input: []const u8): Ipv6Addr ! CodecError {
    return parseIpv6Addr(input) catch return error.InvalidSyntax;
}

/// Deserialize Ipv6Addr from 16 binary octets.
pub fn deserializeIpv6Binary(input: []const u8): Ipv6Addr ! CodecError {
    if (input.len < 16) return error.BufferTooSmall;
    let o: [16]u8 = undefined;
    @memcpy(&o, input[0..16]);
    return Ipv6Addr.fromOctets(o);
}

/// Serialize IpAddr in human-readable form.
pub fn serializeIpHuman(addr: IpAddr, out: []u8): ([]const u8) ! CodecError {
    const s = addr.format(out);
    if (s.len == 0) return error.BufferTooSmall;
    return s;
}

/// Serialize IpAddr in compact tagged binary form: [0, 4 octets] for V4, [1, 16 octets] for V6.
pub fn serializeIpBinary(addr: IpAddr, out: []u8): usize ! CodecError {
    return switch (addr) {
        IpAddr.V4 => |v4| blk: {
            if (out.len < 5) return error.BufferTooSmall;
            out[0] = 0;
            const o = v4.octets();
            @memcpy(out[1..5], &o);
            break :blk 5;
        },
        IpAddr.V6 => |v6| blk: {
            if (out.len < 17) return error.BufferTooSmall;
            out[0] = 1;
            const o = v6.octets();
            @memcpy(out[1..17], &o);
            break :blk 17;
        },
    };
}

/// Deserialize IpAddr from human-readable string.
pub fn deserializeIpHuman(input: []const u8): IpAddr ! CodecError {
    return parseIpAddr(input) catch return error.InvalidSyntax;
}

/// Deserialize IpAddr from compact tagged binary bytes.
pub fn deserializeIpBinary(input: []const u8): IpAddr ! CodecError {
    if (input.len < 1) return error.BufferTooSmall;
    if (input[0] == 0) {
        return IpAddr { V4: try deserializeIpv4Binary(input[1..]) };
    }
    if (input[0] == 1) {
        return IpAddr { V6: try deserializeIpv6Binary(input[1..]) };
    }
    return error.InvalidTag;
}

/// Serialize SocketAddrV4 in human-readable form (`a.b.c.d:port`).
pub fn serializeSocketV4Human(addr: SocketAddrV4, out: []u8): ([]const u8) ! CodecError {
    const s = addr.format(out);
    if (s.len == 0) return error.BufferTooSmall;
    return s;
}

/// Serialize SocketAddrV4 in compact binary form (4 IP octets + 2-byte big-endian port).
pub fn serializeSocketV4Binary(addr: SocketAddrV4, out: []u8): usize ! CodecError {
    if (out.len < 6) return error.BufferTooSmall;
    const o = addr.ip().octets();
    @memcpy(out[0..4], &o);
    * = writeU16BE(out, 4, addr.port());
    return 6;
}

/// Deserialize SocketAddrV4 from human-readable string.
pub fn deserializeSocketV4Human(input: []const u8): SocketAddrV4 ! CodecError {
    return parseSocketAddrV4(input) catch return error.InvalidSyntax;
}

/// Deserialize SocketAddrV4 from 6 binary bytes.
pub fn deserializeSocketV4Binary(input: []const u8): SocketAddrV4 ! CodecError {
    if (input.len < 6) return error.BufferTooSmall;
    const ip = try deserializeIpv4Binary(input[0..4]);
    const p = readU16BE(input, 4) orelse return error.BufferTooSmall;
    return SocketAddrV4.init(ip, p);
}

/// Serialize SocketAddrV6 in human-readable form (`[ip]:port`).
pub fn serializeSocketV6Human(addr: SocketAddrV6, out: []u8): ([]const u8) ! CodecError {
    const s = addr.format(out);
    if (s.len == 0) return error.BufferTooSmall;
    return s;
}

/// Serialize SocketAddrV6 in compact binary form (16 IP octets + 2-byte big-endian port).
pub fn serializeSocketV6Binary(addr: SocketAddrV6, out: []u8): usize ! CodecError {
    if (out.len < 18) return error.BufferTooSmall;
    const o = addr.ip().octets();
    @memcpy(out[0..16], &o);
    * = writeU16BE(out, 16, addr.port());
    return 18;
}

/// Deserialize SocketAddrV6 from human-readable string.
pub fn deserializeSocketV6Human(input: []const u8): SocketAddrV6 ! CodecError {
    return parseSocketAddrV6(input) catch return error.InvalidSyntax;
}

/// Deserialize SocketAddrV6 from 18 binary bytes.
pub fn deserializeSocketV6Binary(input: []const u8): SocketAddrV6 ! CodecError {
    if (input.len < 18) return error.BufferTooSmall;
    const ip = try deserializeIpv6Binary(input[0..16]);
    const p = readU16BE(input, 16) orelse return error.BufferTooSmall;
    return SocketAddrV6.init(ip, p, 0, 0);
}

/// Serialize SocketAddr in human-readable form.
pub fn serializeSocketHuman(addr: SocketAddr, out: []u8): ([]const u8) ! CodecError {
    const s = addr.format(out);
    if (s.len == 0) return error.BufferTooSmall;
    return s;
}

/// Serialize SocketAddr in compact tagged binary form: [0, v4(6)] or [1, v6(18)].
pub fn serializeSocketBinary(addr: SocketAddr, out: []u8): usize ! CodecError {
    return switch (addr) {
        SocketAddr.V4 => |v4| blk: {
            if (out.len < 7) return error.BufferTooSmall;
            out[0] = 0;
            const n = try serializeSocketV4Binary(v4, out[1..]);
            break :blk 1 + n;
        },
        SocketAddr.V6 => |v6| blk: {
            if (out.len < 19) return error.BufferTooSmall;
            out[0] = 1;
            const n = try serializeSocketV6Binary(v6, out[1..]);
            break :blk 1 + n;
        },
    };
}

/// Deserialize SocketAddr from human-readable string.
pub fn deserializeSocketHuman(input: []const u8): SocketAddr ! CodecError {
    return parseSocketAddr(input) catch return error.InvalidSyntax;
}

/// Deserialize SocketAddr from compact tagged binary bytes.
pub fn deserializeSocketBinary(input: []const u8): SocketAddr ! CodecError {
    if (input.len < 1) return error.BufferTooSmall;
    if (input[0] == 0) {
        return SocketAddr { V4: try deserializeSocketV4Binary(input[1..]) };
    }
    if (input[0] == 1) {
        return SocketAddr { V6: try deserializeSocketV6Binary(input[1..]) };
    }
    return error.InvalidTag;
}
