const std = @import("std");
import { ManagedVec } from "cap:col";

import { exists, isDirectory, readFileSync, statSize } from "cap:fs";
import { SrvxError, ServerRequest, ServerResponse } from "./types.cp";
import { FastURL, percentDecode } from "./url.cp";

pub const COMPRESS_MIN_SIZE: usize = 1024;
pub const COMPRESS_MAX_SIZE: usize = 10485760;

pub fn mimeTypeForExt(ext: []const u8): []const u8 {
    if (std.ascii.eqlIgnoreCase(ext, ".html") || std.ascii.eqlIgnoreCase(ext, ".htm")) return "text/html";
    if (std.ascii.eqlIgnoreCase(ext, ".css")) return "text/css";
    if (std.ascii.eqlIgnoreCase(ext, ".js") || std.ascii.eqlIgnoreCase(ext, ".mjs")) return "text/javascript";
    if (std.ascii.eqlIgnoreCase(ext, ".json")) return "application/json";
    if (std.ascii.eqlIgnoreCase(ext, ".txt")) return "text/plain";
    if (std.ascii.eqlIgnoreCase(ext, ".xml")) return "application/xml";
    if (std.ascii.eqlIgnoreCase(ext, ".wasm")) return "application/wasm";
    if (std.ascii.eqlIgnoreCase(ext, ".gif")) return "image/gif";
    if (std.ascii.eqlIgnoreCase(ext, ".ico")) return "image/vnd.microsoft.icon";
    if (std.ascii.eqlIgnoreCase(ext, ".jpeg") || std.ascii.eqlIgnoreCase(ext, ".jpg")) return "image/jpeg";
    if (std.ascii.eqlIgnoreCase(ext, ".png")) return "image/png";
    if (std.ascii.eqlIgnoreCase(ext, ".svg")) return "image/svg+xml";
    if (std.ascii.eqlIgnoreCase(ext, ".webp")) return "image/webp";
    if (std.ascii.eqlIgnoreCase(ext, ".avif")) return "image/avif";
    if (std.ascii.eqlIgnoreCase(ext, ".woff")) return "font/woff";
    if (std.ascii.eqlIgnoreCase(ext, ".woff2")) return "font/woff2";
    if (std.ascii.eqlIgnoreCase(ext, ".mp3")) return "audio/mpeg";
    if (std.ascii.eqlIgnoreCase(ext, ".mp4")) return "video/mp4";
    if (std.ascii.eqlIgnoreCase(ext, ".webm")) return "video/webm";
    if (std.ascii.eqlIgnoreCase(ext, ".zip")) return "application/zip";
    if (std.ascii.eqlIgnoreCase(ext, ".gz")) return "application/gzip";
    if (std.ascii.eqlIgnoreCase(ext, ".pdf")) return "application/pdf";
    return "application/octet-stream";
}

pub fn isCompressibleMime(mime_type: []const u8): bool {
    return std.mem.startsWith(u8, mime_type, "text/") ||
        std.mem.endsWith(u8, mime_type, "+json") ||
        std.mem.endsWith(u8, mime_type, "+xml") ||
        std.mem.eql(u8, mime_type, "application/json") ||
        std.mem.eql(u8, mime_type, "application/xml") ||
        std.mem.eql(u8, mime_type, "application/wasm");
}

pub fn buildCacheControl(allocator: std.mem.Allocator, max_age_opt: i64?, immutable: bool): ![]u8 {
    const raw = max_age_opt ?? return unsafe { allocator.dupe(u8, "") };
    let clamped: i64 = raw;
    if (clamped < 0) clamped = 0;
    if (clamped > 2147483648) clamped = 2147483648;
    if (immutable) {
        return std.fmt.allocPrint(allocator, "max-age={d}, immutable", .{clamped});
    }
    return std.fmt.allocPrint(allocator, "max-age={d}", .{clamped});
}

pub fn computeETag(allocator: std.mem.Allocator, size: u64, mtime_ms: i64, encoding: []const u8): ![]u8 {
    const mtime_u: u64 = if (mtime_ms < 0) 0 else @intCast(mtime_ms);
    if (encoding.len > 0) {
        return std.fmt.allocPrint(allocator, "W/\"{x}-{x}-{s}\"", .{ size, mtime_u, encoding });
    }
    return std.fmt.allocPrint(allocator, "W/\"{x}-{x}\"", .{ size, mtime_u });
}

fn stripWeakPrefix(tag: []const u8): []const u8 {
    const t = std.mem.trim(u8, tag, " \t");
    if (std.mem.startsWith(u8, t, "W/")) return t[2..];
    return t;
}

