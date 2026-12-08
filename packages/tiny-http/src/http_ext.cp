// packages/tiny-http/src/http_ext.cp — HTTP/1.1 HeaderList, URL/Query, Range, Accept-Encoding, Cookie, Date parser, and ServerStats

const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";
import {
    MAX_HEADERS_PER_MSG,
    TinyHttpError,
    Header,
    parseUsizeStrict,
} from "./common.cp";
import { ByteBuffer } from "./util_readers.cp";

/// Managed collection of HTTP headers with case-insensitive lookup, replacement, and removal.
pub struct HeaderList {
    pub alloc: std.mem.Allocator;
    pub items: [MAX_HEADERS_PER_MSG]Header = undefined;
    pub len: usize = 0;

    pub static fn init(alloc: std.mem.Allocator): HeaderList {
        return HeaderList { alloc: alloc, len: 0 };
    }

    /// Append a new header without removing existing headers of the same name.
    pub fn append(*_, field_name: []const u8, value: []const u8): !void {
        if (_.len >= MAX_HEADERS_PER_MSG) return TinyHttpError.TooManyHeaders;
        const h = try Header.fromBytes(_.alloc, field_name, value);
        _.items[_.len] = h;
        _.len += 1;
    }

    /// Replace all existing headers matching `field_name` (case-insensitive) with a single header.
    pub fn set(*_, field_name: []const u8, value: []const u8): !void {
        * = _.removeAll(field_name);
        try _.append(field_name, value);
    }

    /// Return the first header value matching `field_name` (case-insensitive).
    pub fn get(field_name: []const u8): ([]const u8)? {
        for (i of 0.._.len) {
            if (_.items[i].field.equiv(field_name)) return _.items[i].value;
        }
        return null;
    }

    /// Return true if any header matches `field_name` (case-insensitive).
    pub fn contains(field_name: []const u8): bool {
        return _.get(field_name) != null;
    }

    /// Count how many headers match `field_name` (case-insensitive).
    pub fn countMatching(field_name: []const u8): usize {
        let n: usize = 0;
        for (i of 0.._.len) {
            if (_.items[i].field.equiv(field_name)) n += 1;
        }
        return n;
    }

    /// Remove all headers matching `field_name` (case-insensitive), returning the number removed.
    pub fn removeAll(*_, field_name: []const u8): usize {
        let write_idx: usize = 0;
        let removed: usize = 0;
        for (i of 0.._.len) {
            if (_.items[i].field.equiv(field_name)) {
                _.items[i].deinit(_.alloc);
                removed += 1;
            } else {
                if (write_idx != @as(usize, @intCast(i))) {
                    _.items[write_idx] = _.items[i];
                }
                write_idx += 1;
            }
        }
        _.len = write_idx;
        return removed;
    }

    /// Serialize all headers in `"Name: Value\r\n"` format into `dst`.
    pub fn writeTo(dst: *ByteBuffer): !void {
        for (i of 0.._.len) {
            try dst.appendSlice(_.items[i].field.asStr());
            try dst.appendSlice(": ");
            try dst.appendSlice(_.items[i].value);
            try dst.appendSlice("\r\n");
        }
    }

    pub fn deinit(*_) {
        for (i of 0.._.len) {
            _.items[i].deinit(_.alloc);
        }
        _.len = 0;
    }
}

/// Split a request target URL into `(path, query_or_null)`.
pub struct PathAndQuery {
    pub path: []const u8;
    pub query: ([]const u8)?;
}

pub fn splitPathAndQuery(target: []const u8): PathAndQuery {
    if (q := std.mem.indexOfScalar(u8, target, '?')) {
        return PathAndQuery {
            path: target[0..q],
            query: target[(q + 1)..],
        };
    }
    return PathAndQuery { path: target, query: null };
}

