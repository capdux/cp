const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import {
    StorageError,
    StorageMeta,
    TransactionOptions,
    freeKeyList,
    normalizeKey,
    normalizeBaseKey,
    hasDotSegment,
    stringifyValue,
} from "./utils.cp";
import { Storage } from "./storage.cp";

// ============================================================================
// HTTP Storage Server Handler (matching unstorage/dist/server.mjs)
// ============================================================================

pub enum RequestType {
    read,
    write,
}

pub struct HttpHeader {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.name);
        allocator.free(_.value);
    }
}

pub struct StorageRequest {
    pub method: []const u8,
    pub url: []const u8,
    pub headers: []const HttpHeader = &.{},
    pub body: []const u8 = "",

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers) {
            if (asciiCaseEq(h.name, name)) return h.value;
        }
        return null;
    }
}

pub struct StorageResponse {
    pub status: u16,
    pub status_text: []u8,
    pub body: []u8,
    pub headers: std.ArrayList(HttpHeader) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.status_text);
        allocator.free(_.body);
        for (i of 0.._.headers.items.len) {
            _.headers.items[i].deinit(allocator);
        }
        _.headers.deinit(allocator);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (asciiCaseEq(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn setHeader(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        for (i of 0.._.headers.items.len) {
            if (asciiCaseEq(_.headers.items[i].name, name)) {
                allocator.free(_.headers.items[i].value);
                _.headers.items[i].value = try allocator.dupe(u8, value);
                return;
            }
        }
        const n = try allocator.dupe(u8, name);
        errdefer allocator.free(n);
        const v = try allocator.dupe(u8, value);
        errdefer allocator.free(v);
        try _.headers.append(allocator, HttpHeader{ name: n, value: v });
    }
}

pub struct AuthorizeContext {
    pub req_type: RequestType,
    pub key: []const u8,
    pub method: []const u8,
    pub url: []const u8,
}

pub type AuthorizeCallback = fn (AuthorizeContext) !void;
pub type ResolvePathCallback = fn (std.mem.Allocator, StorageRequest) ![]u8;

pub struct StorageServerOptions {
    pub authorize: AuthorizeCallback? = null,
    pub resolve_path: ResolvePathCallback? = null,
}

pub struct HttpError {
    pub status: u16,
    pub status_text: []const u8,
    pub message: []const u8,
}

fn asciiCaseEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (std.ascii.toLower(a[i]) != std.ascii.toLower(b[i])) return false;
    }
    return true;
}

pub fn methodToRequestType(method: []const u8): RequestType? {
    if (strEq(method, "GET") || strEq(method, "HEAD")) return .read;
    if (strEq(method, "PUT") || strEq(method, "DELETE")) return .write;
    return null;
}

pub fn sanitizeStatus(status: u16): u16 {
    if (status >= 100 && status <= 599) return status;
    return 500;
}