pub fn matchesIfNoneMatch(header: []const u8, etag: []const u8): bool {
    const trimmed = std.mem.trim(u8, header, " \t");
    if (std.mem.eql(u8, trimmed, "*")) return true;
    if (etag.len == 0) return false;
    const bare = stripWeakPrefix(etag);
    let it = std.mem.splitScalar(u8, header, ',');
    while (cand := it.next()) {
        if (std.mem.eql(u8, stripWeakPrefix(cand), bare)) return true;
    }
    return false;
}

pub fn formatHttpDate(allocator: std.mem.Allocator, epoch_secs: i64): ![]u8 {
    const days_arr: [7][]const u8 = [ "Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed" ];
    const months_arr: [12][]const u8 = [ "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" ];

    const secs: u64 = if (epoch_secs < 0) 0 else @intCast(epoch_secs);
    const es = std.time.epoch.EpochSeconds{ secs: secs };
    const epoch_day = es.getEpochDay();
    const year_day = epoch_day.calculateYearDay();
    const month_day = year_day.calculateMonthDay();
    const day_secs = es.getDaySeconds();

    const dow_idx: usize = @intCast(epoch_day.day % 7);
    const dow = days_arr[dow_idx];
    const mon_idx: usize = @intCast(@intFromEnum(month_day.month) - 1);
    const mon = months_arr[mon_idx];
    const dom = @as(u32, month_day.day_index) + 1;
    const year = year_day.year;
    const hh = day_secs.getHoursIntoDay();
    const mm = day_secs.getMinutesIntoHour();
    const ss = day_secs.getSecondsIntoMinute();

    return std.fmt.allocPrint(allocator, "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT", .{
        dow,
        dom,
        mon,
        year,
        hh,
        mm,
        ss,
    });
}

pub fn matchesIfRange(header: []const u8, last_modified_http_date: []const u8): bool {
    const value = std.mem.trim(u8, header, " \t");
    if (value.len == 0) return false;
    if (value[0] == '"' || std.mem.startsWith(u8, value, "W/")) return false;
    return std.mem.eql(u8, value, last_modified_http_date);
}

pub struct ByteRange {
    pub start: usize = 0,
    pub end: usize = 0,
}

pub enum RangeStatus: u8 {
    Invalid,
    Unsatisfiable,
    Satisfiable,
}

pub struct RangeParseResult {
    pub status: RangeStatus = RangeStatus.Invalid,
    pub range: ByteRange = ByteRange{},
}

pub fn parseRange(header: []const u8, size: usize): RangeParseResult {
    if (!std.mem.startsWith(u8, header, "bytes=")) {
        return RangeParseResult{ status: RangeStatus.Invalid };
    }
    const spec = header[6..];
    const dash = std.mem.indexOfScalar(u8, spec, '-') ?? return RangeParseResult{ status: RangeStatus.Invalid };
    // Reject multiple ranges or extra dashes
    if (std.mem.indexOfScalar(u8, spec[dash + 1 ..], '-') != null) {
        return RangeParseResult{ status: RangeStatus.Invalid };
    }
    const start_str = spec[0..dash];
    const end_str = spec[dash + 1 ..];

    if (start_str.len == 0) {
        if (end_str.len == 0) return RangeParseResult{ status: RangeStatus.Invalid };
        const n = std.fmt.parseInt(usize, end_str, 10) catch return RangeParseResult{ status: RangeStatus.Invalid };
        if (n == 0 || size == 0) return RangeParseResult{ status: RangeStatus.Unsatisfiable };
        const start = if (n >= size) 0 else size - n;
        return RangeParseResult{
            status: RangeStatus.Satisfiable,
            range: ByteRange{ start: start, end: size - 1 },
        };
    }

    const start = std.fmt.parseInt(usize, start_str, 10) catch return RangeParseResult{ status: RangeStatus.Invalid };
    if (size == 0 || start >= size) {
        return RangeParseResult{ status: RangeStatus.Unsatisfiable };
    }
    let end = size - 1;
    if (end_str.len > 0) {
        const to = std.fmt.parseInt(usize, end_str, 10) catch return RangeParseResult{ status: RangeStatus.Invalid };
        if (to < start) return RangeParseResult{ status: RangeStatus.Invalid };
        if (to < end) end = to;
    }
    return RangeParseResult{
        status: RangeStatus.Satisfiable,
        range: ByteRange{ start: start, end: end },
    };
}