fn hexVal(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

/// Percent-decode a URL path or query component (with optional `+` -> space for query strings).
pub fn percentDecode(alloc: std.mem.Allocator, raw: []const u8, plus_as_space: bool): ![]u8 {
    let out = ByteBuffer.init(alloc);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < raw.len) {
        if (raw[i] == '%' and i + 2 < raw.len) {
            const hi_opt = hexVal(raw[i + 1]);
            const lo_opt = hexVal(raw[i + 2]);
            if (hi_opt != null and lo_opt != null) {
                try out.appendByte((hi_opt.? << 4) | lo_opt.?);
                i += 3;
                continue;
            }
        }
        if (plus_as_space and raw[i] == '+') {
            try out.appendByte(' ');
        } else {
            try out.appendByte(raw[i]);
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Look up a query parameter by key in a raw query string `"a=1&b=hello%20world"`.
pub fn findQueryParam(query: []const u8, key: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos <= query.len) {
        const amp = std.mem.indexOfScalarPos(u8, query, pos, '&') orelse query.len;
        const pair = query[pos..amp];
        if (pair.len > 0) {
            if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                if (std.mem.eql(u8, pair[0..eq], key)) {
                    return pair[(eq + 1)..];
                }
            } else if (std.mem.eql(u8, pair, key)) {
                return "";
            }
        }
        if (amp >= query.len) break;
        pos = amp + 1;
    }
    return null;
}

/// Parsed HTTP `Range: bytes=...` single byte-range specification.
pub struct ByteRange {
    pub start: usize;
    pub end_inclusive: usize;

    pub fn length(): usize {
        if (_.end_inclusive < _.start) return 0;
        return (_.end_inclusive - _.start) + 1;
    }

    /// Format as an HTTP `Content-Range: bytes start-end/total` header value.
    pub fn formatContentRange(alloc: std.mem.Allocator, total_len: usize): ![]u8 {
        return std.fmt.allocPrint(
            alloc,
            "bytes {d}-{d}/{d}",
            .{ _.start, _.end_inclusive, total_len },
        ) catch return TinyHttpError.OutOfMemory;
    }
}

/// Parse an RFC 7233 `Range: bytes=...` header value against a resource of size `total_len`.
/// Supports `bytes=start-end`, `bytes=start-`, and suffix `bytes=-suffix_len`.
pub fn parseByteRange(header_val: []const u8, total_len: usize): ByteRange? {
    if (total_len == 0) return null;
    const s = trim(header_val);
    if (s.len < 6 or !eqIgnoreCase(s[0..6], "bytes=")) return null;
    const spec_all = trim(s[6..]);
    // Take first range if comma-separated
    const comma = std.mem.indexOfScalar(u8, spec_all, ',') orelse spec_all.len;
    const spec = trim(spec_all[0..comma]);
    const dash = std.mem.indexOfScalar(u8, spec, '-') orelse return null;
    const left = trim(spec[0..dash]);
    const right = trim(spec[(dash + 1)..]);

    if (left.len == 0) {
        // Suffix range: `-N`
        if (right.len == 0) return null;
        const suffix = parseUsizeStrict(right) catch return null;
        if (suffix == 0) return null;
        const start = if (suffix >= total_len) 0 else (total_len - suffix);
        return ByteRange { start: start, end_inclusive: total_len - 1 };
    }

    const start = parseUsizeStrict(left) catch return null;
    if (start >= total_len) return null;
    if (right.len == 0) {
        return ByteRange { start: start, end_inclusive: total_len - 1 };
    }
    let end = parseUsizeStrict(right) catch return null;
    if (end < start) return null;
    if (end >= total_len) end = total_len - 1;
    return ByteRange { start: start, end_inclusive: end };
}

/// Supported content-coding tokens for `Accept-Encoding` negotiation.
pub enum ContentEncoding {
    Identity,
    Gzip,
    Deflate,
    Brotli,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Identity => "identity",
            .Gzip => "gzip",
            .Deflate => "deflate",
            .Brotli => "br",
        };
    }
}

