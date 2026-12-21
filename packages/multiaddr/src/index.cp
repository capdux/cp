// Source: crates.io/multiaddr@0.19.1 (https://github.com/multiformats/rust-multiaddr, MIT) | Upstream LOC: 1671 -> CP LOC: 1666 (99.7%)
//
// libp2p/IPFS self-describing network Multiaddr binary & string codec.
// Supports Protocol, Multiaddr, Onion3Addr, PeerId, Ipv4Addr, Ipv6Addr, and URL conversion.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import * as errors_mod from "./errors.cp";
import * as ip_mod from "./ip.cp";
import * as onion_mod from "./onion_addr.cp";
import * as proto_mod from "./protocol.cp";
import * as url_mod from "./from_url.cp";

pub const MultiaddrError = errors_mod.MultiaddrError;
pub const FromUrlError = errors_mod.FromUrlError;
pub const Ipv4Addr = ip_mod.Ipv4Addr;
pub const Ipv6Addr = ip_mod.Ipv6Addr;
pub const Onion3Addr = onion_mod.Onion3Addr;
pub const Onion2Addr = proto_mod.Onion2Addr;
pub const PeerId = proto_mod.PeerId;
pub const Protocol = proto_mod.Protocol;
pub const ProtocolTag = proto_mod.ProtocolTag;
pub const protocolCode = proto_mod.protocolCode;
pub const protocolTag = proto_mod.protocolTag;
pub const protocolEql = proto_mod.protocolEql;
pub const writeProtocolBytes = proto_mod.writeProtocolBytes;
pub const protocolFromBytes = proto_mod.protocolFromBytes;
pub const protocolFromStrParts = proto_mod.protocolFromStrParts;
pub const formatProtocol = proto_mod.formatProtocol;

// Re-export protocol code constants
pub const CODE_IP4 = proto_mod.CODE_IP4;
pub const CODE_TCP = proto_mod.CODE_TCP;
pub const CODE_UDP = proto_mod.CODE_UDP;
pub const CODE_IP6 = proto_mod.CODE_IP6;
pub const CODE_DNS = proto_mod.CODE_DNS;
pub const CODE_DNS4 = proto_mod.CODE_DNS4;
pub const CODE_DNS6 = proto_mod.CODE_DNS6;
pub const CODE_DNSADDR = proto_mod.CODE_DNSADDR;
pub const CODE_P2P = proto_mod.CODE_P2P;
pub const CODE_P2P_CIRCUIT = proto_mod.CODE_P2P_CIRCUIT;
pub const CODE_HTTP = proto_mod.CODE_HTTP;
pub const CODE_HTTPS = proto_mod.CODE_HTTPS;
pub const CODE_WS = proto_mod.CODE_WS;
pub const CODE_WSS = proto_mod.CODE_WSS;
pub const CODE_TLS = proto_mod.CODE_TLS;
pub const CODE_NOISE = proto_mod.CODE_NOISE;
pub const CODE_QUIC = proto_mod.CODE_QUIC;
pub const CODE_QUIC_V1 = proto_mod.CODE_QUIC_V1;
pub const CODE_UNIX = proto_mod.CODE_UNIX;
pub const CODE_MEMORY = proto_mod.CODE_MEMORY;
pub const CODE_ONION3 = proto_mod.CODE_ONION3;
pub const CODE_WEBTRANSPORT = proto_mod.CODE_WEBTRANSPORT;
pub const CODE_WEBRTC = proto_mod.CODE_WEBRTC;
pub const CODE_WEBRTC_DIRECT = proto_mod.CODE_WEBRTC_DIRECT;
pub const CODE_CERTHASH = proto_mod.CODE_CERTHASH;

// ---------------------------------------------------------------------------
// Protocol Iterator over a Multiaddr's Binary Buffer
// ---------------------------------------------------------------------------

pub struct ProtocolIter {
    slice: []const u8,

    pub static fn init(bytes: []const u8): ProtocolIter {
        return ProtocolIter{ slice: bytes };
    }

    pub fn next(*_): Protocol? {
        if (_.slice.len == 0) return null;
        if (decoded := protocolFromBytes(_.slice) catch null) {
            _.slice = decoded.rest;
            return decoded.protocol;
        }
        return null;
    }
}

// ---------------------------------------------------------------------------
// Multiaddr Core Struct
// ---------------------------------------------------------------------------

/// Self-describing network address stored in canonical binary multiaddr format.
pub struct Multiaddr {
    bytes: std.ArrayList(u8),

    /// Creates a new, empty `Multiaddr`.
    pub static fn empty(): Multiaddr {
        return Multiaddr{ bytes: std.ArrayList(u8).empty };
    }

