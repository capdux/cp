// Origin: Inspired by _ref/Moltskin-Browser proxy-bridge.mjs + RFC 9110 CONNECT / RFC 1928 / RFC 1929
// lib/net/proxyTunnel.cp
// Production-grade authenticated upstream proxy URL parser, HTTP CONNECT + SOCKS5 (RFC 1928/1929)
// wire codecs, and RAII TCP tunnel connector for `cap:net`.
// 100% Pure Safe CP Strict-RAII (zero opaque raw pointers, zero manual allocator calls).

const std = @import("std");
import { OwnedBytes, OwnedStr } from "cap:col";
import { Base64Variant, encodedLen, encodeToSlice } from "cap:base64";
import { Ipv4Addr } from "./address";
import { IpAddrCodec } from "./cidr";
import { shouldBypassProxy } from "./noproxy";
import { Socks5AddrType, Socks5ReplyCode, Socks5ConnectReply } from "./socks5";
import {
    ProxyTcpError,
    proxyTcpConnect,
    proxyTcpSendAll,
    proxyTcpRecv,
    proxyTcpClose,
} from "./_proxyTcp";

const MAX_CONNECT_HEADER_BYTES: usize = 65536;

/// Supported upstream proxy URI schemes.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ProxyScheme: u8 {
    Http = 0,
    Https = 1,
    Socks5 = 2,
    Socks5h = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Http => "http",
            .Https => "https",
            .Socks5 => "socks5",
            .Socks5h => "socks5h",
        };
    }

    pub fn defaultPort(): u16 {
        return switch (_) {
            .Http => 80,
            .Https => 443,
            .Socks5 => 1080,
            .Socks5h => 1080,
        };
    }

    pub fn isSocks5(): bool {
        return _ == .Socks5 || _ == .Socks5h;
    }

    pub fn resolvesRemote(): bool {
        return _ == .Http || _ == .Https || _ == .Socks5h;
    }
}

/// Errors produced during proxy URL parsing, authentication, and tunnel establishment.
pub err ProxyAuthError {
    InvalidProxyUrl,
    UnsupportedScheme,
    ConnectFailed,
    AuthRequired,
    AuthRejected,
    TunnelRejected,
    SocksProtocolError,
    Timeout,
    IoError,
    OutOfMemory,
}

fn mapTcpError(e: ProxyTcpError): ProxyAuthError {
    return switch (e) {
        ProxyTcpError.InvalidHost => ProxyAuthError.InvalidProxyUrl,
        ProxyTcpError.ConnectFailed => ProxyAuthError.ConnectFailed,
        ProxyTcpError.Timeout => ProxyAuthError.Timeout,
        ProxyTcpError.IoError => ProxyAuthError.IoError,
    };
}

fn hasControlOrSpace(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c <= 0x20 || c == 0x7F) return true;
    }
    return false;
}

fn hasControlChars(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < 0x20 || c == 0x7F) return true;
    }
    return false;
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn percentDecodeInto(out: *OwnedStr, src: []const u8): void!ProxyAuthError {
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '%') {
            if (i + 2 >= src.len) return ProxyAuthError.InvalidProxyUrl;
            const hi = hexNibble(src[i + 1]) ?? return ProxyAuthError.InvalidProxyUrl;
            const lo = hexNibble(src[i + 2]) ?? return ProxyAuthError.InvalidProxyUrl;
            const decoded: u8 = (hi << 4) | lo;
            if (decoded == '\r' || decoded == '\n' || decoded == 0) {
                return ProxyAuthError.InvalidProxyUrl;
            }
            out.appendByte(decoded) catch return ProxyAuthError.OutOfMemory;
            i += 3;
        } else {
            out.appendByte(src[i]) catch return ProxyAuthError.OutOfMemory;
            i += 1;
        }
    }
}

fn parseStrictPort(s: []const u8): u16? {
    if (s.len == 0 || s.len > 5) return null;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        val = val * 10 + @as(u32, c - '0');
        if (val > 65535) return null;
    }
    if (val == 0) return null;
    return @intCast(val);
}