pub struct EncodingSpec {
    pub name: []const u8 = "",
    pub ext: []const u8 = "",
}

pub const DEFAULT_ENCODING_SPECS: [2]EncodingSpec = [
    EncodingSpec{ name: "br", ext: ".br" },
    EncodingSpec{ name: "gzip", ext: ".gz" },
];

pub fn parseAcceptEncoding(
    allocator: std.mem.Allocator,
    header_opt: ([]const u8)?,
    served: []const EncodingSpec,
): !std.ArrayList(EncodingSpec) {
    let out: std.ArrayList(EncodingSpec) = .empty;
    errdefer out.deinit(allocator);
    const header = header_opt ?? return out;
    if (header.len == 0) return out;

    const QEntry = struct { name: []const u8, q: f64 };
    let quals: std.ArrayList(QEntry) = .empty;
    defer quals.deinit(allocator);

    let wildcard_q: f64? = null;
    let it = std.mem.splitScalar(u8, header, ',');
    while (part := it.next()) {
        let semi_it = std.mem.splitScalar(u8, part, ';');
        const token = std.mem.trim(u8, semi_it.next() ?? "", " \t");
        if (token.len == 0) continue;
        let q: f64 = 1.0;
        while (param := semi_it.next()) {
            const tp = std.mem.trim(u8, param, " \t");
            if (std.mem.startsWith(u8, tp, "q=") || std.mem.startsWith(u8, tp, "Q=")) {
                q = std.fmt.parseFloat(f64, tp[2..]) catch 0.0;
            }
        }
        if (std.mem.eql(u8, token, "*")) {
            wildcard_q = q;
        } else {
            try quals.append(allocator, QEntry{ name: token, q: q });
        }
    }

    for (spec of served) {
        let found_q: f64? = null;
        for (qe of quals.items) {
            if (std.ascii.eqlIgnoreCase(qe.name, spec.name)) {
                found_q = qe.q;
            }
        }
        const effective = found_q ?? wildcard_q ?? 0.0;
        if (effective > 0.0) {
            try out.append(allocator, spec);
        }
    }
    return out;
}

pub fn isDeniedDotPath(rel_path: []const u8, allow_all_dots: bool, allowed_dots: []const []const u8): bool {
    if (allow_all_dots) return false;
    let it = std.mem.splitScalar(u8, rel_path, '/');
    while (seg := it.next()) {
        if (seg.len == 0) continue;
        if (seg[0] == '.') {
            let permitted = false;
            for (ok of allowed_dots) {
                if (std.mem.eql(u8, seg, ok)) {
                    permitted = true;
                    break;
                }
            }
            if (!permitted) return true;
        }
    }
    return false;
}

pub fn hasPathTraversal(rel_path: []const u8): bool {
    if (std.mem.indexOfScalar(u8, rel_path, 0) != null) return true;
    if (std.mem.indexOfScalar(u8, rel_path, '\\') != null) return true;
    let it = std.mem.splitScalar(u8, rel_path, '/');
    while (seg := it.next()) {
        if (std.mem.eql(u8, seg, "..")) return true;
    }
    return false;
}

pub type RenderHtmlFn = *const fn (
    allocator: std.mem.Allocator,
    html: []const u8,
    filename: []const u8,
    req: *const ServerRequest,
): anyerror!ServerResponse;

const DEFAULT_ALLOWED_DOTFILES: [1][]const u8 = [".well-known"];

pub struct StaticOptions {
    pub dir: []const u8 = "public",
    pub allow_all_dotfiles: bool = false,
    pub allowed_dotfiles: []const []const u8 = &DEFAULT_ALLOWED_DOTFILES,
    pub precompressed_encodings: bool = true,
    pub last_modified: bool = true,
    pub etag: bool = true,
    pub ranges: bool = true,
    pub max_age: i64? = null,
    pub immutable: bool = false,
    pub render_html: RenderHtmlFn? = null,
}

fn extname(path: []const u8): []const u8 {
    const slash = std.mem.lastIndexOfScalar(u8, path, '/');
    let base: []const u8 = path;
    if (idx := slash) {
        base = path[idx + 1 ..];
    }
    const dot = std.mem.lastIndexOfScalar(u8, base, '.') ?? return "";
    if (dot == 0) return "";
    return base[dot..];
}

pub struct StaticServer {
    pub options: StaticOptions = StaticOptions{},

    pub static fn init(options: StaticOptions): StaticServer {
        return StaticServer{ options: options };
    }

