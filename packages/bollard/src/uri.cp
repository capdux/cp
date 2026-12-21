// URI construction, path escaping, and dot-segment rejection for Docker Engine API requests.
// Mirrors `crates.io/bollard@0.22.0/src/uri.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Hex } from "cap:encoding";
import { BollardError, BollardErrorKind } from "./errors.cp";

/// Transport scheme kind for a Docker client connection.
pub enum ClientTypeKind: u8 {
    Unix,
    Http,
    SSL,
    NamedPipe,
    Ssh,
    Custom,
}

/// Client transport descriptor.
pub struct ClientType {
    pub kind: ClientTypeKind,
    pub custom_scheme: []const u8 = "",

    pub static fn unix(): ClientType {
        return ClientType { kind: ClientTypeKind.Unix };
    }

    pub static fn http(): ClientType {
        return ClientType { kind: ClientTypeKind.Http };
    }

    pub static fn ssl(): ClientType {
        return ClientType { kind: ClientTypeKind.SSL };
    }

    pub static fn namedPipe(): ClientType {
        return ClientType { kind: ClientTypeKind.NamedPipe };
    }

    pub static fn ssh(): ClientType {
        return ClientType { kind: ClientTypeKind.Ssh };
    }

    pub static fn custom(custom_scheme_str: []const u8): ClientType {
        return ClientType { kind: ClientTypeKind.Custom, custom_scheme: custom_scheme_str };
    }

    pub fn scheme(): []const u8 {
        if (_.kind == ClientTypeKind.Http) return "http";
        if (_.kind == ClientTypeKind.SSL) return "https";
        if (_.kind == ClientTypeKind.Unix) return "unix";
        if (_.kind == ClientTypeKind.NamedPipe) return "net.pipe";
        if (_.kind == ClientTypeKind.Ssh) return "ssh";
        return _.custom_scheme;
    }
}

/// Advisory Docker Engine API version (`v{major}.{minor}`).
pub struct ClientVersion {
    pub major_version: usize,
    pub minor_version: usize,

    pub static fn init(major: usize, minor: usize): ClientVersion {
        return ClientVersion {
            major_version: major,
            minor_version: minor,
        };
    }

    /// Parse a version string such as `"1.47"` or `"1.57"`.
    pub static fn parse(s: []const u8): ClientVersion? {
        const dot_idx = std.mem.indexOfScalar(u8, s, '.') orelse return null;
        if (dot_idx == 0 || dot_idx + 1 >= s.len) return null;
        const rest = s[dot_idx + 1 ..];
        if (std.mem.indexOfScalar(u8, rest, '.') != null) return null;
        const maj = std.fmt.parseInt(usize, s[0..dot_idx], 10) catch return null;
        const min = std.fmt.parseInt(usize, rest, 10) catch return null;
        return ClientVersion { major_version: maj, minor_version: min };
    }

    pub fn eql(other: ClientVersion): bool {
        return _.major_version == other.major_version && _.minor_version == other.minor_version;
    }

    pub fn isLessThan(other: ClientVersion): bool {
        if (_.major_version != other.major_version) {
            return _.major_version < other.major_version;
        }
        return _.minor_version < other.minor_version;
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d}.{d}", .{ _.major_version, _.minor_version });
    }
}

/// Returns true if byte `b` is kept unescaped in a Docker API path segment
/// (RFC 3986 unreserved characters `A-Z a-z 0-9 - . _ ~` plus `:` and `@`).
pub fn isPathSegmentUnescaped(b: u8): bool {
    if ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9')) {
        return true;
    }
    return b == '-' || b == '.' || b == '_' || b == '~' || b == ':' || b == '@';
}

/// Returns true if byte `b` is kept unescaped in an image or plugin reference (`PATH_SEGMENT` plus `/`).
pub fn isReferenceUnescaped(b: u8): bool {
    return b == '/' || isPathSegmentUnescaped(b);
}

/// Returns true if byte `b` is kept unescaped in a `application/x-www-form-urlencoded` query component.
pub fn isQueryUnescaped(b: u8): bool {
    if ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z') || (b >= '0' && b <= '9')) {
        return true;
    }
    return b == '-' || b == '.' || b == '_' || b == '~';
}

