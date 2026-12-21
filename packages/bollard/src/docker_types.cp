// Core Docker client types, constants, HTTP request/response structures, and TLS/transport descriptors.
// Mirrors types & constants in `crates.io/bollard@0.22.0/src/docker.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

const builtin = @import("builtin");
import { Method } from "cap:http";
import { BollardError } from "./errors.cp";
import { ClientType, ClientTypeKind, ClientVersion } from "./uri.cp";
import { SshOptions } from "./ssh.cp";

/// Default Unix socket address for Docker Engine.
pub const DEFAULT_SOCKET: []const u8 = "unix:///var/run/docker.sock";

/// Default Windows named pipe address for Docker Engine.
pub const DEFAULT_NAMED_PIPE: []const u8 = "npipe:////./pipe/docker_engine";

/// Default TCP HTTP address for Docker Engine.
pub const DEFAULT_TCP_ADDRESS: []const u8 = "tcp://localhost:2375";

/// Default SSH address for Docker Engine.
pub const DEFAULT_SSH_ADDRESS: []const u8 = "ssh://localhost";

/// Default rootless Podman socket path template (`{UID}` replaced at runtime).
pub const DEFAULT_PODMAN_SOCKET_TEMPLATE: []const u8 = "/run/user/{UID}/podman/podman.sock";

/// Default rootful Podman system socket address.
pub const DEFAULT_PODMAN_SYSTEM_SOCKET: []const u8 = "unix:///run/podman/podman.sock";

/// Platform-specific default `DOCKER_HOST` address.
pub const DEFAULT_DOCKER_HOST: []const u8 = if (builtin.os.tag == .windows) DEFAULT_NAMED_PIPE else DEFAULT_SOCKET;

/// Default timeout for all Docker API requests in seconds (2 minutes).
pub const DEFAULT_TIMEOUT_SECS: u64 = 120;

/// Default Docker Engine API version (`1.57`).
pub const API_DEFAULT_VERSION: ClientVersion = ClientVersion {
    major_version: 1,
    minor_version: 57,
};

/// Transport mechanism used to communicate with the Docker daemon.
pub enum TransportKind: u8 {
    Http,
    Https,
    Unix,
    NamedPipe,
    Ssh,
    Mock,
    Custom,

    pub fn displayName(): []const u8 {
        if (_ == TransportKind.Http) return "HTTP";
        if (_ == TransportKind.Https) return "HTTPS(tls)";
        if (_ == TransportKind.Unix) return "Unix";
        if (_ == TransportKind.NamedPipe) return "NamedPipe";
        if (_ == TransportKind.Ssh) return "SSH";
        if (_ == TransportKind.Mock) return "Mock";
        return "Custom";
    }
}

/// TLS certificate paths for mutual-TLS (`https://`) connections to Docker.
pub struct TlsConfig {
    pub ssl_key: []const u8,
    pub ssl_cert: []const u8,
    pub ssl_ca: []const u8,

    pub static fn init(ssl_key: []const u8, ssl_cert: []const u8, ssl_ca: []const u8): TlsConfig {
        return TlsConfig {
            ssl_key: ssl_key,
            ssl_cert: ssl_cert,
            ssl_ca: ssl_ca,
        };
    }

    /// Validate that all three PEM files exist and are non-empty on disk.
    pub fn validateFiles(): BollardError {
        if (!fileExists(_.ssl_key)) return BollardError.certPath(_.ssl_key);
        if (!fileExists(_.ssl_cert)) return BollardError.certPath(_.ssl_cert);
        if (!fileExists(_.ssl_ca)) return BollardError.certPath(_.ssl_ca);
        return BollardError.ok();
    }
}

fn fileExists(path: []const u8): bool {
    if (path.len == 0) return false;
    std.fs.cwd().access(path, .{}) catch return false;
    return true;
}

/// An HTTP header name-value pair.
pub struct HttpHeader {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.name = [];
        _.value = [];
    }
}

/// Request body representation: full buffered bytes or chunked stream marker.
pub enum BodyKind: u8 {
    Empty,
    Full,
    Stream,
}

/// Request body payload for Docker API calls (`BodyType` equivalent).
pub struct BodyType {
    pub kind: BodyKind,
    pub bytes: []u8,
    pub owned: bool,