    /// Creates a new, empty `Multiaddr` with preallocated byte capacity.
    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): MultiaddrError!Multiaddr {
        let list = OwnedBytes.init(alloc);
        list.reserve(cap) catch return MultiaddrError.OutOfMemory;
        return Multiaddr{ bytes: list };
    }

    /// Releases the underlying byte buffer.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.bytes.deinit(alloc);
    }

    /// Clones this `Multiaddr`.
    pub fn clone(alloc: std.mem.Allocator): MultiaddrError!Multiaddr {
        let out = Multiaddr.empty();
        out.bytes.appendSlice(alloc, _.bytes.items) catch return MultiaddrError.OutOfMemory;
        return out;
    }

    /// Parses a human-readable multiaddr string (e.g. `"/ip4/127.0.0.1/tcp/8080/ws"`).
    pub static fn fromStr(alloc: std.mem.Allocator, s: []const u8): MultiaddrError!Multiaddr {
        if (s.len == 0) {
            return Multiaddr.empty();
        }
        if (s[0] != '/') {
            return MultiaddrError.InvalidMultiaddr;
        }
        let ma = Multiaddr.empty();
        errdefer ma.deinit(alloc);

        // Trim single trailing slash if present (excluding root "/")
        let body = s[1..];
        if (body.len > 0 && body[body.len - 1] == '/') {
            body = body[0 .. body.len - 1];
        }
        if (body.len == 0) {
            return MultiaddrError.InvalidMultiaddr;
        }

        let it = proto_mod.SlashIter.init(body);
        while (it.pos < it.data.len) {
            const p = try protocolFromStrParts(&it);
            writeProtocolBytes(p, &ma.bytes, alloc) catch return MultiaddrError.OutOfMemory;
        }
        return ma;
    }

    /// Validates and constructs a `Multiaddr` from raw binary multiaddr bytes.
    pub static fn fromBytes(alloc: std.mem.Allocator, raw: []const u8): MultiaddrError!Multiaddr {
        let cursor = raw;
        while (cursor.len > 0) {
            const decoded = try protocolFromBytes(cursor);
            cursor = decoded.rest;
        }
        let ma = Multiaddr.empty();
        ma.bytes.appendSlice(alloc, raw) catch return MultiaddrError.OutOfMemory;
        return ma;
    }

    /// Returns the length in bytes of the binary representation.
    pub fn len(): usize {
        return _.bytes.items.len;
    }

    /// Returns true if this multiaddress contains zero protocols.
    pub fn isEmpty(): bool {
        return _.bytes.items.len == 0;
    }

    /// Returns a read-only view of the raw binary multiaddr bytes.
    pub fn asBytes(): []const u8 {
        return _.bytes.items;
    }

    /// Returns an owned copy of the raw binary bytes.
    pub fn toBytes(alloc: std.mem.Allocator): ![]u8 {
        return try unsafe { alloc.dupe(u8, _.bytes.items) };
    }

    /// Appends a `Protocol` component to the end of this multiaddr.
    pub fn push(*_, alloc: std.mem.Allocator, p: Protocol): MultiaddrError!void {
        writeProtocolBytes(p, &_.bytes, alloc) catch return MultiaddrError.OutOfMemory;
    }

    /// Pops and returns the last `Protocol` component, or `null` if empty.
    pub fn pop(*_): Protocol? {
        if (_.bytes.items.len == 0) return null;
        let slice: []const u8 = _.bytes.items;
        let last_proto: Protocol? = null;
        let last_start: usize = 0;
        let offset: usize = 0;

        while (slice.len > 0) {
            const decoded = protocolFromBytes(slice) catch return null;
            const consumed = slice.len - decoded.rest.len;
            last_start = offset;
            last_proto = decoded.protocol;
            offset += consumed;
            slice = decoded.rest;
        }
        _.bytes.items.len = last_start;
        return last_proto;
    }

    /// Returns an iterator over all `Protocol` components in this multiaddr.
    pub fn iter(): ProtocolIter {
        return ProtocolIter.init(_.bytes.items);
    }

    /// Counts the number of `Protocol` components in this multiaddr.
    pub fn protocolCount(): usize {
        let count: usize = 0;
        let it = _.iter();
        while (it.next() != null) {
            count += 1;
        }
        return count;
    }

    /// Returns true if `other` is a binary suffix of this multiaddr.
    pub fn endsWith(other: Multiaddr): bool {
        const a = _.bytes.items;
        const b = other.bytes.items;
        if (b.len > a.len) return false;
        return std.mem.eql(u8, a[a.len - b.len ..], b);
    }

    /// Appends `peer` as `/p2p/<peer>` if not already present at the end;
    /// fails with `PeerIdMismatch` if this multiaddr ends in a different `PeerId`.
    pub fn withP2p(*_, alloc: std.mem.Allocator, peer: PeerId): MultiaddrError!void {
        let last_p: Protocol? = null;
        let it = _.iter();
        while (p := it.next()) {
            last_p = p;
        }
        if (lp := last_p) {
            switch (lp) {
                .P2p => |existing| {
                    if (existing.eql(peer)) return;
                    return MultiaddrError.PeerIdMismatch;
                },
                else => {},
            }
        }
        try _.push(alloc, Protocol{ .P2p = peer });
    }

    /// Formats this `Multiaddr` into its canonical human-readable `/proto/val/...` string.
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        let it = _.iter();
        while (p := it.next()) {
            try formatProtocol(p, &out, alloc);
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Exact binary equality against another `Multiaddr`.
    pub fn eql(other: Multiaddr): bool {
        return std.mem.eql(u8, _.bytes.items, other.bytes.items);
    }
}

/// Converts a URL string into a `Multiaddr` strictly (fails on information loss).
pub fn fromUrl(alloc: std.mem.Allocator, url_str: []const u8): FromUrlError!Multiaddr {
    const raw = try url_mod.fromUrlBytes(alloc, url_str, false);
    defer { unsafe { alloc.free(raw); } }
    return Multiaddr.fromBytes(alloc, raw) catch return FromUrlError.InvalidMultiaddr;
}

/// Converts a URL string into a `Multiaddr`, ignoring unsupported URL components.
pub fn fromUrlLossy(alloc: std.mem.Allocator, url_str: []const u8): FromUrlError!Multiaddr {
    const raw = try url_mod.fromUrlBytes(alloc, url_str, true);
    defer { unsafe { alloc.free(raw); } }
    return Multiaddr.fromBytes(alloc, raw) catch return FromUrlError.InvalidMultiaddr;
}