fn appendHostPortFmt(out: *OwnedBytes, host: []const u8, port: u16): void!ProxyAuthError {
    let clean = host;
    if (clean.len >= 2 && clean[0] == '[' && clean[clean.len - 1] == ']') {
        clean = clean[1 .. clean.len - 1];
    }
    const is_v6 = std.mem.indexOfScalar(u8, clean, ':') != null;
    if (is_v6) {
        out.appendByte('[') catch return ProxyAuthError.OutOfMemory;
    }
    out.appendSlice(clean) catch return ProxyAuthError.OutOfMemory;
    if (is_v6) {
        out.appendByte(']') catch return ProxyAuthError.OutOfMemory;
    }
    out.appendFmt(":{d}", .{port}) catch return ProxyAuthError.OutOfMemory;
}

/// Parsed upstream proxy URL with RAII owned strings (percent-decoded credentials & normalized host).
pub struct ProxyUrl {
    pub scheme: ProxyScheme = .Http,
    pub host: OwnedStr,
    pub port: u16 = 80,
    pub username: OwnedStr,
    pub password: OwnedStr,
    pub has_auth: bool = false,

    /// Parses `http://`, `https://`, `socks5://`, or `socks5h://` proxy URLs with optional
    /// percent-encoded `user:pass@`, IPv6 `[::1]:port`, and default ports (`80`/`443`/`1080`).
    /// Rejects control characters, CRLF, whitespace, invalid percent-escapes, and empty hosts.
    pub static fn parse(alloc: std.mem.Allocator, raw_url: []const u8): ProxyUrl!ProxyAuthError {
        if (raw_url.len == 0 || hasControlOrSpace(raw_url)) {
            return ProxyAuthError.InvalidProxyUrl;
        }

        let scheme = ProxyScheme.Http;
        let rest = raw_url;

        if (sep := std.mem.indexOf(u8, raw_url, "://")) {
            if (sep == 0) return ProxyAuthError.InvalidProxyUrl;
            const scheme_str = raw_url[0..sep];
            if (std.ascii.eqlIgnoreCase(scheme_str, "http")) {
                scheme = .Http;
            } else if (std.ascii.eqlIgnoreCase(scheme_str, "https")) {
                scheme = .Https;
            } else if (std.ascii.eqlIgnoreCase(scheme_str, "socks5")) {
                scheme = .Socks5;
            } else if (std.ascii.eqlIgnoreCase(scheme_str, "socks5h")) {
                scheme = .Socks5h;
            } else {
                return ProxyAuthError.UnsupportedScheme;
            }
            rest = raw_url[sep + 3 ..];
        } else {
            // Reject scheme-like prefixes without `://` such as `ftp:foo` unless it is `host:port`
            if (colon := std.mem.indexOfScalar(u8, raw_url, ':')) {
                const after_colon = raw_url[colon + 1 ..];
                if (raw_url[0] != '[' && parseStrictPort(after_colon) == null) {
                    // Could still have user:pass@host:port without scheme — check for '@'
                    if (std.mem.indexOfScalar(u8, raw_url, '@') == null) {
                        return ProxyAuthError.InvalidProxyUrl;
                    }
                }
            }
        }

        // Strip trailing path starting at '/'; reject '?' or '#' fragments in proxy URI
        if (std.mem.indexOfScalar(u8, rest, '?') != null || std.mem.indexOfScalar(u8, rest, '#') != null) {
            return ProxyAuthError.InvalidProxyUrl;
        }
        let authority = rest;
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            // Allow only trailing `/` or empty path; reject non-empty path components if invalid
            authority = rest[0..slash];
        }
        if (authority.len == 0) return ProxyAuthError.InvalidProxyUrl;

        let username = OwnedStr.init(alloc);
        let password = OwnedStr.init(alloc);
        let has_auth = false;