    pub static fn empty(): BodyType {
        return BodyType {
            kind: BodyKind.Empty,
            bytes: [],
            owned: false,
        };
    }

    pub static fn full(alloc: std.mem.Allocator, data: []const u8): !BodyType {
        if (data.len == 0) return BodyType.empty();
        return BodyType {
            kind: BodyKind.Full,
            bytes: try unsafe { alloc.dupe(u8, data) },
            owned: true,
        };
    }

    pub static fn fullOwned(data: []u8): BodyType {
        return BodyType {
            kind: if (data.len == 0) BodyKind.Empty else BodyKind.Full,
            bytes: data,
            owned: true,
        };
    }

    pub static fn stream(alloc: std.mem.Allocator, data: []const u8): !BodyType {
        return BodyType {
            kind: BodyKind.Stream,
            bytes: try unsafe { alloc.dupe(u8, data) },
            owned: true,
        };
    }

    pub fn len(): usize {
        return _.bytes.len;
    }

    pub fn asSlice(): []const u8 {
        return _.bytes;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.bytes.len > 0) {
            unsafe { alloc.free(_.bytes); }
        }
        _.bytes = [];
        _.owned = false;
        _.kind = BodyKind.Empty;
    }
}

/// Convenience constructors matching upstream `body_full` and `body_stream`.
pub fn bodyFull(alloc: std.mem.Allocator, data: []const u8): !BodyType {
    return BodyType.full(alloc, data);
}

pub fn bodyStream(alloc: std.mem.Allocator, data: []const u8): !BodyType {
    return BodyType.stream(alloc, data);
}

/// Complete HTTP request ready for dispatch over Unix socket, TCP, TLS, SSH, or CustomTransport.
pub struct BollardRequest {
    pub method: Method,
    pub uri: []u8,
    pub path_and_query: []u8,
    pub headers: std.ArrayList(HttpHeader),
    pub body: BodyType,

    pub static fn init(alloc: std.mem.Allocator, method: Method, uri: []const u8, path_and_query: []const u8): !BollardRequest {
        return BollardRequest {
            method: method,
            uri: try unsafe { alloc.dupe(u8, uri) },
            path_and_query: try unsafe { alloc.dupe(u8, path_and_query) },
            headers: std.ArrayList(HttpHeader).empty,
            body: BodyType.empty(),
        };
    }

    pub fn setHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            if (std.ascii.eqlIgnoreCase(_.headers.items[i].name, name)) {
                unsafe { alloc.free(_.headers.items[i].value); }
                _.headers.items[i].value = try unsafe { alloc.dupe(u8, value) };
                return;
            }
            i += 1;
        }
        try _.headers.append(alloc, HttpHeader {
            name: try unsafe { alloc.dupe(u8, name) },
            value: try unsafe { alloc.dupe(u8, value) },
        });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            if (std.ascii.eqlIgnoreCase(_.headers.items[i].name, name)) {
                return _.headers.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn methodStr(): []const u8 {
        if (_.method == Method.GET) return "GET";
        if (_.method == Method.POST) return "POST";
        if (_.method == Method.PUT) return "PUT";
        if (_.method == Method.DELETE) return "DELETE";
        if (_.method == Method.HEAD) return "HEAD";
        if (_.method == Method.PATCH) return "PATCH";
        if (_.method == Method.OPTIONS) return "OPTIONS";
        return "GET";
    }

    /// Serialize this request into an HTTP/1.1 wire message buffer.
    pub fn toHttp1WireAlloc(alloc: std.mem.Allocator, host_header: []const u8): ![]u8 {
        let out = OwnedBytes.init(alloc);

        try out.appendSlice(_.methodStr());
        try out.appendByte(' ');
        try out.appendSlice(_.path_and_query);
        try out.appendSlice(" HTTP/1.1\r\n");

        if (_.getHeader("Host") == null) {
            try out.appendSlice("Host: ");
            try out.appendSlice(host_header);
            try out.appendSlice("\r\n");
        }

        let i: usize = 0;
        while (i < _.headers.items.len) {
            try out.appendSlice(_.headers.items[i].name);
            try out.appendSlice(": ");
            try out.appendSlice(_.headers.items[i].value);
            try out.appendSlice("\r\n");
            i += 1;
        }

        if (_.body.len() > 0 && _.getHeader("Content-Length") == null) {
            let clbuf: [32]u8 = undefined;
            const cls = std.fmt.bufPrint(&clbuf, "Content-Length: {d}\r\n", .{ _.body.len() }) catch "";
            try out.appendSlice(cls);
        }

        try out.appendSlice("\r\n");
        if (_.body.len() > 0) {
            try out.appendSlice(_.body.asSlice());
        }
        return out.toOwnedSlice();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.uri.len > 0) unsafe { alloc.free(_.uri); }
        if (_.path_and_query.len > 0) unsafe { alloc.free(_.path_and_query); }
        let i: usize = 0;
        while (i < _.headers.items.len) {
            _.headers.items[i].deinit(alloc);
            i += 1;
        }
        _.headers.deinit(alloc);
        _.body.deinit(alloc);
        _.uri = [];
        _.path_and_query = [];
    }
}

