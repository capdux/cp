import { eqIgnoreCase, trim } from "cap:ascii";
import { RuntimeKind, runtimeName, ServerRequest, ServerResponse, ServerHeaders } from "../../srvx/src/index.cp";
import { H3Event, setResponseHeader, setResponseStatus } from "./event.cp";
import { H3 } from "./app.cp";
import { invokeWebHandler } from "./normalize.cp";
import { mimeTypeForExt, sendNoContent } from "./response.cp";
import { computeEtag } from "./cache.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

pub struct ServeAdapterOptions {
    pub runtime: RuntimeKind = RuntimeKind.Generic,
    pub hostname: []const u8 = "0.0.0.0",
    pub port: u16 = 3000,
    pub reuse_port: bool = false,
    pub silent: bool = false,
    pub trust_proxy: bool = false,
}

pub struct RuntimeAdapter {
    pub runtime: RuntimeKind = RuntimeKind.Generic,
    pub app: *const H3,
    pub options: ServeAdapterOptions = ServeAdapterOptions{},

    pub static fn forNode(app: *const H3, opts: ServeAdapterOptions): RuntimeAdapter {
        return RuntimeAdapter{ runtime: RuntimeKind.Node, app: app, options: ServeAdapterOptions{ runtime: RuntimeKind.Node, hostname: opts.hostname, port: opts.port, reuse_port: opts.reuse_port, silent: opts.silent, trust_proxy: opts.trust_proxy } };
    }

    pub static fn forBun(app: *const H3, opts: ServeAdapterOptions): RuntimeAdapter {
        return RuntimeAdapter{ runtime: RuntimeKind.Bun, app: app, options: ServeAdapterOptions{ runtime: RuntimeKind.Bun, hostname: opts.hostname, port: opts.port, reuse_port: opts.reuse_port, silent: opts.silent, trust_proxy: opts.trust_proxy } };
    }

    pub static fn forDeno(app: *const H3, opts: ServeAdapterOptions): RuntimeAdapter {
        return RuntimeAdapter{ runtime: RuntimeKind.Deno, app: app, options: ServeAdapterOptions{ runtime: RuntimeKind.Deno, hostname: opts.hostname, port: opts.port, reuse_port: opts.reuse_port, silent: opts.silent, trust_proxy: opts.trust_proxy } };
    }

    pub static fn forCloudflare(app: *const H3, opts: ServeAdapterOptions): RuntimeAdapter {
        return RuntimeAdapter{ runtime: RuntimeKind.Cloudflare, app: app, options: ServeAdapterOptions{ runtime: RuntimeKind.Cloudflare, hostname: opts.hostname, port: opts.port, reuse_port: opts.reuse_port, silent: opts.silent, trust_proxy: opts.trust_proxy } };
    }

    pub static fn forServiceWorker(app: *const H3, opts: ServeAdapterOptions): RuntimeAdapter {
        return RuntimeAdapter{ runtime: RuntimeKind.ServiceWorker, app: app, options: ServeAdapterOptions{ runtime: RuntimeKind.ServiceWorker, hostname: opts.hostname, port: opts.port, reuse_port: opts.reuse_port, silent: opts.silent, trust_proxy: opts.trust_proxy } };
    }

    pub static fn forGeneric(app: *const H3, opts: ServeAdapterOptions): RuntimeAdapter {
        return RuntimeAdapter{ runtime: RuntimeKind.Generic, app: app, options: opts };
    }

    pub fn name(): []const u8 {
        return runtimeName(_.runtime);
    }

    pub fn fetch(allocator: std.mem.Allocator, req: *const ServerRequest): !ServerResponse {
        return try invokeWebHandler(_.app, allocator, req);
    }

    pub fn formatListenUrl(allocator: std.mem.Allocator): ![]u8 {
        const host = if (std.mem.eql(u8, _.options.hostname, "0.0.0.0")) "localhost" else _.options.hostname;
        return try std.fmt.allocPrint(allocator, "http://{s}:{d}/", .{ host, _.options.port });
    }
}

