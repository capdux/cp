// ============================================================================
// lib/task/serve.cp — Native Zero-Node Static Dev Server (replaces gulp-connect / miniserve)
// Supports SPA fallback (--spa --index app.html), CORS (*), Cache-Control: no-cache
// ============================================================================

const std = @import("std");

pub struct ServeOptions {
    pub root: []const u8 = "dist",
    pub host: []const u8 = "127.0.0.1",
    pub port: u16 = 3000,
    pub spa_index: ([]const u8)? = "index.html",
    pub cors: bool = true,
    pub no_cache: bool = true,
    pub max_requests: usize = 0, // 0 = run forever until stop()
}

pub fn mimeTypeForPath(path: []const u8): []const u8 {
    if (std.mem.endsWith(u8, path, ".html") or std.mem.endsWith(u8, path, ".htm")) return "text/html; charset=utf-8";
    if (std.mem.endsWith(u8, path, ".js") or std.mem.endsWith(u8, path, ".mjs")) return "application/javascript; charset=utf-8";
    if (std.mem.endsWith(u8, path, ".css")) return "text/css; charset=utf-8";
    if (std.mem.endsWith(u8, path, ".json") or std.mem.endsWith(u8, path, ".map")) return "application/json; charset=utf-8";
    if (std.mem.endsWith(u8, path, ".svg")) return "image/svg+xml";
    if (std.mem.endsWith(u8, path, ".png")) return "image/png";
    if (std.mem.endsWith(u8, path, ".jpg") or std.mem.endsWith(u8, path, ".jpeg")) return "image/jpeg";
    if (std.mem.endsWith(u8, path, ".webp")) return "image/webp";
    if (std.mem.endsWith(u8, path, ".ico")) return "image/x-icon";
    if (std.mem.endsWith(u8, path, ".wasm")) return "application/wasm";
    if (std.mem.endsWith(u8, path, ".woff2")) return "font/woff2";
    if (std.mem.endsWith(u8, path, ".txt")) return "text/plain; charset=utf-8";
    return "application/octet-stream";
}

fn sanitizeReqPath(raw_target: []const u8): []const u8 {
    // Strip query string and fragment
    let end = raw_target.len;
    if (q := std.mem.indexOfScalar(u8, raw_target, '?')) {
        if (q < end) end = q;
    }
    if (h := std.mem.indexOfScalar(u8, raw_target, '#')) {
        if (h < end) end = h;
    }
    let clean = raw_target[0..end];
    if (std.mem.startsWith(u8, clean, "/")) {
        clean = clean[1..];
    }
    return clean;
}

fn isSafeRelPath(rel: []const u8): bool {
    if (std.mem.indexOf(u8, rel, "..") != null) return false;
    if (std.mem.indexOfScalar(u8, rel, '\\') != null) return false;
    return true;
}

/// Pure function that builds an HTTP/1.1 response for a GET request against `opts.root`.
/// Also directly testable without sockets, and used by `serveStatic`!
pub fn buildStaticHttpResponse(
    alloc: std.mem.Allocator,
    opts: ServeOptions,
    req_target: []const u8,
): ([]u8)! {
    const io = std.Io.Threaded.global_single_threaded.io();
    const cwd = std.Io.Dir.cwd();

    const rel = sanitizeReqPath(req_target);
    let body: ([]u8)? = null;
    let resolved_path: []const u8 = rel;

    if (isSafeRelPath(rel)) {
        const target_rel = if (rel.len == 0) (opts.spa_index orelse "index.html") else rel;
        const full = try std.fs.path.join(alloc, &.{ opts.root, target_rel });
        defer alloc.free(full);

        if (data := cwd.readFileAlloc(io, full, alloc, .limited(32 * 1024 * 1024)) catch null) {
            body = data;
            resolved_path = target_rel;
        } else {
            // SPA fallback to spa_index (e.g. app.html / index.html)
            if (idx := opts.spa_index) {
                const spa_full = try std.fs.path.join(alloc, &.{ opts.root, idx });
                defer alloc.free(spa_full);
                if (spa_data := cwd.readFileAlloc(io, spa_full, alloc, .limited(32 * 1024 * 1024)) catch null) {
                    body = spa_data;
                    resolved_path = idx;
                }
            }
        }
    }

    const cors_hdr = if (opts.cors) "Access-Control-Allow-Origin: *\r\n" else "";
    const cache_hdr = if (opts.no_cache) "Cache-Control: no-cache\r\n" else "";

    if (data := body) {
        defer alloc.free(data);
        const mime = mimeTypeForPath(resolved_path);
        const header = try std.fmt.allocPrint(
            alloc,
            "HTTP/1.1 200 OK\r\nContent-Type: {s}\r\nContent-Length: {d}\r\n{s}{s}Connection: close\r\n\r\n",
            .{ mime, data.len, cors_hdr, cache_hdr },
        );
        defer alloc.free(header);

        let resp = try alloc.alloc(u8, header.len + data.len);
        @memcpy(resp[0..header.len], header);
        @memcpy(resp[header.len..], data);
        return resp;
    }

    const not_found = "404 Not Found";
    return try std.fmt.allocPrint(
        alloc,
        "HTTP/1.1 404 Not Found\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: {d}\r\n{s}{s}Connection: close\r\n\r\n{s}",
        .{ not_found.len, cors_hdr, cache_hdr, not_found },
    );
}

/// Start a native TCP HTTP/1.1 static dev server (replaces `gulp-connect` / `miniserve`).
/// Serves `opts.root` on `opts.host:opts.port` with SPA fallback, CORS, and no-cache headers.
pub fn serveStatic(alloc: std.mem.Allocator, opts: ServeOptions): void! {
    const io = std.Io.Threaded.global_single_threaded.io();
    const addr = try std.Io.Net.IpAddress.parse(opts.host, opts.port);
    let server = try addr.listen(io, .{ .reuse_address = true });
    defer server.deinit(io);

    std.debug.print(
        "[cap:task serve] Listening on http://{s}:{d} (root={s}, spa={s})\n",
        .{ opts.host, opts.port, opts.root, opts.spa_index orelse "off" },
    );

    let served: usize = 0;
    while (opts.max_requests == 0 or served < opts.max_requests) {
        let stream = server.accept(io) catch break;
        defer stream.close(io);
        served += 1;

        let req_buf: [4096]u8 = undefined;
        let reader = stream.reader(io, &req_buf);
        const n = reader.interface.readSliceShort(&req_buf) catch 0;
        let target: []const u8 = "/";
        if (n > 0) {
            const req_str = req_buf[0..n];
            if (sp1 := std.mem.indexOfScalar(u8, req_str, ' ')) {
                if (sp2 := std.mem.indexOfScalarPos(u8, req_str, sp1 + 1, ' ')) {
                    target = req_str[sp1 + 1 .. sp2];
                }
            }
        }

        const resp = buildStaticHttpResponse(alloc, opts, target) catch continue;
        defer alloc.free(resp);

        let write_buf: [4096]u8 = undefined;
        let writer = stream.writer(io, &write_buf);
        writer.interface.writeAll(resp) catch {};
        writer.interface.flush() catch {};
    }
}