        let hostport = authority;
        if (at_pos := std.mem.lastIndexOfScalar(u8, authority, '@')) {
            const userinfo = authority[0..at_pos];
            hostport = authority[at_pos + 1 ..];
            if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
                percentDecodeInto(*username, userinfo[0..colon])?;
                percentDecodeInto(*password, userinfo[colon + 1 ..])?;
            } else {
                percentDecodeInto(*username, userinfo)?;
            }
            has_auth = username.len > 0 || password.len > 0;
        }

        if (hostport.len == 0) return ProxyAuthError.InvalidProxyUrl;

        let parsed_host: []const u8 = "";
        let port: u16 = scheme.defaultPort();

        if (hostport[0] == '[') {
            const close_idx = std.mem.indexOfScalar(u8, hostport, ']') ?? return ProxyAuthError.InvalidProxyUrl;
            parsed_host = hostport[1..close_idx];
            if (parsed_host.len == 0 || std.mem.indexOfScalar(u8, parsed_host, '[') != null) {
                return ProxyAuthError.InvalidProxyUrl;
            }
            if (close_idx + 1 < hostport.len) {
                if (hostport[close_idx + 1] != ':') return ProxyAuthError.InvalidProxyUrl;
                const p = parseStrictPort(hostport[close_idx + 2 ..]) ?? return ProxyAuthError.InvalidProxyUrl;
                port = p;
            }
        } else {
            let colon_pos: usize? = null;
            let k: usize = 0;
            while (k < hostport.len) : (k += 1) {
                const c = hostport[k];
                if (c == '[' || c == ']' || c == '\\' || c == '@') {
                    return ProxyAuthError.InvalidProxyUrl;
                }
                if (c == ':') {
                    if (colon_pos != null) return ProxyAuthError.InvalidProxyUrl;
                    colon_pos = k;
                }
            }
            if (cp := colon_pos) {
                parsed_host = hostport[0..cp];
                const p = parseStrictPort(hostport[cp + 1 ..]) ?? return ProxyAuthError.InvalidProxyUrl;
                port = p;
            } else {
                parsed_host = hostport;
            }
        }

        if (parsed_host.len == 0) return ProxyAuthError.InvalidProxyUrl;

        let host_owned = OwnedStr.init(alloc);
        host_owned.appendSlice(parsed_host) catch return ProxyAuthError.OutOfMemory;

        return ProxyUrl{
            scheme: scheme,
            host: move host_owned,
            port: port,
            username: move username,
            password: move password,
            has_auth: has_auth,
        };
    }

    pub fn hostStr(): []const u8 {
        return _.host.asSlice();
    }

    pub fn usernameStr(): []const u8 {
        return _.username.asSlice();
    }

    pub fn passwordStr(): []const u8 {
        return _.password.asSlice();
    }

    /// Formats the proxy URL with any password replaced by `***` so logs never leak secrets.
    pub fn redactedString(alloc: std.mem.Allocator): OwnedStr!ProxyAuthError {
        let out = OwnedStr.init(alloc);
        out.appendSlice(_.scheme.asStr()) catch return ProxyAuthError.OutOfMemory;
        out.appendSlice("://") catch return ProxyAuthError.OutOfMemory;
        if (_.has_auth) {
            if (_.username.len > 0) {
                out.appendSlice(_.username.asSlice()) catch return ProxyAuthError.OutOfMemory;
                out.appendSlice(":***@") catch return ProxyAuthError.OutOfMemory;
            } else {
                out.appendSlice("***:***@") catch return ProxyAuthError.OutOfMemory;
            }
        }
        appendHostPortFmt(*out, _.host.asSlice(), _.port)?;
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.host.~init();
        _.username.~init();
        _.password.~init();
    }
}

/// Builds `"Proxy-Authorization: Basic <base64(username:password)>"` using `cap:base64` SIMD codec.
pub fn buildProxyBasicAuthHeader(
    alloc: std.mem.Allocator,
    username: []const u8,
    password: []const u8,
): OwnedBytes!ProxyAuthError {
    if (hasControlChars(username) || hasControlChars(password)) {
        return ProxyAuthError.InvalidProxyUrl;
    }
    let creds = OwnedBytes.init(alloc);
    creds.reserve(username.len + 1 + password.len) catch return ProxyAuthError.OutOfMemory;
    creds.appendSlice(username) catch return ProxyAuthError.OutOfMemory;
    creds.appendByte(':') catch return ProxyAuthError.OutOfMemory;
    creds.appendSlice(password) catch return ProxyAuthError.OutOfMemory;

    const prefix = "Proxy-Authorization: Basic ";
    const b64_len = encodedLen(creds.len, Base64Variant.Standard);
    let out = OwnedBytes.init(alloc);
    out.reserve(prefix.len + b64_len) catch return ProxyAuthError.OutOfMemory;
    out.appendSlice(prefix) catch return ProxyAuthError.OutOfMemory;

    const dst = out.buf[out.len .. out.len + b64_len];
    const written = encodeToSlice(dst, creds.asSlice(), Base64Variant.Standard) catch return ProxyAuthError.OutOfMemory;
    out.len += written.len;
    out.items = out.buf[0..out.len];
    return out;
}

