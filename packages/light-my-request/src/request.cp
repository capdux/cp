// light-my-request Request simulation, HeaderMap, MockSocket, and Node HTTP header aggregation (lib/request.js 1:1 port)
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { QueryParam, ParsedUrl, parseURL } from "./parse_url.cp";
import { RequestCookie, encodeCookiesHeader } from "./cookies.cp";
import { FormData, serializeFormData } from "./form_data.cp";

/// Header field names for which Node's `http.IncomingMessage` keeps only the first occurrence.
pub const SINGLE_VALUE_HEADERS: [18][]const u8 = [
    "age",
    "authorization",
    "content-length",
    "content-type",
    "etag",
    "expires",
    "from",
    "host",
    "if-modified-since",
    "if-unmodified-since",
    "last-modified",
    "location",
    "max-forwards",
    "proxy-authorization",
    "referer",
    "retry-after",
    "server",
    "user-agent",
];

/// Return true if `field` (lowercased) is a single-value HTTP header.
pub fn isSingleValueHeader(lower_field: []const u8): bool {
    for (h of SINGLE_VALUE_HEADERS) {
        if (std.mem.eql(u8, h, lower_field)) return true;
    }
    return false;
}

/// Allocate an ASCII-lowercased copy of `s`.
pub fn toLowerAsciiAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) {
        let ch = s[i];
        if (ch >= 'A' && ch <= 'Z') ch += 32;
        out[i] = ch;
    }
    return out;
}

/// Allocate an ASCII-uppercased copy of `s`.
pub fn toUpperAsciiAlloc(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    for (i of 0..s.len) {
        let ch = s[i];
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        out[i] = ch;
    }
    return out;
}

/// Aggregate multiple values for `field` matching Node's `http.IncomingMessage` rules (`joinHeaderValues`).
pub fn joinHeaderValues(alloc: std.mem.Allocator, lower_field: []const u8, values: []const []const u8): ![]u8 {
    if (values.len == 0) return try unsafe { alloc.dupe(u8, "") };
    if (isSingleValueHeader(lower_field)) {
        return try unsafe { alloc.dupe(u8, values[0]) };
    }
    const sep: []const u8 = if (std.mem.eql(u8, lower_field, "cookie")) "; " else ", ";
    let out = OwnedBytes.init(alloc);
    for (i of 0..values.len) {
        if (i > 0) try out.appendSlice(sep);
        try out.appendSlice(values[i]);
    }
    return try out.toOwnedSlice();
}

/// Single HTTP header key/value pair.
pub struct HeaderPair {
    pub name: []const u8,
    pub value: []const u8,

    pub static fn init(name: []const u8, value: []const u8): HeaderPair {
        return HeaderPair { name: name, value: value };
    }
}

/// Case-insensitive HTTP header container preserving multi-value headers (e.g. `set-cookie`).
pub struct HeaderMap {
    pub alloc: std.mem.Allocator,
    pub entries: std.ArrayListUnmanaged(HeaderPair),

    pub static fn init(alloc: std.mem.Allocator): HeaderMap {
        return HeaderMap {
            alloc: alloc,
            entries: std.ArrayListUnmanaged(HeaderPair).empty,
        };
    }

    pub fn deinit(*_) {
        for (e of _.entries.items) {
            unsafe { _.alloc.free(e.name); }
            unsafe { _.alloc.free(e.value); }
        }
        _.entries.deinit(_.alloc);
    }

    /// Replace all existing entries for `name` (case-insensitive) with a single `value`.
    pub fn set(*_, name: []const u8, value: []const u8): !void {
        const lower = try toLowerAsciiAlloc(_.alloc, name);
        errdefer { unsafe { _.alloc.free(lower); } }
        _.removeLower(lower);
        const val_dup = try unsafe { _.alloc.dupe(u8, value) };
        try _.entries.append(_.alloc, HeaderPair { name: lower, value: val_dup });
    }

    /// Append a value for `name` without removing previous values (e.g. `set-cookie` or duplicate headers).
    pub fn append(*_, name: []const u8, value: []const u8): !void {
        const lower = try toLowerAsciiAlloc(_.alloc, name);
        const val_dup = try unsafe { _.alloc.dupe(u8, value) };
        try _.entries.append(_.alloc, HeaderPair { name: lower, value: val_dup });
    }