    pub fn handle(allocator: std.mem.Allocator, req: *const ServerRequest): !ServerResponse? {
        const is_get = std.mem.eql(u8, req.method, "GET");
        const is_head = std.mem.eql(u8, req.method, "HEAD");
        if (!is_get && !is_head) return null;

        let parsed_url = FastURL.parse(allocator, req.url) catch return null;
        defer parsed_url.deinit(allocator);

        let raw_path = parsed_url.pathname;
        if (raw_path.len > 0 && raw_path[0] == '/') raw_path = raw_path[1..];
        const trailing_slash = raw_path.len > 0 && raw_path[raw_path.len - 1] == '/';
        while (raw_path.len > 0 && raw_path[raw_path.len - 1] == '/') {
            raw_path = raw_path[0 .. raw_path.len - 1];
        }

        const decoded = try percentDecode(allocator, raw_path);
        defer { unsafe { allocator.free(decoded); } }

        if (hasPathTraversal(decoded)) {
            return try ServerResponse.text(allocator, 400, "Bad Request");
        }

        let candidates = ManagedVec<[]u8>.init(allocator);
        defer {
            for (c of candidates.items) unsafe { allocator.free(c); }
            candidates.deinit();
        }

        if (decoded.len == 0) {
            try candidates.push(try unsafe { allocator.dupe(u8, "index.html") });
        } else if (trailing_slash) {
            try candidates.push(try std.fmt.allocPrint(allocator, "{s}/index.html", .{decoded}));
        } else if (extname(decoded).len == 0) {
            try candidates.push(try unsafe { allocator.dupe(u8, decoded) });
            try candidates.push(try std.fmt.allocPrint(allocator, "{s}.html", .{decoded}));
            try candidates.push(try std.fmt.allocPrint(allocator, "{s}/index.html", .{decoded}));
        } else {
            try candidates.push(try unsafe { allocator.dupe(u8, decoded) });
        }

        const cache_control = try buildCacheControl(allocator, _.options.max_age, _.options.immutable);
        defer { unsafe { allocator.free(cache_control); } }

        for (candidate of candidates.items) {
            if (isDeniedDotPath(candidate, _.options.allow_all_dotfiles, _.options.allowed_dotfiles)) continue;

            const path_parts: [2][]const u8 = [ _.options.dir, candidate ];
            const full_path = try std.fs.path.join(allocator, &path_parts);
            defer { unsafe { allocator.free(full_path); } }

            if (!exists(full_path) || isDirectory(full_path)) continue;
            const raw_size = statSize(full_path);
            if (raw_size < 0) continue;

            const mime = mimeTypeForExt(extname(full_path));
            const is_html = std.mem.eql(u8, mime, "text/html");
            const compressible = !is_html && isCompressibleMime(mime);

            const range_hdr = if (_.options.ranges && is_get) req.headers.get("range") else null;
            const has_range = range_hdr != null && std.mem.startsWith(u8, range_hdr.?, "bytes=");

            let serve_path: []const u8 = full_path;
            let variant_buf: []u8 = [];
            defer if (variant_buf.len > 0) unsafe { allocator.free(variant_buf); }
            let encoding: []const u8 = "";
            let file_size: u64 = @intCast(raw_size);
            let file_mtime_ns: i128 = 1700000000_000_000_000;

            if (compressible && !has_range && _.options.precompressed_encodings) {
                let accepted = try parseAcceptEncoding(
                    allocator,
                    req.headers.get("accept-encoding"),
                    &DEFAULT_ENCODING_SPECS,
                );
                defer accepted.deinit(allocator);
                for (spec of accepted.items) {
                    if (spec.ext.len == 0) continue;
                    const vp = try std.fmt.allocPrint(allocator, "{s}{s}", .{ full_path, spec.ext });
                    if (exists(vp) && !isDirectory(vp)) {
                        const vsz = statSize(vp);
                        if (vsz >= 0) {
                            variant_buf = vp;
                            serve_path = vp;
                            encoding = spec.name;
                            file_size = @intCast(vsz);
                            break;
                        }
                    }
                    unsafe { allocator.free(vp); }
                }
            }

            const file_content = readFileSync(serve_path);
            const file_bytes = try unsafe { allocator.dupe(u8, file_content) };
            file_size = file_bytes.len;
            errdefer { unsafe { allocator.free(file_bytes); } }

            if (is_html) {
                if (render_fn := _.options.render_html) {
                    let rendered = try render_fn(allocator, file_bytes, serve_path, req);
                    unsafe { allocator.free(file_bytes); }
                    if (is_head) {
                        if (rendered.owns_body && rendered.body.len > 0) {
                            unsafe { allocator.free(rendered.body); }
                            rendered.body = "";
                            rendered.owns_body = false;
                        }
                    }
                    return rendered;
                }
            }

            let resp = ServerResponse{
                status: 200,
                status_text: "OK",
            };
            errdefer resp.deinit(allocator);

            if (std.mem.startsWith(u8, mime, "text/")) {
                const ct = try std.fmt.allocPrint(allocator, "{s}; charset=utf-8", .{mime});
                defer { unsafe { allocator.free(ct); } }
                try resp.headers.set(allocator, "content-type", ct);
            } else {
                try resp.headers.set(allocator, "content-type", mime);
            }

            let len_buf: [32]u8 = undefined;
            const len_str = std.fmt.bufPrint(&len_buf, "{d}", .{file_size}) catch "0";
            try resp.headers.set(allocator, "content-length", len_str);

            if (encoding.len > 0) {
                try resp.headers.set(allocator, "content-encoding", encoding);
            }
            if (_.options.ranges && encoding.len == 0) {
                try resp.headers.set(allocator, "accept-ranges", "bytes");
            }
            if (_.options.precompressed_encodings && compressible) {
                try resp.headers.set(allocator, "vary", "Accept-Encoding");
            }
            if (cache_control.len > 0) {
                try resp.headers.set(allocator, "cache-control", cache_control);
            }

            const mtime_ms: i64 = @intCast(@divTrunc(file_mtime_ns, 1_000_000));
            const mtime_secs: i64 = @intCast(@divTrunc(file_mtime_ns, 1_000_000_000));

            let etag_val: []u8 = [];
            defer if (etag_val.len > 0) unsafe { allocator.free(etag_val); }
            if (_.options.etag) {
                etag_val = try computeETag(allocator, file_size, mtime_ms, encoding);
                try resp.headers.set(allocator, "etag", etag_val);
            }

            let last_mod_str: []u8 = [];
            defer if (last_mod_str.len > 0) unsafe { allocator.free(last_mod_str); }
            if (_.options.last_modified) {
                last_mod_str = try formatHttpDate(allocator, mtime_secs);
                try resp.headers.set(allocator, "last-modified", last_mod_str);
            }

            if (inm := req.headers.get("if-none-match")) {
                if (matchesIfNoneMatch(inm, etag_val)) {
                    unsafe { allocator.free(file_bytes); }
                    resp.status = 304;
                    resp.status_text = "Not Modified";
                    * = resp.headers.delete(allocator, "content-length");
                    * = resp.headers.delete(allocator, "content-type");
                    return resp;
                }
            }

            if (has_range) {
                const if_range = req.headers.get("if-range");
                const range_ok = if_range == null || matchesIfRange(if_range.?, last_mod_str);
                if (range_ok) {
                    const parsed_r = parseRange(range_hdr.?, file_bytes.len);
                    if (parsed_r.status == RangeStatus.Unsatisfiable) {
                        unsafe { allocator.free(file_bytes); }
                        resp.deinit(allocator);
                        let r416 = ServerResponse.empty(416);
                        errdefer r416.deinit(allocator);
                        const cr = try std.fmt.allocPrint(allocator, "bytes */{d}", .{file_bytes.len});
                        defer { unsafe { allocator.free(cr); } }
                        try r416.headers.set(allocator, "content-range", cr);
                        return r416;
                    }
                    if (parsed_r.status == RangeStatus.Satisfiable) {
                        const slice = file_bytes[parsed_r.range.start .. parsed_r.range.end + 1];
                        const partial = try unsafe { allocator.dupe(u8, slice) };
                        unsafe { allocator.free(file_bytes); }
                        resp.status = 206;
                        resp.status_text = "Partial Content";
                        resp.body = partial;
                        resp.owns_body = true;
                        const cr = try std.fmt.allocPrint(allocator, "bytes {d}-{d}/{d}", .{
                            parsed_r.range.start,
                            parsed_r.range.end,
                            file_size,
                        });
                        defer { unsafe { allocator.free(cr); } }
                        try resp.headers.set(allocator, "content-range", cr);
                        let cl_buf: [32]u8 = undefined;
                        const cl_str = std.fmt.bufPrint(&cl_buf, "{d}", .{partial.len}) catch "0";
                        try resp.headers.set(allocator, "content-length", cl_str);
                        return resp;
                    }
                }
            }

            if (is_head) {
                unsafe { allocator.free(file_bytes); }
                return resp;
            }
            resp.body = file_bytes;
            resp.owns_body = true;
            return resp;
        }
        return null;
    }
}