/// Builds an RFC 9110 `CONNECT host:port HTTP/1.1` tunnel request with optional Basic auth header.
pub fn buildHttpConnectRequest(
    alloc: std.mem.Allocator,
    target_host: []const u8,
    target_port: u16,
    proxy_url: ProxyUrl,
): OwnedBytes!ProxyAuthError {
    if (target_host.len == 0 || target_port == 0 || hasControlOrSpace(target_host)) {
        return ProxyAuthError.InvalidProxyUrl;
    }

    let out = OwnedBytes.init(alloc);
    out.appendSlice("CONNECT ") catch return ProxyAuthError.OutOfMemory;
    appendHostPortFmt(*out, target_host, target_port)?;
    out.appendSlice(" HTTP/1.1\r\nHost: ") catch return ProxyAuthError.OutOfMemory;
    appendHostPortFmt(*out, target_host, target_port)?;
    out.appendSlice("\r\n") catch return ProxyAuthError.OutOfMemory;

    if (proxy_url.has_auth) {
        const auth_hdr = buildProxyBasicAuthHeader(alloc, proxy_url.username.asSlice(), proxy_url.password.asSlice())?;
        out.appendSlice(auth_hdr.asSlice()) catch return ProxyAuthError.OutOfMemory;
        out.appendSlice("\r\n") catch return ProxyAuthError.OutOfMemory;
    }

    out.appendSlice("Proxy-Connection: Keep-Alive\r\n\r\n") catch return ProxyAuthError.OutOfMemory;
    return out;
}

/// Parsed HTTP CONNECT proxy response metadata including pipelined trailing-byte offset.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ConnectResponse {
    pub status_code: u16 = 0,
    pub is_success: bool = false,
    pub auth_required: bool = false,
    pub header_end: usize = 0,
    pub trailing_offset: usize = 0,
    pub reason: []const u8 = "",

    pub fn is2xx(): bool {
        return _.status_code >= 200 && _.status_code < 300;
    }

    pub fn trailingBytes(raw: []const u8): []const u8 {
        if (_.trailing_offset >= raw.len) return &.{};
        return raw[_.trailing_offset..];
    }
}

/// Parses an HTTP CONNECT proxy response, checking 2xx, 407 `AuthRequired`, and the offset of
/// any pipelined trailing bytes immediately following `\r\n\r\n`.
pub fn parseHttpConnectResponse(raw: []const u8): ConnectResponse!ProxyAuthError {
    const hdr_end = std.mem.indexOf(u8, raw, "\r\n\r\n") ?? return ProxyAuthError.TunnelRejected;
    const line_end = std.mem.indexOf(u8, raw, "\r\n") ?? return ProxyAuthError.TunnelRejected;
    const status_line = raw[0..line_end];

    if (status_line.len < 12) return ProxyAuthError.TunnelRejected;
    if (!std.mem.startsWith(u8, status_line, "HTTP/1.")) return ProxyAuthError.TunnelRejected;
    if (status_line[7] != '0' && status_line[7] != '1') return ProxyAuthError.TunnelRejected;
    if (status_line[8] != ' ') return ProxyAuthError.TunnelRejected;

    const d0 = status_line[9];
    const d1 = status_line[10];
    const d2 = status_line[11];
    if (d0 < '0' || d0 > '9' || d1 < '0' || d1 > '9' || d2 < '0' || d2 > '9') {
        return ProxyAuthError.TunnelRejected;
    }
    if (status_line.len > 12 && status_line[12] != ' ') {
        return ProxyAuthError.TunnelRejected;
    }

    const code: u16 = (@as(u16, d0 - '0') * 100) + (@as(u16, d1 - '0') * 10) + @as(u16, d2 - '0');
    const reason = if (status_line.len > 13 && status_line[12] == ' ') status_line[13..] else "";

    return ConnectResponse{
        status_code: code,
        is_success: code >= 200 && code < 300,
        auth_required: code == 407,
        header_end: hdr_end,
        trailing_offset: hdr_end + 4,
        reason: reason,
    };
}