// ============================================================================
// Safe Static Asset Registry with Range Requests & Path Traversal Protection
// ============================================================================

pub struct ByteRange {
    pub start: usize = 0,
    pub end: usize = 0,
    pub valid: bool = false,
}

/// Parse an HTTP `Range: bytes=start-end` header against a total resource `size`.
pub fn parseByteRange(header: []const u8, total_size: usize): ByteRange {
    if (total_size == 0) return ByteRange{ valid: false };
    const trimmed = trim(header);
    if (trimmed.len < 6 || !eqIgnoreCase(trimmed[0..6], "bytes=")) {
        return ByteRange{ valid: false };
    }
    const spec = trim(trimmed[6..]);
    // Only single range supported here; ignore multi-range
    if (std.mem.indexOfScalar(u8, spec, ',') != null) return ByteRange{ valid: false };
    const dash = std.mem.indexOfScalar(u8, spec, '-') orelse return ByteRange{ valid: false };
    const left = trim(spec[0..dash]);
    const right = trim(spec[dash + 1 ..]);

    if (left.len == 0 && right.len == 0) return ByteRange{ valid: false };
    if (left.len == 0) {
        // Suffix range: bytes=-N
        const suffix = std.fmt.parseInt(usize, right, 10) catch return ByteRange{ valid: false };
        if (suffix == 0) return ByteRange{ valid: false };
        const start = if (suffix >= total_size) @as(usize, 0) else total_size - suffix;
        return ByteRange{ start: start, end: total_size - 1, valid: true };
    }
    const start = std.fmt.parseInt(usize, left, 10) catch return ByteRange{ valid: false };
    if (start >= total_size) return ByteRange{ valid: false };
    if (right.len == 0) {
        return ByteRange{ start: start, end: total_size - 1, valid: true };
    }
    let end = std.fmt.parseInt(usize, right, 10) catch return ByteRange{ valid: false };
    if (end < start) return ByteRange{ valid: false };
    if (end >= total_size) end = total_size - 1;
    return ByteRange{ start: start, end: end, valid: true };
}

/// Sanitize a request path for static file lookup, rejecting any `..` traversal or null bytes.
pub fn sanitizeStaticPath(allocator: std.mem.Allocator, raw_path: []const u8): !([]u8)? {
    if (std.mem.indexOfScalar(u8, raw_path, 0) != null) return null;
    let out = OwnedBytes.init(allocator);
    let it = std.mem.splitScalar(u8, raw_path, '/');
    while (seg := it.next()) {
        if (seg.len == 0 || std.mem.eql(u8, seg, ".")) continue;
        if (std.mem.eql(u8, seg, "..")) {
            out.deinit();
            return null;
        }
        try out.appendByte('/');
        try out.appendSlice(seg);
    }
    if (out.items.len == 0) try out.appendByte('/');
    return try out.toOwnedSlice();
}

pub struct StaticEntry {
    pub path: []u8 = "",
    pub content_type: []u8 = "",
    pub etag: []u8 = "",
    pub body: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.path.len > 0) unsafe { allocator.free(_.path); }
        if (_.content_type.len > 0) unsafe { allocator.free(_.content_type); }
        if (_.etag.len > 0) unsafe { allocator.free(_.etag); }
        if (_.body.len > 0) unsafe { allocator.free(_.body); }
    }
}

pub struct StaticAssetRouter {
    pub entries: ManagedVec<StaticEntry>? = null,
    pub index_file: []const u8 = "index.html",
    pub cache_control: []const u8 = "public, max-age=3600",