/// Complete HTTP response received from the Docker daemon.
pub struct BollardResponse {
    pub status_code: u16,
    pub headers: std.ArrayList(HttpHeader),
    pub body: []u8,

    pub static fn init(alloc: std.mem.Allocator, status_code: u16, body: []const u8): !BollardResponse {
        return BollardResponse {
            status_code: status_code,
            headers: std.ArrayList(HttpHeader).empty,
            body: try unsafe { alloc.dupe(u8, body) },
        };
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            if (std.ascii.eqlIgnoreCase(_.headers.items[i].name, name)) {
                return _.headers.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    pub fn isSuccess(): bool {
        return _.status_code >= 200 && _.status_code < 300;
    }

    pub fn isInformational(): bool {
        return _.status_code >= 100 && _.status_code < 200;
    }

    /// Parse a raw HTTP/1.1 response wire buffer (handling both Content-Length and chunked transfer encoding).
    pub static fn parseHttp1Wire(alloc: std.mem.Allocator, raw: []const u8): !BollardResponse? {
        const hdr_end = std.mem.indexOf(u8, raw, "\r\n\r\n") orelse return null;
        const hdr_block = raw[0..hdr_end];
        const body_raw = raw[hdr_end + 4 ..];

        let lines = std.mem.splitSequence(u8, hdr_block, "\r\n");
        const status_line = lines.next() orelse return null;
        const sp1 = std.mem.indexOfScalar(u8, status_line, ' ') orelse return null;
        const rest = status_line[sp1 + 1 ..];
        const sp2 = std.mem.indexOfScalar(u8, rest, ' ') orelse rest.len;
        const status_code = std.fmt.parseInt(u16, rest[0..sp2], 10) catch return null;

        let headers = ManagedVec<HttpHeader>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < headers.items.len) {
                headers.items[i].deinit(alloc);
                i += 1;
            }
            headers.deinit();
        }

        let is_chunked = false;
        while (line := lines.next()) {
            if (line.len == 0) continue;
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                const name = std.mem.trim(u8, line[0..colon], " \t");
                const val = std.mem.trim(u8, line[colon + 1 ..], " \t");
                if (std.ascii.eqlIgnoreCase(name, "Transfer-Encoding") &&
                    std.mem.indexOf(u8, val, "chunked") != null)
                {
                    is_chunked = true;
                }
                try headers.push(HttpHeader {
                    name: try unsafe { alloc.dupe(u8, name) },
                    value: try unsafe { alloc.dupe(u8, val) },
                });
            }
        }

        const decoded_body = if (is_chunked)
            try decodeChunkedBodyAlloc(alloc, body_raw)
        else
            try unsafe { alloc.dupe(u8, body_raw) };

        return BollardResponse {
            status_code: status_code,
            headers: headers,
            body: decoded_body,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            _.headers.items[i].deinit(alloc);
            i += 1;
        }
        _.headers.deinit(alloc);
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        _.body = [];
    }
}