/// Pure RFC 1928 / RFC 1929 SOCKS5 client wire codec using RAII `OwnedBytes`.
pub struct Socks5ClientCodec {
    /// Encodes RFC 1928 client greeting: `[0x05, 0x01, 0x00]` (no auth) or `[0x05, 0x02, 0x00, 0x02]` (with auth).
    pub static fn encodeGreeting(alloc: std.mem.Allocator, has_auth: bool): OwnedBytes!ProxyAuthError {
        let out = OwnedBytes.init(alloc);
        if (has_auth) {
            const wire: [4]u8 = [0x05, 0x02, 0x00, 0x02];
            out.appendSlice(&wire) catch return ProxyAuthError.OutOfMemory;
        } else {
            const wire: [3]u8 = [0x05, 0x01, 0x00];
            out.appendSlice(&wire) catch return ProxyAuthError.OutOfMemory;
        }
        return out;
    }

    /// Parses 2-byte RFC 1928 server method selection `[0x05, METHOD]`.
    /// Returns `AuthRequired` when server returns `0xFF` (no acceptable method).
    pub static fn parseMethodSelection(raw: []const u8): u8!ProxyAuthError {
        if (raw.len < 2 || raw[0] != 0x05) {
            return ProxyAuthError.SocksProtocolError;
        }
        const method = raw[1];
        if (method == 0xFF) {
            return ProxyAuthError.AuthRequired;
        }
        if (method != 0x00 && method != 0x02) {
            return ProxyAuthError.SocksProtocolError;
        }
        return method;
    }

    /// Encodes RFC 1929 username/password subnegotiation: `[0x01, ULEN, USER, PLEN, PASS]`.
    pub static fn encodeUserPassAuth(
        alloc: std.mem.Allocator,
        user: []const u8,
        pass: []const u8,
    ): OwnedBytes!ProxyAuthError {
        if (user.len > 255 || pass.len > 255) {
            return ProxyAuthError.InvalidProxyUrl;
        }
        let out = OwnedBytes.init(alloc);
        out.reserve(3 + user.len + pass.len) catch return ProxyAuthError.OutOfMemory;
        out.appendByte(0x01) catch return ProxyAuthError.OutOfMemory;
        out.appendByte(@intCast(user.len)) catch return ProxyAuthError.OutOfMemory;
        out.appendSlice(user) catch return ProxyAuthError.OutOfMemory;
        out.appendByte(@intCast(pass.len)) catch return ProxyAuthError.OutOfMemory;
        out.appendSlice(pass) catch return ProxyAuthError.OutOfMemory;
        return out;
    }

    /// Parses 2-byte RFC 1929 authentication response `[0x01, STATUS]`.
    /// Returns `AuthRejected` when `STATUS != 0x00`.
    pub static fn parseUserPassResponse(raw: []const u8): void!ProxyAuthError {
        if (raw.len < 2 || raw[0] != 0x01) {
            return ProxyAuthError.SocksProtocolError;
        }
        if (raw[1] != 0x00) {
            return ProxyAuthError.AuthRejected;
        }
    }