    /// Append using Node HTTP incoming header aggregation rules.
    pub fn addIncoming(*_, name: []const u8, value: []const u8): !void {
        const lower = try toLowerAsciiAlloc(_.alloc, name);
        defer { unsafe { _.alloc.free(lower); } }

        if (std.mem.eql(u8, lower, "set-cookie")) {
            try _.append(lower, value);
            return;
        }
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, lower)) {
                if (isSingleValueHeader(lower)) {
                    return; // Discard duplicate
                }
                const sep: []const u8 = if (std.mem.eql(u8, lower, "cookie")) "; " else ", ";
                const combined = try std.fmt.allocPrint(_.alloc, "{s}{s}{s}", .{ _.entries.items[i].value, sep, value });
                unsafe { _.alloc.free(_.entries.items[i].value); }
                _.entries.items[i].value = combined;
                return;
            }
        }
        try _.append(lower, value);
    }

    fn removeLower(*_, lower: []const u8) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, lower)) {
                unsafe { _.alloc.free(_.entries.items[i].name); }
                unsafe { _.alloc.free(_.entries.items[i].value); }
                let * = _.entries.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn remove(*_, name: []const u8): !void {
        const lower = try toLowerAsciiAlloc(_.alloc, name);
        defer { unsafe { _.alloc.free(lower); } }
        _.removeLower(lower);
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (eqIgnoreCase(e.name, name)) return e.value;
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn getAll(alloc: std.mem.Allocator, name: []const u8): ![][]const u8 {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(alloc);
        for (e of _.entries.items) {
            if (eqIgnoreCase(e.name, name)) {
                try out.append(alloc, e.value);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !HeaderMap {
        let copy = HeaderMap.init(alloc);
        errdefer copy.deinit();
        for (e of _.entries.items) {
            try copy.append(e.name, e.value);
        }
        return copy;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

fn eqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

/// Fault-injection flags (`options.simulate`).
pub struct SimulateOptions {
    pub end: bool = true,
    pub split: bool = false,
    pub error_event: bool = false,
    pub close_event: bool = false,

    pub static fn defaults(): SimulateOptions {
        return SimulateOptions {};
    }
}

/// Mock socket exposed as `req.socket` (`MockSocket`).
pub struct MockSocket {
    pub remote_address: []const u8 = "127.0.0.1",
    pub destroyed: bool = false,
    pub encrypted: bool = false,

    pub static fn init(remote_address: []const u8): MockSocket {
        return MockSocket { remote_address: remote_address };
    }
}

/// Complete injection options passed to `inject(dispatch, options)` (`InjectOptions`).
pub struct InjectOptions {
    pub url: ([]const u8)? = null,
    pub path: ([]const u8)? = null,
    pub method: []const u8 = "GET",
    pub headers: []const HeaderPair = &.{},
    pub query_str: ([]const u8)? = null,
    pub query_params: []const QueryParam = &.{},
    pub cookies: []const RequestCookie = &.{},
    pub authority: ([]const u8)? = null,
    pub remote_address: []const u8 = "127.0.0.1",
    pub payload: ([]const u8)? = null,
    pub is_json_payload: bool = false,
    pub form_data: (*const FormData)? = null,
    pub simulate: SimulateOptions = SimulateOptions.defaults(),
    pub validate: bool = true,
    pub auto_start: bool = true,
    pub payload_as_stream: bool = false,
    pub aborted: bool = false,

    pub static fn fromUrl(url: []const u8): InjectOptions {
        return InjectOptions { url: url };
    }
}

/// Simulated HTTP `IncomingMessage` passed to the dispatch function (`Request`).
pub struct InjectRequest {
    pub alloc: std.mem.Allocator,
    pub method: []u8,
    pub url: []u8,
    pub pathname: []u8,
    pub http_version: []const u8,
    pub headers: HeaderMap,
    pub raw_headers: std.ArrayListUnmanaged([]u8),
    pub socket: MockSocket,
    pub payload: []u8,
    pub read_pos: usize,
    pub complete: bool,
    pub aborted: bool,
    pub destroyed: bool,
    pub simulate: SimulateOptions,
    pub payload_as_stream: bool,
    pub is_light_my_request: bool,

    pub static fn build(alloc: std.mem.Allocator, opts: InjectOptions): !InjectRequest {
        const target_url = opts.url orelse (opts.path orelse "/");
        let parsed = try parseURL(alloc, target_url, opts.query_str, opts.query_params);
        defer parsed.deinit();

        const full_path = try parsed.pathWithQuery(alloc);
        errdefer { unsafe { alloc.free(full_path); } }
        const path_only = try unsafe { alloc.dupe(u8, parsed.pathname) };
        errdefer { unsafe { alloc.free(path_only); } }
        const method_upper = try toUpperAsciiAlloc(alloc, if (opts.method.len > 0) opts.method else "GET");
        errdefer { unsafe { alloc.free(method_upper); } }

        let hdrs = HeaderMap.init(alloc);
        errdefer hdrs.deinit();
        let raw_hdrs = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (rh of raw_hdrs.items) unsafe { alloc.free(rh); }
            raw_hdrs.deinit();
        }

        // Copy caller headers
        for (hp of opts.headers) {
            try hdrs.addIncoming(hp.name, hp.value);
            try raw_hdrs.push(try unsafe { alloc.dupe(u8, hp.name) });
            try raw_hdrs.push(try unsafe { alloc.dupe(u8, hp.value) });
        }

        // Default user-agent & host
        if (!hdrs.has("user-agent")) {
            try hdrs.set("user-agent", "lightMyRequest");
        }
        if (!hdrs.has("host")) {
            const host_val = if (opts.authority != null) try unsafe { alloc.dupe(u8, opts.authority.?) } else try parsed.hostHeader(alloc);
            defer { unsafe { alloc.free(host_val); } }
            try hdrs.set("host", host_val);
        }

        // Encode matching RFC 6265 cookies into Cookie header
        if (opts.cookies.len > 0) {
            const cookie_hdr = try encodeCookiesHeader(alloc, opts.cookies, parsed.pathname);
            defer { unsafe { alloc.free(cookie_hdr); } }
            if (cookie_hdr.len > 0) {
                try hdrs.addIncoming("cookie", cookie_hdr);
            }
        }

        // Serialize payload (FormData or raw bytes/string/JSON)
        let body_bytes: []u8 = undefined;
        if (fd := opts.form_data) {
            let ser = try serializeFormData(alloc, fd, 0x1a2b3c4d);
            defer ser.deinit();
            body_bytes = try unsafe { alloc.dupe(u8, ser.body) };
            if (!hdrs.has("content-type")) {
                try hdrs.set("content-type", ser.content_type);
            }
        } else if (pl := opts.payload) {
            body_bytes = try unsafe { alloc.dupe(u8, pl) };
            if (opts.is_json_payload && !hdrs.has("content-type")) {
                try hdrs.set("content-type", "application/json");
            }
        } else {
            body_bytes = try unsafe { alloc.dupe(u8, "") };
        }
        errdefer { unsafe { alloc.free(body_bytes); } }

        if (body_bytes.len > 0 && !hdrs.has("content-length") && !hdrs.has("transfer-encoding")) {
            const cl_str = try std.fmt.allocPrint(alloc, "{d}", .{body_bytes.len});
            defer { unsafe { alloc.free(cl_str); } }
            try hdrs.set("content-length", cl_str);
        }

        let sock = MockSocket.init(opts.remote_address);
        sock.encrypted = std.mem.eql(u8, parsed.protocol, "https:");

        return InjectRequest {
            alloc: alloc,
            method: method_upper,
            url: full_path,
            pathname: path_only,
            http_version: "1.1",
            headers: hdrs,
            raw_headers: raw_hdrs,
            socket: sock,
            payload: body_bytes,
            read_pos: 0,
            complete: false,
            aborted: opts.aborted,
            destroyed: opts.aborted,
            simulate: opts.simulate,
            payload_as_stream: opts.payload_as_stream,
            is_light_my_request: true,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.method); }
        unsafe { _.alloc.free(_.url); }
        unsafe { _.alloc.free(_.pathname); }
        _.headers.deinit();
        for (rh of _.raw_headers.items) unsafe { _.alloc.free(rh); }
        _.raw_headers.deinit(_.alloc);
        unsafe { _.alloc.free(_.payload); }
    }

    /// Read next chunk of up to `max_bytes` from request body (simulating Readable stream).
    pub fn readChunk(*_, max_bytes: usize): ([]const u8)? {
        if (_.read_pos >= _.payload.len) {
            _.complete = true;
            return null;
        }
        const remaining = _.payload.len - _.read_pos;
        const step = if (_.simulate.split && remaining > 1) (remaining / 2) else @min(remaining, max_bytes);
        const start = _.read_pos;
        _.read_pos += step;
        if (_.read_pos >= _.payload.len) {
            _.complete = true;
        }
        return _.payload[start.._.read_pos];
    }

    /// Read entire remaining request body as a slice.
    pub fn readAll(*_): []const u8 {
        const start = _.read_pos;
        _.read_pos = _.payload.len;
        _.complete = true;
        return _.payload[start.._.payload.len];
    }

    pub fn destroy(*_) {
        _.destroyed = true;
        _.socket.destroyed = true;
    }
}
