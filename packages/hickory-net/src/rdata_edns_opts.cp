// EDNS0 option codecs: ECS (RFC 7871), DNS Cookie (RFC 7873), NSID (RFC 5001), Padding (RFC 7830), EDE (RFC 8914), Keepalive (RFC 7828).

const std = @import("std");
import { DnsNetErr } from "./error.cp";
import { writeU16Be, readU16Be } from "./wire_dns.cp";

pub enum EdnsOptionCode: u16 {
    Nsid = 3,
    Dau = 5,
    Dhu = 6,
    N3u = 7,
    ClientSubnet = 8,
    Expire = 9,
    Cookie = 10,
    TcpKeepalive = 11,
    Padding = 12,
    Chain = 13,
    ExtendedDnsError = 15,
    Unknown = 65535,

    pub static fn fromU16(v: u16): EdnsOptionCode {
        return switch (v) {
            3 => .Nsid,
            5 => .Dau,
            6 => .Dhu,
            7 => .N3u,
            8 => .ClientSubnet,
            9 => .Expire,
            10 => .Cookie,
            11 => .TcpKeepalive,
            12 => .Padding,
            13 => .Chain,
            15 => .ExtendedDnsError,
            else => .Unknown,
        };
    }
}

/// RFC 8914 Extended DNS Error (EDE) codes.
pub enum ExtendedDnsErrorCode: u16 {
    Other = 0,
    UnsupportedDnskeyAlgorithm = 1,
    UnsupportedDsDigestType = 2,
    StaleAnswer = 3,
    ForgedAnswer = 4,
    DnssecIndeterminate = 5,
    DnssecBogus = 6,
    SignatureExpired = 7,
    SignatureNotYetValid = 8,
    DnskeyMissing = 9,
    RrsigsMissing = 10,
    NoZoneKeyBitSet = 11,
    NsecMissing = 12,
    CachedError = 13,
    NotReady = 14,
    Blocked = 15,
    Censored = 16,
    Filtered = 17,
    Prohibited = 18,
    StaleNxDomainAnswer = 19,
    NotAuthoritative = 20,
    NotSupported = 21,
    NoReachableAuthority = 22,
    NetworkError = 23,
    InvalidData = 24,

    pub static fn fromU16(v: u16): ExtendedDnsErrorCode {
        return switch (v) {
            0 => .Other,
            1 => .UnsupportedDnskeyAlgorithm,
            2 => .UnsupportedDsDigestType,
            3 => .StaleAnswer,
            4 => .ForgedAnswer,
            5 => .DnssecIndeterminate,
            6 => .DnssecBogus,
            7 => .SignatureExpired,
            8 => .SignatureNotYetValid,
            9 => .DnskeyMissing,
            10 => .RrsigsMissing,
            11 => .NoZoneKeyBitSet,
            12 => .NsecMissing,
            13 => .CachedError,
            14 => .NotReady,
            15 => .Blocked,
            16 => .Censored,
            17 => .Filtered,
            18 => .Prohibited,
            19 => .StaleNxDomainAnswer,
            20 => .NotAuthoritative,
            21 => .NotSupported,
            22 => .NoReachableAuthority,
            23 => .NetworkError,
            24 => .InvalidData,
            else => .Other,
        };
    }
}

/// RFC 7871 EDNS Client Subnet (ECS) option.
pub struct ClientSubnetOption {
    family: u16 = 1, // 1 = IPv4, 2 = IPv6
    source_prefix_len: u8 = 24,
    scope_prefix_len: u8 = 0,
    addr_bytes: []u8 = [],

    pub static fn ipv4(alloc: std.mem.Allocator, prefix_len: u8, octets: []const u8): ClientSubnetOption! {
        const byte_len: usize = (@as(usize, prefix_len) + 7) / 8;
        const copy_len = if (byte_len < octets.len) byte_len else octets.len;
        return ClientSubnetOption{
            family: 1,
            source_prefix_len: prefix_len,
            scope_prefix_len: 0,
            addr_bytes: unsafe { alloc.dupe(u8, octets[0..copy_len]) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.addr_bytes.len > 0) unsafe { alloc.free(_.addr_bytes); }
    }

    pub fn encodeOption(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        writeU16Be(&out, alloc, @intFromEnum(EdnsOptionCode.ClientSubnet))?;
        writeU16Be(&out, alloc, @intCast(4 + _.addr_bytes.len))?;
        writeU16Be(&out, alloc, _.family)?;
        out.append(alloc, _.source_prefix_len)?;
        out.append(alloc, _.scope_prefix_len)?;
        out.appendSlice(alloc, _.addr_bytes)?;
        return out.toOwnedSlice(alloc);
    }
}

/// RFC 8914 Extended DNS Error (EDE) option.
pub struct ExtendedDnsErrorOption {
    code: ExtendedDnsErrorCode = .Other,
    extra_text: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, code: ExtendedDnsErrorCode, text: []const u8): ExtendedDnsErrorOption! {
        return ExtendedDnsErrorOption{
            code: code,
            extra_text: unsafe { alloc.dupe(u8, text) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.extra_text.len > 0) unsafe { alloc.free(_.extra_text); }
    }

    pub fn encodeOption(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        writeU16Be(&out, alloc, @intFromEnum(EdnsOptionCode.ExtendedDnsError))?;
        writeU16Be(&out, alloc, @intCast(2 + _.extra_text.len))?;
        writeU16Be(&out, alloc, @intFromEnum(_.code))?;
        out.appendSlice(alloc, _.extra_text)?;
        return out.toOwnedSlice(alloc);
    }

    pub static fn decodePayload(alloc: std.mem.Allocator, payload: []const u8): ExtendedDnsErrorOption! {
        if (payload.len < 2) return DnsNetErr.MessageTooShort;
        const code = ExtendedDnsErrorCode.fromU16(readU16Be(payload, 0));
        return ExtendedDnsErrorOption.init(alloc, code, payload[2..]);
    }
}

/// RFC 7873 DNS Cookie (8-byte client cookie + optional 8..32-byte server cookie).
pub struct DnsCookieOption {
    client_cookie: [8]u8 = std.mem.zeroes([8]u8),
    server_cookie: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, client: [8]u8, server: []const u8): DnsCookieOption! {
        return DnsCookieOption{
            client_cookie: client,
            server_cookie: unsafe { alloc.dupe(u8, server) }?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.server_cookie.len > 0) unsafe { alloc.free(_.server_cookie); }
    }

    pub fn encodeOption(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        writeU16Be(&out, alloc, @intFromEnum(EdnsOptionCode.Cookie))?;
        writeU16Be(&out, alloc, @intCast(8 + _.server_cookie.len))?;
        out.appendSlice(alloc, &_.client_cookie)?;
        out.appendSlice(alloc, _.server_cookie)?;
        return out.toOwnedSlice(alloc);
    }
}

/// RFC 8467 / 7830 DNS Padding calculation: pad DoT/DoH/DoQ messages to multiples of `block_size` (default 128).
pub fn computePaddingBytes(current_msg_len: usize, block_size: usize): usize {
    const bs = if (block_size == 0) 128 else block_size;
    const with_opt_hdr = current_msg_len + 4;
    const rem = with_opt_hdr % bs;
    return if (rem == 0) 0 else bs - rem;
}