    /// Encodes RFC 1928 `CONNECT` request supporting IPv4 (`0x01`), IPv6 (`0x04`), and Domain (`0x03`).
    pub static fn encodeConnectRequest(
        alloc: std.mem.Allocator,
        host: []const u8,
        port: u16,
        resolve_remote: bool,
    ): OwnedBytes!ProxyAuthError {
        if (host.len == 0 || port == 0 || hasControlOrSpace(host)) {
            return ProxyAuthError.InvalidProxyUrl;
        }
        let clean = host;
        if (clean.len >= 2 && clean[0] == '[' && clean[clean.len - 1] == ']') {
            clean = clean[1 .. clean.len - 1];
        }
        if (clean.len == 0) return ProxyAuthError.InvalidProxyUrl;

        let out = OwnedBytes.init(alloc);
        const port_hi: u8 = @intCast((port >> 8) & 0xFF);
        const port_lo: u8 = @intCast(port & 0xFF);

        // IP literals always use ATYP IPv4 (0x01) / IPv6 (0x04); hostnames use ATYP Domain (0x03).
        * = resolve_remote;
        if (v4 := Ipv4Addr.parse(clean)) {
            const head: [4]u8 = [0x05, 0x01, 0x00, 0x01];
            out.reserve(10) catch return ProxyAuthError.OutOfMemory;
            out.appendSlice(&head) catch return ProxyAuthError.OutOfMemory;
            out.appendSlice(&v4.octets) catch return ProxyAuthError.OutOfMemory;
            out.appendByte(port_hi) catch return ProxyAuthError.OutOfMemory;
            out.appendByte(port_lo) catch return ProxyAuthError.OutOfMemory;
            return out;
        }

        if (v6 := IpAddrCodec.parseV6(clean)) {
            const head: [4]u8 = [0x05, 0x01, 0x00, 0x04];
            const v6_bytes = IpAddrCodec.v6ToBytes(v6);
            out.reserve(22) catch return ProxyAuthError.OutOfMemory;
            out.appendSlice(&head) catch return ProxyAuthError.OutOfMemory;
            out.appendSlice(&v6_bytes) catch return ProxyAuthError.OutOfMemory;
            out.appendByte(port_hi) catch return ProxyAuthError.OutOfMemory;
            out.appendByte(port_lo) catch return ProxyAuthError.OutOfMemory;
            return out;
        }

        if (clean.len > 255) return ProxyAuthError.InvalidProxyUrl;
        const head: [5]u8 = [0x05, 0x01, 0x00, 0x03, @intCast(clean.len)];
        out.reserve(7 + clean.len) catch return ProxyAuthError.OutOfMemory;
        out.appendSlice(&head) catch return ProxyAuthError.OutOfMemory;
        out.appendSlice(clean) catch return ProxyAuthError.OutOfMemory;
        out.appendByte(port_hi) catch return ProxyAuthError.OutOfMemory;
        out.appendByte(port_lo) catch return ProxyAuthError.OutOfMemory;
        return out;
    }

    /// Parses RFC 1928 `CONNECT` reply supporting IPv4 (`0x01`), Domain (`0x03`), IPv6 (`0x04`),
    /// and all RFC 1928 reply codes (`0x00..0x08`).
    pub static fn parseConnectReply(raw: []const u8): Socks5ConnectReply!ProxyAuthError {
        if (raw.len < 4 || raw[0] != 0x05 || raw[2] != 0x00) {
            return ProxyAuthError.SocksProtocolError;
        }
        const rep = Socks5ReplyCode.fromByte(raw[1]) ?? return ProxyAuthError.SocksProtocolError;
        let res = Socks5ConnectReply{};
        res.reply = rep;

        const atyp = raw[3];
        if (atyp == 0x01) {
            if (raw.len < 10) return ProxyAuthError.SocksProtocolError;
            res.addr_type = Socks5AddrType.Ipv4;
            res.ipv4[0] = raw[4];
            res.ipv4[1] = raw[5];
            res.ipv4[2] = raw[6];
            res.ipv4[3] = raw[7];
            res.port = (@as(u16, raw[8]) << 8) | @as(u16, raw[9]);
            res.total_len = 10;
            return res;
        }
        if (atyp == 0x03) {
            if (raw.len < 5) return ProxyAuthError.SocksProtocolError;
            const dlen: usize = @intCast(raw[4]);
            const total: usize = 5 + dlen + 2;
            if (raw.len < total) return ProxyAuthError.SocksProtocolError;
            res.addr_type = Socks5AddrType.Domain;
            res.domain_len = dlen;
            if (dlen > 0) {
                @memcpy(res.domain_buf[0..dlen], raw[5 .. 5 + dlen]);
            }
            res.port = (@as(u16, raw[5 + dlen]) << 8) | @as(u16, raw[6 + dlen]);
            res.total_len = total;
            return res;
        }
        if (atyp == 0x04) {
            if (raw.len < 22) return ProxyAuthError.SocksProtocolError;
            res.addr_type = Socks5AddrType.Ipv6;
            @memcpy(res.ipv6[0..16], raw[4..20]);
            res.port = (@as(u16, raw[20]) << 8) | @as(u16, raw[21]);
            res.total_len = 22;
            return res;
        }
        return ProxyAuthError.SocksProtocolError;
    }
}