/// Parse an `Accept-Encoding` header and pick the preferred supported encoding (`br` > `gzip` > `deflate` > `identity`).
pub fn negotiateContentEncoding(accept_hdr: []const u8): ContentEncoding {
    let allow_br = false;
    let allow_gzip = false;
    let allow_deflate = false;

    let pos: usize = 0;
    while (pos <= accept_hdr.len) {
        const comma = std.mem.indexOfScalarPos(u8, accept_hdr, pos, ',') orelse accept_hdr.len;
        const item = trim(accept_hdr[pos..comma]);
        if (item.len > 0) {
            const semi = std.mem.indexOfScalar(u8, item, ';') orelse item.len;
            const tok = trim(item[0..semi]);
            let rejected = false;
            if (semi < item.len) {
                const params = trim(item[(semi + 1)..]);
                if (std.mem.indexOf(u8, params, "q=0") != null and std.mem.indexOf(u8, params, "q=0.") == null) {
                    rejected = true;
                }
            }
            if (!rejected) {
                if (eqIgnoreCase(tok, "br")) allow_br = true;
                if (eqIgnoreCase(tok, "gzip") or eqIgnoreCase(tok, "x-gzip")) allow_gzip = true;
                if (eqIgnoreCase(tok, "deflate")) allow_deflate = true;
            }
        }
        if (comma >= accept_hdr.len) break;
        pos = comma + 1;
    }

    if (allow_br) return ContentEncoding.Brotli;
    if (allow_gzip) return ContentEncoding.Gzip;
    if (allow_deflate) return ContentEncoding.Deflate;
    return ContentEncoding.Identity;
}

/// Look up a named cookie value in an RFC 6265 `Cookie: a=1; b=2` request header.
pub fn findCookie(cookie_header: []const u8, cookie_name: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos <= cookie_header.len) {
        const semi = std.mem.indexOfScalarPos(u8, cookie_header, pos, ';') orelse cookie_header.len;
        const pair = trim(cookie_header[pos..semi]);
        if (pair.len > 0) {
            if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                const k = trim(pair[0..eq]);
                const v = trim(pair[(eq + 1)..]);
                if (std.mem.eql(u8, k, cookie_name)) {
                    return v;
                }
            }
        }
        if (semi >= cookie_header.len) break;
        pos = semi + 1;
    }
    return null;
}

/// Parsed UTC date-time components from an RFC 7231 IMF-fixdate header (`"Thu, 01 Jan 1970 00:00:00 GMT"`).
pub struct HttpDateParts {
    pub year: u16;
    pub month: u8;
    pub day: u8;
    pub hour: u8;
    pub minute: u8;
    pub second: u8;
}

fn parseMonthAbbrev(m: []const u8): u8? {
    if (eqIgnoreCase(m, "Jan")) return 1;
    if (eqIgnoreCase(m, "Feb")) return 2;
    if (eqIgnoreCase(m, "Mar")) return 3;
    if (eqIgnoreCase(m, "Apr")) return 4;
    if (eqIgnoreCase(m, "May")) return 5;
    if (eqIgnoreCase(m, "Jun")) return 6;
    if (eqIgnoreCase(m, "Jul")) return 7;
    if (eqIgnoreCase(m, "Aug")) return 8;
    if (eqIgnoreCase(m, "Sep")) return 9;
    if (eqIgnoreCase(m, "Oct")) return 10;
    if (eqIgnoreCase(m, "Nov")) return 11;
    if (eqIgnoreCase(m, "Dec")) return 12;
    return null;
}