/// Decode HTTP/1.1 `Transfer-Encoding: chunked` body payload.
pub fn decodeChunkedBodyAlloc(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let pos: usize = 0;
    while (pos < raw.len) {
        const crlf = std.mem.indexOfPos(u8, raw, pos, "\r\n") orelse break;
        const size_line = std.mem.trim(u8, raw[pos..crlf], " \t");
        const semi = std.mem.indexOfScalar(u8, size_line, ';') orelse size_line.len;
        const chunk_len = std.fmt.parseInt(usize, size_line[0..semi], 16) catch break;
        pos = crlf + 2;
        if (chunk_len == 0) break;
        if (pos + chunk_len > raw.len) {
            try out.appendSlice(raw[pos..]);
            break;
        }
        try out.appendSlice(raw[pos .. pos + chunk_len]);
        pos += chunk_len;
        if (pos + 2 <= raw.len && raw[pos] == '\r' && raw[pos + 1] == '\n') {
            pos += 2;
        }
    }
    return out.toOwnedSlice();
}

/// Standard Docker daemon error response body (`{"message": "..."}`).
pub struct DockerErrorMessage {
    pub message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) {
            unsafe { alloc.free(_.message); }
            _.message = [];
        }
    }
}

/// Result wrapper for operations that return a `BollardRequest` or `BollardError`.
pub struct BuildRequestResult {
    pub ok: bool,
    pub request: BollardRequest,
    pub err: BollardError,
}

/// Result wrapper for Docker client connection constructors.
pub struct ConnectResult {
    pub ok: bool,
    pub err: BollardError,
}

/// Generic key-value map entry used in filters, labels, env vars, and annotations.
pub struct StringPair {
    pub key: []const u8,
    pub value: []const u8,
}

/// Generic filter entry mapping a filter key to a list of accepted values.
pub struct FilterEntry {
    pub key: []const u8,
    pub values: []const []const u8,
}

/// Serialize a slice of `FilterEntry` items into Docker's JSON-encoded `filters` query parameter value.
/// Example: `{"status":["running"],"label":["env=prod"]}`.
pub fn serializeFiltersJsonAlloc(alloc: std.mem.Allocator, filters: []const FilterEntry): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '{');
    let i: usize = 0;
    while (i < filters.len) {
        if (i > 0) try out.append(alloc, ',');
        try appendEscapedStr(alloc, &out, filters[i].key);
        try out.appendSlice(alloc, ":[");
        let j: usize = 0;
        while (j < filters[i].values.len) {
            if (j > 0) try out.append(alloc, ',');
            try appendEscapedStr(alloc, &out, filters[i].values[j]);
            j += 1;
        }
        try out.append(alloc, ']');
        i += 1;
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Serialize a slice of `StringPair` items into a compact JSON object `{"k":"v",...}`.
pub fn serializeStringMapJsonAlloc(alloc: std.mem.Allocator, pairs: []const StringPair): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '{');
    let i: usize = 0;
    while (i < pairs.len) {
        if (i > 0) try out.append(alloc, ',');
        try appendEscapedStr(alloc, &out, pairs[i].key);
        try out.append(alloc, ':');
        try appendEscapedStr(alloc, &out, pairs[i].value);
        i += 1;
    }
    try out.append(alloc, '}');
    return out.toOwnedSlice(alloc);
}

/// Serialize a slice of strings into a compact JSON array `["a","b"]`.
pub fn serializeStringArrayJsonAlloc(alloc: std.mem.Allocator, items: []const []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '[');
    let i: usize = 0;
    while (i < items.len) {
        if (i > 0) try out.append(alloc, ',');
        try appendEscapedStr(alloc, &out, items[i]);
        i += 1;
    }
    try out.append(alloc, ']');
    return out.toOwnedSlice(alloc);
}

fn appendEscapedStr(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            try out.appendSlice(alloc, "\\\"");
        } else if (c == '\\') {
            try out.appendSlice(alloc, "\\\\");
        } else if (c == '\n') {
            try out.appendSlice(alloc, "\\n");
        } else if (c == '\r') {
            try out.appendSlice(alloc, "\\r");
        } else if (c == '\t') {
            try out.appendSlice(alloc, "\\t");
        } else {
            try out.append(alloc, c);
        }
        i += 1;
    }
    try out.append(alloc, '"');
}