pub fn sanitizeStatusText(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    for (ch of text) {
        if (ch >= 0x20 && ch <= 0x7E) {
            try out.append(allocator, ch);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn requestPath(url: []const u8): []const u8 {
    let start: usize = 0;
    if (scheme_idx := std.mem.indexOf(u8, url, "://")) {
        const after_scheme = scheme_idx + 3;
        if (slash_idx := std.mem.indexOfScalarPos(u8, url, after_scheme, '/')) {
            start = slash_idx;
        } else {
            return "/";
        }
    }
    const rest = url[start..];
    if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
        return rest[0..q_idx];
    }
    return rest;
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

pub fn decodePath(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    if (std.mem.indexOfScalar(u8, raw_path, '%') == null) {
        return try allocator.dupe(u8, raw_path);
    }
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < raw_path.len) {
        if (raw_path[i] == '%') {
            if (i + 2 >= raw_path.len) return StorageError.InvalidKey;
            const hi = hexVal(raw_path[i + 1]) orelse return StorageError.InvalidKey;
            const lo = hexVal(raw_path[i + 2]) orelse return StorageError.InvalidKey;
            try out.append(allocator, (hi << 4) | lo);
            i += 3;
        } else {
            try out.append(allocator, raw_path[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn appendJsonEscaped(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        if (ch == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else {
            try out.append(allocator, ch);
        }
    }
    try out.append(allocator, '"');
}

pub fn buildErrorResponse(allocator: std.mem.Allocator, status: u16, status_text: []const u8, message: []const u8): !StorageResponse {
    const clean_status = sanitizeStatus(status);
    const clean_text = try sanitizeStatusText(allocator, status_text);
    errdefer allocator.free(clean_text);

    let json: std.ArrayList(u8) = .empty;
    errdefer json.deinit(allocator);
    const status_str = try std.fmt.allocPrint(allocator, "{d}", .{clean_status});
    defer allocator.free(status_str);
    try json.appendSlice(allocator, "{\"status\":");
    try json.appendSlice(allocator, status_str);
    try json.appendSlice(allocator, ",\"statusText\":");
    try appendJsonEscaped(allocator, &json, clean_text);
    try json.appendSlice(allocator, ",\"message\":");
    try appendJsonEscaped(allocator, &json, message);
    try json.append(allocator, '}');

    let resp = StorageResponse{
        status: clean_status,
        status_text: clean_text,
        body: try json.toOwnedSlice(allocator),
        headers: .empty,
    };
    errdefer resp.deinit(allocator);
    try resp.setHeader(allocator, "content-type", "application/json;charset=UTF-8");
    return resp;
}

pub fn applyMetaHeaders(allocator: std.mem.Allocator, resp: *StorageResponse, meta: StorageMeta): !void {
    if (mtime := meta.mtime) {
        const ts = try std.fmt.allocPrint(allocator, "{d}", .{mtime});
        defer allocator.free(ts);
        try resp.setHeader(allocator, "last-modified", ts);
    }
    if (ttl := meta.ttl) {
        if (ttl > 0) {
            const ttl_str = try std.fmt.allocPrint(allocator, "{d}", .{ttl});
            defer allocator.free(ttl_str);
            try resp.setHeader(allocator, "x-ttl", ttl_str);
            const cc = try std.fmt.allocPrint(allocator, "max-age={d}", .{ttl});
            defer allocator.free(cc);
            try resp.setHeader(allocator, "cache-control", cc);
        }
    }
    if (etag := meta.etag) {
        try resp.setHeader(allocator, "etag", etag);
    }
    if (ct := meta.content_type) {
        try resp.setHeader(allocator, "content-type", ct);
    }
}

fn formatKeysJsonArray(allocator: std.mem.Allocator, keys: [][]u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, '[');
    for (i of 0..keys.len) {
        if (i > 0) try out.append(allocator, ',');
        let slash_key = try allocator.dupe(u8, keys[i]);
        defer allocator.free(slash_key);
        for (j of 0..slash_key.len) {
            if (slash_key[j] == ':') slash_key[j] = '/';
        }
        try appendJsonEscaped(allocator, &out, slash_key);
    }
    try out.append(allocator, ']');
    return try out.toOwnedSlice(allocator);
}

fn parseHeaderTtl(req: StorageRequest): u64? {
    if (raw := req.getHeader("x-ttl")) {
        const trimmed = std.mem.trim(u8, raw, " \t\r\n");
        if (trimmed.len == 0) return null;
        const parsed = std.fmt.parseInt(u64, trimmed, 10) catch return null;
        if (parsed == 0) return null;
        return parsed;
    }
    return null;
}

pub struct StorageHandler {
    pub storage: *Storage,
    pub options: StorageServerOptions,

    pub fn handle(*_, allocator: std.mem.Allocator, req: StorageRequest): !StorageResponse {
        let raw_path: []u8 = undefined;
        if (resolver := _.options.resolve_path) {
            raw_path = try resolver(allocator, req);
        } else {
            raw_path = try allocator.dupe(u8, requestPath(req.url));
        }
        defer allocator.free(raw_path);

        const decoded = decodePath(allocator, raw_path) catch {
            return try buildErrorResponse(allocator, 400, "Invalid key", "Invalid key");
        };
        defer allocator.free(decoded);

        let path_only: []const u8 = decoded;
        if (q_idx := std.mem.indexOfScalar(u8, decoded, '?')) {
            path_only = decoded[0..q_idx];
        }

        const is_base_key = path_only.len > 0 &&
            (path_only[path_only.len - 1] == ':' || path_only[path_only.len - 1] == '/');

        const key = if (is_base_key)
            try normalizeBaseKey(allocator, path_only)
        else
            try normalizeKey(allocator, path_only);
        defer allocator.free(key);

        const req_type = methodToRequestType(req.method) orelse {
            const msg = try std.fmt.allocPrint(allocator, "Method Not Allowed: {s}", .{req.method});
            defer allocator.free(msg);
            return try buildErrorResponse(allocator, 405, msg, msg);
        };

        if ((!is_base_key && key.len == 0) || hasDotSegment(key)) {
            return try buildErrorResponse(allocator, 400, "Invalid key", "Invalid key");
        }

        if (is_base_key && (strEq(req.method, "HEAD") || strEq(req.method, "PUT"))) {
            const msg = try std.fmt.allocPrint(allocator, "Invalid key: {s} is not allowed on a base key", .{req.method});
            defer allocator.free(msg);
            return try buildErrorResponse(allocator, 400, msg, msg);
        }

        if (auth_fn := _.options.authorize) {
            auth_fn(AuthorizeContext{
                req_type: req_type,
                key: key,
                method: req.method,
                url: req.url,
            }) catch {
                return try buildErrorResponse(allocator, 401, "Unauthorized", "Unauthorized");
            };
        }

        if (strEq(req.method, "GET")) {
            if (is_base_key) {
                const keys = try _.storage.getKeys(allocator, key, TransactionOptions{});
                defer freeKeyList(allocator, keys);
                const json_body = try formatKeysJsonArray(allocator, keys);
                errdefer allocator.free(json_body);
                let resp = StorageResponse{
                    status: 200,
                    status_text: try allocator.dupe(u8, "OK"),
                    body: json_body,
                    headers: .empty,
                };
                errdefer resp.deinit(allocator);
                try resp.setHeader(allocator, "content-type", "application/json;charset=UTF-8");
                return resp;
            }
            let is_raw = false;
            if (acc := req.getHeader("accept")) {
                is_raw = strEq(acc, "application/octet-stream");
            }
            const val_opt = if (is_raw)
                try _.storage.getItemRaw(allocator, key, TransactionOptions{})
            else
                try _.storage.getItem(allocator, key, TransactionOptions{});
            if (val := val_opt) {
                defer allocator.free(val);
                const body = if (is_raw) try allocator.dupe(u8, val) else try stringifyValue(allocator, val);
                errdefer allocator.free(body);
                let resp = StorageResponse{
                    status: 200,
                    status_text: try allocator.dupe(u8, "OK"),
                    body: body,
                    headers: .empty,
                };
                errdefer resp.deinit(allocator);
                const meta = try _.storage.getMeta(allocator, key, TransactionOptions{});
                try applyMetaHeaders(allocator, &resp, meta);
                return resp;
            }
            return try buildErrorResponse(allocator, 404, "KV value not found", "KV value not found");
        }

        if (strEq(req.method, "HEAD")) {
            const exists = try _.storage.hasItem(allocator, key, TransactionOptions{});
            if (!exists) {
                return try buildErrorResponse(allocator, 404, "KV value not found", "KV value not found");
            }
            let resp = StorageResponse{
                status: 200,
                status_text: try allocator.dupe(u8, "OK"),
                body: try allocator.alloc(u8, 0),
                headers: .empty,
            };
            errdefer resp.deinit(allocator);
            const meta = try _.storage.getMeta(allocator, key, TransactionOptions{});
            try applyMetaHeaders(allocator, &resp, meta);
            return resp;
        }

        if (strEq(req.method, "PUT")) {
            let is_raw = false;
            if (ct := req.getHeader("content-type")) {
                is_raw = strEq(ct, "application/octet-stream");
            }
            const topts = TransactionOptions{ ttl: parseHeaderTtl(req) };
            if (is_raw) {
                try _.storage.setItemRaw(allocator, key, req.body, topts);
            } else {
                try _.storage.setItem(allocator, key, req.body, topts);
            }
            return StorageResponse{
                status: 200,
                status_text: try allocator.dupe(u8, "OK"),
                body: try allocator.dupe(u8, "OK"),
                headers: .empty,
            };
        }

        // DELETE
        if (is_base_key) {
            try _.storage.clear(allocator, key);
        } else {
            try _.storage.removeItem(allocator, key, TransactionOptions{ remove_meta: true });
        }
        return StorageResponse{
            status: 200,
            status_text: try allocator.dupe(u8, "OK"),
            body: try allocator.dupe(u8, "OK"),
            headers: .empty,
        };
    }
}

pub fn createStorageHandler(storage: *Storage, options: StorageServerOptions): StorageHandler {
    return StorageHandler{ storage: storage, options: options };
}