fn appendPercentEncoded(alloc: std.mem.Allocator, out: *std.ArrayList(u8), b: u8): !void {
    const hex = "0123456789ABCDEF";
    try out.append(alloc, '%');
    try out.append(alloc, hex[(b >> 4) & 0x0F]);
    try out.append(alloc, hex[b & 0x0F]);
}

/// Escapes an identifier (container, network, volume, ...) for use as a single request path segment,
/// so that it cannot introduce `/`, `?`, `#`, or `%` into the request path.
pub fn escapeSegmentAlloc(alloc: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (isPathSegmentUnescaped(b)) {
            try out.append(alloc, b);
        } else {
            try appendPercentEncoded(alloc, &out, b);
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Escapes an image or plugin reference for use in a request path. `/` is preserved
/// since the daemon routes these as `{name:.*}`; `.` and `..` segments are rejected by `Uri.parse`.
pub fn escapeReferenceAlloc(alloc: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (isReferenceUnescaped(b)) {
            try out.append(alloc, b);
        } else {
            try appendPercentEncoded(alloc, &out, b);
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Percent-encode a query key or value (`application/x-www-form-urlencoded` style).
pub fn encodeQueryComponentAlloc(alloc: std.mem.Allocator, value: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < value.len) {
        const b = value[i];
        if (isQueryUnescaped(b)) {
            try out.append(alloc, b);
        } else if (b == ' ') {
            try out.append(alloc, '+');
        } else {
            try appendPercentEncoded(alloc, &out, b);
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// Percent-decode a slice into a newly allocated buffer.
pub fn percentDecodeAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            const hi = Hex.nibbleValue(input[i + 1]);
            const lo = Hex.nibbleValue(input[i + 2]);
            if (hi != 0xFF && lo != 0xFF) {
                try out.appendByte((hi << 4) | lo);
                i += 3;
                continue;
            }
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Rejects paths containing `.` or `..` segments once percent-decoded, as both URL parsers
/// and the Docker daemon would resolve them and let an identifier escape its position in the path.
pub fn checkDotSegments(alloc: std.mem.Allocator, path: []const u8): !BollardError {
    const decoded = try percentDecodeAlloc(alloc, path);
    defer { unsafe { alloc.free(decoded); } }
    let iter = std.mem.splitScalar(u8, decoded, '/');
    while (seg := iter.next()) {
        if (std.mem.eql(u8, seg, ".") || std.mem.eql(u8, seg, "..")) {
            return BollardError.invalidRequestPath(path);
        }
    }
    return BollardError.ok();
}

/// Percent-encode path characters that cannot appear raw in a URI path (` `, `?`, `#`, etc.).
fn encodePathCharsAlloc(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < path.len) {
        const b = path[i];
        if (b == ' ' || b == '?' || b == '#' || b == '"' || b == '<' || b == '>' || b == '`' || b == '{' || b == '}' || b <= 0x1F || b >= 0x7F) {
            try appendPercentEncoded(alloc, &out, b);
        } else {
            try out.append(alloc, b);
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

/// A key-value query parameter pair.
pub struct QueryParam {
    pub key: []const u8,
    pub value: []const u8,
}

/// Builder for `application/x-www-form-urlencoded` query strings.
pub struct QueryBuilder {
    pub buf: std.ArrayList(u8),
    pub count: usize,

    pub static fn init(): QueryBuilder {
        return QueryBuilder {
            buf: std.ArrayList(u8).empty,
            count: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf.deinit(alloc);
    }

    pub fn add(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.count > 0) {
            try _.buf.append(alloc, '&');
        }
        const ek = try encodeQueryComponentAlloc(alloc, key);
        defer { unsafe { alloc.free(ek); } }
        const ev = try encodeQueryComponentAlloc(alloc, value);
        defer { unsafe { alloc.free(ev); } }
        try _.buf.appendSlice(alloc, ek);
        try _.buf.append(alloc, '=');
        try _.buf.appendSlice(alloc, ev);
        _.count += 1;
    }

    pub fn addBool(*_, alloc: std.mem.Allocator, key: []const u8, value: bool): !void {
        try _.add(alloc, key, if (value) "true" else "false");
    }

    pub fn addInt(*_, alloc: std.mem.Allocator, key: []const u8, value: i64): !void {
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{ value }) catch return;
        try _.add(alloc, key, s);
    }

    pub fn addUsize(*_, alloc: std.mem.Allocator, key: []const u8, value: usize): !void {
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&tmp, "{d}", .{ value }) catch return;
        try _.add(alloc, key, s);
    }

    pub fn toOwnedSlice(*_, alloc: std.mem.Allocator): ![]u8 {
        return _.buf.toOwnedSlice(alloc);
    }
}

/// Result of parsing a Docker Engine API URI.
pub struct UriParseResult {
    pub ok: bool,
    pub uri: Uri,
    pub err: BollardError,
}

/// Constructed Docker Engine API URI with scheme, authority, versioned path, and optional query.
pub struct Uri {
    pub encoded: []u8,
    pub path_start: usize,
    pub query_start: usize?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.encoded.len > 0) {
            unsafe { alloc.free(_.encoded); }
            _.encoded = [];
        }
    }

    pub fn asStr(): []const u8 {
        return _.encoded;
    }

    pub fn path(): []const u8 {
        if (q := _.query_start) {
            return _.encoded[_.path_start .. q - 1];
        }
        return _.encoded[_.path_start ..];
    }

    pub fn pathAndQuery(): []const u8 {
        return _.encoded[_.path_start ..];
    }

    pub fn query(): ([]const u8)? {
        if (q := _.query_start) {
            return _.encoded[q ..];
        }
        return null;
    }

    /// Encode the socket host according to transport type (hex-encoding unix socket / named pipe paths).
    pub static fn socketHostAlloc(alloc: std.mem.Allocator, socket: []const u8, client_type: ClientType): ![]u8 {
        if (client_type.kind == ClientTypeKind.Unix || client_type.kind == ClientTypeKind.NamedPipe) {
            const out = try unsafe { alloc.alloc(u8, Hex.encodedLen(socket.len)) };
            const written = Hex.encodeLower(socket, out);
            return out[0..written];
        }
        return unsafe { alloc.dupe(u8, socket) };
    }

    /// Build a complete Docker API URI with optional `/v{major}.{minor}` prefix and query string.
    pub static fn parse(
        alloc: std.mem.Allocator,
        socket: []const u8,
        client_type: ClientType,
        req_path: []const u8,
        query_str: ([]const u8)?,
        client_version: ClientVersion?,
    ): !UriParseResult {
        const dot_err = try checkDotSegments(alloc, req_path);
        if (dot_err.isErr()) {
            return UriParseResult {
                ok: false,
                uri: Uri { encoded: [], path_start: 0, query_start: null },
                err: dot_err,
            };
        }

        const scheme = client_type.scheme();
        const host = try Uri.socketHostAlloc(alloc, socket, client_type);
        defer { unsafe { alloc.free(host); } }

        const safe_path = try encodePathCharsAlloc(alloc, req_path);
        defer { unsafe { alloc.free(safe_path); } }

        let buf = OwnedBytes.init(alloc);

        try buf.appendSlice(scheme);
        try buf.appendSlice("://");
        try buf.appendSlice(host);

        const path_start = buf.items.len;
        if (ver := client_version) {
            let vbuf: [48]u8 = undefined;
            const vprefix = std.fmt.bufPrint(&vbuf, "/v{d}.{d}", .{ ver.major_version, ver.minor_version }) catch "/v1.57";
            try buf.appendSlice(vprefix);
        }
        if (safe_path.len == 0 || safe_path[0] != '/') {
            try buf.appendByte('/');
        }
        try buf.appendSlice(safe_path);

        let query_start: usize? = null;
        if (q := query_str) {
            if (q.len > 0) {
                try buf.appendByte('?');
                query_start = buf.items.len;
                try buf.appendSlice(q);
            }
        }

        return UriParseResult {
            ok: true,
            uri: Uri {
                encoded: try buf.toOwnedSlice(),
                path_start: path_start,
                query_start: query_start,
            },
            err: BollardError.ok(),
        };
    }
}