/// Parse an RFC 7231 IMF-fixdate string `"Day, DD Mon YYYY HH:MM:SS GMT"`.
pub fn parseHttpDate(raw: []const u8): HttpDateParts? {
    const s = trim(raw);
    // Minimum length: "Thu, 01 Jan 1970 00:00:00 GMT" == 29 bytes
    if (s.len != 29) return null;
    if (s[3] != ',' or s[4] != ' ' or s[7] != ' ' or s[11] != ' ' or s[16] != ' ') return null;
    if (s[19] != ':' or s[22] != ':' or s[25] != ' ') return null;
    if (!eqIgnoreCase(s[26..29], "GMT")) return null;

    const day = std.fmt.parseInt(u8, s[5..7], 10) catch return null;
    const month = parseMonthAbbrev(s[8..11]) orelse return null;
    const year = std.fmt.parseInt(u16, s[12..16], 10) catch return null;
    const hour = std.fmt.parseInt(u8, s[17..19], 10) catch return null;
    const minute = std.fmt.parseInt(u8, s[20..22], 10) catch return null;
    const second = std.fmt.parseInt(u8, s[23..25], 10) catch return null;

    if (day < 1 or day > 31 or hour > 23 or minute > 59 or second > 60) return null;
    return HttpDateParts {
        year: year,
        month: month,
        day: day,
        hour: hour,
        minute: minute,
        second: second,
    };
}

/// Atomic runtime metrics for a `tiny-http` server instance.
pub struct ServerStats {
    pub connections_accepted: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
    pub requests_served: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
    pub keep_alive_reuses: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
    pub parse_errors: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
    pub bytes_received: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);
    pub bytes_sent: std.atomic.Value(u64) = std.atomic.Value(u64).init(0);

    pub static fn init(): ServerStats {
        return ServerStats {};
    }

    pub fn recordConnection(*_) { * = _.connections_accepted.fetchAdd(1, .monotonic); }
    pub fn recordRequest(*_) { * = _.requests_served.fetchAdd(1, .monotonic); }
    pub fn recordKeepAliveReuse(*_) { * = _.keep_alive_reuses.fetchAdd(1, .monotonic); }
    pub fn recordParseError(*_) { * = _.parse_errors.fetchAdd(1, .monotonic); }
    pub fn addBytesReceived(*_, n: u64) { * = _.bytes_received.fetchAdd(n, .monotonic); }
    pub fn addBytesSent(*_, n: u64) { * = _.bytes_sent.fetchAdd(n, .monotonic); }

    pub fn snapshotRequests(): u64 { return _.requests_served.load(.monotonic); }
    pub fn snapshotConnections(): u64 { return _.connections_accepted.load(.monotonic); }
}

/// Extract the MIME content-type from a file extension for static file serving.
pub fn guessContentType(path: []const u8): []const u8 {
    const dot = std.mem.lastIndexOfScalar(u8, path, '.') orelse return "application/octet-stream";
    const ext = path[(dot + 1)..];
    if (eqIgnoreCase(ext, "html") or eqIgnoreCase(ext, "htm")) return "text/html; charset=UTF-8";
    if (eqIgnoreCase(ext, "css")) return "text/css; charset=UTF-8";
    if (eqIgnoreCase(ext, "js") or eqIgnoreCase(ext, "mjs")) return "application/javascript; charset=UTF-8";
    if (eqIgnoreCase(ext, "json")) return "application/json; charset=UTF-8";
    if (eqIgnoreCase(ext, "txt")) return "text/plain; charset=UTF-8";
    if (eqIgnoreCase(ext, "xml")) return "application/xml; charset=UTF-8";
    if (eqIgnoreCase(ext, "svg")) return "image/svg+xml";
    if (eqIgnoreCase(ext, "png")) return "image/png";
    if (eqIgnoreCase(ext, "jpg") or eqIgnoreCase(ext, "jpeg")) return "image/jpeg";
    if (eqIgnoreCase(ext, "gif")) return "image/gif";
    if (eqIgnoreCase(ext, "webp")) return "image/webp";
    if (eqIgnoreCase(ext, "ico")) return "image/x-icon";
    if (eqIgnoreCase(ext, "wasm")) return "application/wasm";
    if (eqIgnoreCase(ext, "pdf")) return "application/pdf";
    return "application/octet-stream";
}