    pub static fn init(): StaticAssetRouter {
        return StaticAssetRouter{
            entries: null,
            index_file: "index.html",
            cache_control: "public, max-age=3600",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.entries != null) {
            const entries = &_.entries.?;
            for (i of 0..entries.items.len) {
                entries.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            entries.deinit();
            _.entries = null;
        }
    }

    pub fn register(*_, allocator: std.mem.Allocator, path: []const u8, body: []const u8, content_type_opt: ([]const u8)?): !void {
        const ext = extractExt(path);
        const ct = content_type_opt orelse mimeTypeForExt(ext);
        const etag = try computeEtag(allocator, body, false);
        errdefer { unsafe { allocator.free(etag); } }
        if (_.entries == null) _.entries = ManagedVec<StaticEntry>.init(allocator);
        const entries = &_.entries.?;
        try entries.push(StaticEntry{
            path: try unsafe { allocator.dupe(u8, path) },
            content_type: try unsafe { allocator.dupe(u8, ct) },
            etag: etag,
            body: try unsafe { allocator.dupe(u8, body) },
        });
    }

    pub fn find(path: []const u8): (*const StaticEntry)? {
        if (_.entries != null) {
            const entries = &_.entries.?;
            const items = entries.items;
            for (i of 0..items.len) {
                const idx = @as(usize, @intCast(i));
                if (std.mem.eql(u8, items[idx].path, path)) return &items[idx];
            }
        }
        return null;
    }

    /// Serve a static asset (with ETag 304, Range 206 Partial Content, HEAD, and index.html fallback).
    pub fn serve(allocator: std.mem.Allocator, event: *H3Event): !bool {
        if (!eqIgnoreCase(event.req.method, "GET") && !eqIgnoreCase(event.req.method, "HEAD")) {
            return false;
        }
        const safe = (try sanitizeStaticPath(allocator, event.path())) orelse return false;
        defer { unsafe { allocator.free(safe); } }

        let entry_opt = _.find(safe);
        if (entry_opt == null) {
            const idx_path = if (std.mem.eql(u8, safe, "/"))
                try std.fmt.allocPrint(allocator, "/{s}", .{_.index_file})
            else
                try std.fmt.allocPrint(allocator, "{s}/{s}", .{ safe, _.index_file });
            defer { unsafe { allocator.free(idx_path); } }
            entry_opt = _.find(idx_path);
        }
        const entry = entry_opt orelse return false;

        try setResponseHeader(event, allocator, "etag", entry.etag);
        try setResponseHeader(event, allocator, "accept-ranges", "bytes");
        if (_.cache_control.len > 0) {
            try setResponseHeader(event, allocator, "cache-control", _.cache_control);
        }
        if (inm := event.req.headers.get("if-none-match")) {
            if (std.mem.eql(u8, trim(inm), entry.etag)) {
                try sendNoContent(event, allocator, 304);
                return true;
            }
        }

        try setResponseHeader(event, allocator, "content-type", entry.content_type);
        if (range_hdr := event.req.headers.get("range")) {
            const br = parseByteRange(range_hdr, entry.body.len);
            if (br.valid) {
                const slice = entry.body[br.start .. br.end + 1];
                const cr = try std.fmt.allocPrint(allocator, "bytes {d}-{d}/{d}", .{ br.start, br.end, entry.body.len });
                defer { unsafe { allocator.free(cr); } }
                try setResponseStatus(event, allocator, 206, "Partial Content");
                try setResponseHeader(event, allocator, "content-range", cr);
                const cl = try std.fmt.allocPrint(allocator, "{d}", .{slice.len});
                defer { unsafe { allocator.free(cl); } }
                try setResponseHeader(event, allocator, "content-length", cl);
                if (eqIgnoreCase(event.req.method, "HEAD")) {
                    try event.setBody(allocator, "");
                } else {
                    try event.setBody(allocator, slice);
                }
                return true;
            }
        }

        const cl = try std.fmt.allocPrint(allocator, "{d}", .{entry.body.len});
        defer { unsafe { allocator.free(cl); } }
        try setResponseHeader(event, allocator, "content-length", cl);
        if (eqIgnoreCase(event.req.method, "HEAD")) {
            try event.setBody(allocator, "");
        } else {
            try event.setBody(allocator, entry.body);
        }
        return true;
    }
}

fn extractExt(path: []const u8): []const u8 {
    let i = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '/') return "";
        if (path[i] == '.') return path[i..];
    }
    return "";
}