/// Dial configuration for `ProxyTunnelConn.dial`.
pub struct ProxyDialOptions {
    pub proxy_url: []const u8 = "",
    pub no_proxy: []const u8 = "",
    pub timeout_ms: u32 = 10_000,
}

fn readExactFd(fd: i32, out: []u8): void!ProxyAuthError {
    let got: usize = 0;
    while (got < out.len) {
        const n = proxyTcpRecv(fd, out[got..]) catch e => return mapTcpError(e);
        if (n == 0) return ProxyAuthError.SocksProtocolError;
        got += n;
    }
}

/// RAII TCP tunnel connection established directly or through an authenticated HTTP CONNECT / SOCKS5 proxy.
/// Automatically closes the underlying socket descriptor and frees buffered pipelined bytes in `~init()`.
pub struct ProxyTunnelConn {
    pub fd: i32 = -1,
    pub via_proxy: bool = false,
    pub scheme: ProxyScheme = .Http,
    pending_buf: OwnedBytes,
    pending_pos: usize = 0,

    /// Dials `target_host:target_port`, respecting `no_proxy` bypass and authenticating over
    /// HTTP `CONNECT` (`http://`/`https://`) or SOCKS5 RFC 1928/1929 (`socks5://`/`socks5h://`).
    pub static fn dial(
        alloc: std.mem.Allocator,
        target_host: []const u8,
        target_port: u16,
        opts: ProxyDialOptions,
    ): ProxyTunnelConn!ProxyAuthError {
        if (target_host.len == 0 || target_port == 0 || hasControlOrSpace(target_host)) {
            return ProxyAuthError.InvalidProxyUrl;
        }

        // Direct connection when proxy_url is empty or matched by NO_PROXY rules
        if (opts.proxy_url.len == 0 || shouldBypassProxy(opts.no_proxy, target_host, target_port)) {
            const direct_fd = proxyTcpConnect(target_host, target_port, opts.timeout_ms) catch e => return mapTcpError(e);
            return ProxyTunnelConn{
                fd: direct_fd,
                via_proxy: false,
                scheme: .Http,
                pending_buf: OwnedBytes.init(alloc),
                pending_pos: 0,
            };
        }

        const parsed = ProxyUrl.parse(alloc, opts.proxy_url)?;
        const proxy_fd = proxyTcpConnect(parsed.host.asSlice(), parsed.port, opts.timeout_ms) catch e => return mapTcpError(e);

        let conn = ProxyTunnelConn{
            fd: proxy_fd,
            via_proxy: true,
            scheme: parsed.scheme,
            pending_buf: OwnedBytes.init(alloc),
            pending_pos: 0,
        };

        if (parsed.scheme == .Http || parsed.scheme == .Https) {
            const req = buildHttpConnectRequest(alloc, target_host, target_port, parsed)?;
            conn.sendAll(req.asSlice())?;

            let rx = OwnedBytes.init(alloc);
            let tmp: [2048]u8 = undefined;
            while (std.mem.indexOf(u8, rx.asSlice(), "\r\n\r\n") == null) {
                const n = proxyTcpRecv(conn.fd, &tmp) catch e => return mapTcpError(e);
                if (n == 0) return ProxyAuthError.TunnelRejected;
                rx.appendSlice(tmp[0..n]) catch return ProxyAuthError.OutOfMemory;
                if (rx.len > MAX_CONNECT_HEADER_BYTES) return ProxyAuthError.TunnelRejected;
            }

            const resp = parseHttpConnectResponse(rx.asSlice())?;
            if (resp.auth_required) return ProxyAuthError.AuthRequired;
            if (!resp.is_success) return ProxyAuthError.TunnelRejected;

            // Preserve any pipelined trailing bytes received immediately after `\r\n\r\n`
            if (resp.trailing_offset < rx.len) {
                conn.pending_buf.appendSlice(rx.asSlice()[resp.trailing_offset..]) catch return ProxyAuthError.OutOfMemory;
            }
            return conn;
        }

        // SOCKS5 / SOCKS5h RFC 1928 + RFC 1929 handshake
        const greeting = Socks5ClientCodec.encodeGreeting(alloc, parsed.has_auth)?;
        conn.sendAll(greeting.asSlice())?;

        let method_buf: [2]u8 = [0; 2];
        readExactFd(conn.fd, &method_buf)?;
        const selected = Socks5ClientCodec.parseMethodSelection(&method_buf)?;

        if (selected == 0x02) {
            if (!parsed.has_auth) return ProxyAuthError.AuthRequired;
            const auth_pkt = Socks5ClientCodec.encodeUserPassAuth(
                alloc,
                parsed.username.asSlice(),
                parsed.password.asSlice(),
            )?;
            conn.sendAll(auth_pkt.asSlice())?;

            let auth_reply: [2]u8 = [0; 2];
            readExactFd(conn.fd, &auth_reply)?;
            Socks5ClientCodec.parseUserPassResponse(&auth_reply)?;
        }

        const connect_pkt = Socks5ClientCodec.encodeConnectRequest(
            alloc,
            target_host,
            target_port,
            parsed.scheme == .Socks5h,
        )?;
        conn.sendAll(connect_pkt.asSlice())?;

        let reply_full: [264]u8 = [0; 264];
        readExactFd(conn.fd, reply_full[0..4])?;
        if (reply_full[0] != 0x05) return ProxyAuthError.SocksProtocolError;

        let total_reply_len: usize = 4;
        const atyp = reply_full[3];
        if (atyp == 0x01) {
            readExactFd(conn.fd, reply_full[4..10])?;
            total_reply_len = 10;
        } else if (atyp == 0x04) {
            readExactFd(conn.fd, reply_full[4..22])?;
            total_reply_len = 22;
        } else if (atyp == 0x03) {
            readExactFd(conn.fd, reply_full[4..5])?;
            const dlen: usize = @intCast(reply_full[4]);
            readExactFd(conn.fd, reply_full[5 .. 5 + dlen + 2])?;
            total_reply_len = 5 + dlen + 2;
        } else {
            return ProxyAuthError.SocksProtocolError;
        }

        const reply = Socks5ClientCodec.parseConnectReply(reply_full[0..total_reply_len])?;
        if (!reply.succeeded()) return ProxyAuthError.TunnelRejected;

        return conn;
    }

    pub fn sendAll(*_, data: []const u8): void!ProxyAuthError {
        if (data.len == 0) return;
        proxyTcpSendAll(_.fd, data) catch e => return mapTcpError(e);
    }

    pub fn recv(*_, buf: []u8): usize!ProxyAuthError {
        if (buf.len == 0) return 0;
        if (_.pending_pos < _.pending_buf.len) {
            const avail = _.pending_buf.len - _.pending_pos;
            const take = if (avail < buf.len) avail else buf.len;
            @memcpy(buf[0..take], _.pending_buf.asSlice()[_.pending_pos .. _.pending_pos + take]);
            _.pending_pos += take;
            if (_.pending_pos >= _.pending_buf.len) {
                _.pending_buf.clearRetainingCapacity();
                _.pending_pos = 0;
            }
            return take;
        }
        return proxyTcpRecv(_.fd, buf) catch e => return mapTcpError(e);
    }

    pub fn close(*_) {
        if (_.fd >= 0) {
            proxyTcpClose(_.fd);
            _.fd = -1;
        }
        _.pending_buf.clearRetainingCapacity();
        _.pending_pos = 0;
    }

    ~init() {
        _.close();
        _.pending_buf.~init();
    }
}
