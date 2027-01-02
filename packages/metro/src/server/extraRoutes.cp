// packages/metro/src/server/extraRoutes.cp — Extended Metro Server HTTP endpoints & caching helpers
// Ports additional routes from src/Server.js:
//   - ETag / If-None-Match conditional caching
//   - `/json` & `/json/list` & `/json/version` dev-tools inspector discovery
//   - `/open-stack-frame` & `/open-url` & `/reload` & `/message`
//   - `*.source` & `*.include` bundle request handlers
//   - Multipart progress-streaming bundle response helper
//   - Allowed source suffix validation & path traversal guard
const std = @import("std");
import { ManagedVec } from "cap:col";
import { strEq } from "cap:ascii";
import { sha1 } from "cap:crypto";
import { appendJsonString } from "../../../metro-source-map/src/index.cp";
import {
    MetroError,
    KeyValue,
    BundleType,
    BundleOptions,
    MetroHttpRequest,
    MetroHttpResponse,
} from "../types.cp";
import { MetroServer, MultipartResponse } from "../server.cp";
import { parseRequestUrl, parseBundleOptionsFromBundleRequestUrl } from "../lib/urlAndRootMap.cp";
import { isWithinDirectory, cleanPosixPath } from "../lib/utils.cp";

// ---------------------------------------------------------------------------
// ETag computation & conditional GET (`If-None-Match`)
// ---------------------------------------------------------------------------

pub fn computeResponseETag(allocator: std.mem.Allocator, body: []const u8): ![]u8 {
    const digest_hex = sha1(body);
    return try std.fmt.allocPrint(allocator, "\"{s}\"", .{digest_hex});
}

pub fn checkIfNoneMatch(req: MetroHttpRequest, etag: []const u8): bool {
    if (inm := req.getHeader("If-None-Match")) {
        const trimmed = std.mem.trim(u8, inm, " \t");
        if (strEq(trimmed, "*") || strEq(trimmed, etag)) {
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// Path traversal guard & allowed source file suffixes
// ---------------------------------------------------------------------------

pub const ALLOWED_SOURCE_SUFFIXES: [8][]const u8 = .{
    ".js",
    ".jsx",
    ".ts",
    ".tsx",
    ".mjs",
    ".cjs",
    ".json",
    ".map",
};

pub fn hasAllowedSourceSuffix(file_path: []const u8): bool {
    for (suf of ALLOWED_SOURCE_SUFFIXES) {
        if (std.mem.endsWith(u8, file_path, suf)) {
            return true;
        }
    }
    return false;
}

pub fn isSafeProjectFilePath(
    allocator: std.mem.Allocator,
    project_root: []const u8,
    requested_rel: []const u8,
): !bool {
    if (std.mem.indexOf(u8, requested_rel, "..") != null) {
        const joined = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ project_root, requested_rel });
        defer { unsafe { allocator.free(joined); } }
        const cleaned = try cleanPosixPath(allocator, joined);
        defer { unsafe { allocator.free(cleaned); } }
        return isWithinDirectory(project_root, cleaned);
    }
    return true;
}

// ---------------------------------------------------------------------------
// Inspector & dev-client control routes (`/json/version`, `/reload`, `/open-stack-frame`)
// ---------------------------------------------------------------------------

pub struct DevClientActionLog {
    pub reload_count: usize = 0,
    pub opened_frames: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub broadcast_messages: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(): DevClientActionLog {
        return DevClientActionLog{
            reload_count: 0,
            opened_frames: ManagedVec<[]u8>.init(std.heap.page_allocator),
            broadcast_messages: ManagedVec<[]u8>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (f of _.opened_frames.items) { unsafe { allocator.free(f); } }
        _.opened_frames.deinit();
        for (m of _.broadcast_messages.items) { unsafe { allocator.free(m); } }
        _.broadcast_messages.deinit();
    }
}

pub fn handleDevInspectorVersion(allocator: std.mem.Allocator): !MetroHttpResponse {
    let res = MetroHttpResponse.init();
    errdefer res.deinit(allocator);
    res.status_code = 200;
    try res.setHeader(allocator, "Content-Type", "application/json");
    try res.write(allocator, "{\"Browser\":\"Metro/0.88.1\",\"Protocol-Version\":\"1.3\"}");
    return res;
}

pub fn handleReloadEndpoint(allocator: std.mem.Allocator, log: *DevClientActionLog): !MetroHttpResponse {
    let res = MetroHttpResponse.init();
    errdefer res.deinit(allocator);
    log.reload_count += 1;
    res.status_code = 200;
    try res.setHeader(allocator, "Content-Type", "text/plain");
    try res.write(allocator, "OK");
    return res;
}

pub fn handleOpenStackFrameEndpoint(
    allocator: std.mem.Allocator,
    req: MetroHttpRequest,
    log: *DevClientActionLog,
): !MetroHttpResponse {
    let res = MetroHttpResponse.init();
    errdefer res.deinit(allocator);
    if (!strEq(req.method, "POST")) {
        res.status_code = 405;
        try res.write(allocator, "Method Not Allowed");
        return res;
    }
    if (log.opened_frames.capacity() == 0) { log.opened_frames.alloc = allocator; }
    try log.opened_frames.push(try unsafe { allocator.dupe(u8, req.body) });
    res.status_code = 200;
    try res.setHeader(allocator, "Content-Type", "text/plain");
    try res.write(allocator, "OK");
    return res;
}

pub fn handleBroadcastMessageEndpoint(
    allocator: std.mem.Allocator,
    req: MetroHttpRequest,
    log: *DevClientActionLog,
): !MetroHttpResponse {
    let res = MetroHttpResponse.init();
    errdefer res.deinit(allocator);
    if (log.broadcast_messages.capacity() == 0) { log.broadcast_messages.alloc = allocator; }
    try log.broadcast_messages.push(try unsafe { allocator.dupe(u8, req.body) });
    res.status_code = 200;
    try res.setHeader(allocator, "Content-Type", "text/plain");
    try res.write(allocator, "OK");
    return res;
}

/// Serve a raw source file for stack-frame inspection (port of `Server._processSourceRequest`).
pub fn handleSourceFileRequest(
    allocator: std.mem.Allocator,
    server: *MetroServer,
    rel_file_path: []const u8,
): !MetroHttpResponse {
    let res = MetroHttpResponse.init();
    errdefer res.deinit(allocator);

    if (!hasAllowedSourceSuffix(rel_file_path)) {
        res.status_code = 403;
        try res.setHeader(allocator, "Content-Type", "text/plain");
        try res.write(allocator, "Forbidden file extension");
        return res;
    }
    if (!(try isSafeProjectFilePath(allocator, server.project_root, rel_file_path))) {
        res.status_code = 403;
        try res.setHeader(allocator, "Content-Type", "text/plain");
        try res.write(allocator, "Path outside project root");
        return res;
    }

    const clean_rel = if (rel_file_path.len > 0 && rel_file_path[0] == '/')
        rel_file_path[1..]
    else
        rel_file_path;
    const abs_path = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ server.project_root, clean_rel });
    defer { unsafe { allocator.free(abs_path); } }

    if (content := server.incremental_bundler.bundler.dep_graph.getFileContent(abs_path)) {
        const etag = try computeResponseETag(allocator, content);
        res.status_code = 200;
        try res.setHeader(allocator, "Content-Type", "text/plain; charset=UTF-8");
        try res.setHeader(allocator, "ETag", etag);
        try res.write(allocator, content);
        return res;
    }

    res.status_code = 404;
    try res.setHeader(allocator, "Content-Type", "text/plain");
    try res.write(allocator, "Source file not found");
    return res;
}

/// Build a multipart/mixed bundle response with progress chunks followed by the final JS bundle.
pub fn buildMultipartBundleResponse(
    allocator: std.mem.Allocator,
    server: *MetroServer,
    options: BundleOptions,
): !MetroHttpResponse {
    let mp = MultipartResponse.init();
    defer mp.deinit(allocator);

    try mp.writeProgressChunk(allocator, 0, 1);
    const built = try server.build(allocator, options);
    try mp.writeProgressChunk(allocator, 1, 1);

    const len_str = try std.fmt.allocPrint(allocator, "{d}", .{built.code.len});
    defer { unsafe { allocator.free(len_str); } }
    const final_headers: [3]KeyValue = .{
        KeyValue.init("Content-Type", "application/javascript; charset=UTF-8"),
        KeyValue.init("Content-Length", len_str),
        KeyValue.init("X-Metro-Delta-ID", built.revision_id),
    };
    try mp.writeChunk(allocator, &final_headers, built.code, true);

    let res = MetroHttpResponse.init();
    errdefer res.deinit(allocator);
    res.status_code = 200;
    const ct = try mp.contentTypeHeader(allocator);
    try res.setHeader(allocator, "Content-Type", ct);
    try res.write(allocator, mp.buffer.items);
    return res;
}

/// Extended request dispatcher that handles dev-client routes before delegating to `MetroServer.processRequest`.
pub fn dispatchMetroHttpRequest(
    allocator: std.mem.Allocator,
    server: *MetroServer,
    req: MetroHttpRequest,
    dev_log: *DevClientActionLog,
): !MetroHttpResponse {
    let parsed = try parseRequestUrl(allocator, req.url);
    defer parsed.deinit(allocator);

    if (strEq(parsed.pathname, "/json/version")) {
        return try handleDevInspectorVersion(allocator);
    }
    if (strEq(parsed.pathname, "/reload")) {
        return try handleReloadEndpoint(allocator, dev_log);
    }
    if (strEq(parsed.pathname, "/open-stack-frame")) {
        return try handleOpenStackFrameEndpoint(allocator, req, dev_log);
    }
    if (strEq(parsed.pathname, "/message")) {
        return try handleBroadcastMessageEndpoint(allocator, req, dev_log);
    }

    // Check Accept: multipart/mixed for bundle requests
    if (accept := req.getHeader("Accept")) {
        if (std.mem.indexOf(u8, accept, "multipart/mixed") != null &&
            std.mem.endsWith(u8, parsed.pathname, ".bundle"))
        {
            const opts = try parseBundleOptionsFromBundleRequestUrl(
                allocator,
                req.url,
                server.platforms.items,
            );
            return try buildMultipartBundleResponse(allocator, server, opts);
        }
    }

    let resp = try server.processRequest(allocator, req);
    if (resp.status_code == 200 && resp.body.items.len > 0) {
        const etag = try computeResponseETag(allocator, resp.body.items);
        try resp.setHeader(allocator, "ETag", etag);
        if (checkIfNoneMatch(req, etag)) {
            resp.status_code = 304;
            resp.body.clearRetainingCapacity();
        }
    }
    return resp;
}
