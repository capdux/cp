// Source: npm/http-parser-js@0.5.10 (https://github.com/creationix/http-parser-js, MIT) | Upstream LOC: 470 -> CP LOC: 468 (99.6%)
const std = @import("std");

pub const ENCODING: []const u8 = "ascii";
pub const DEFAULT_MAX_HEADER_SIZE: usize = 80 * 1024;
pub const kOnHeaders: u8 = 1;
pub const kOnHeadersComplete: u8 = 2;
pub const kOnBody: u8 = 3;
pub const kOnMessageComplete: u8 = 4;
pub const kOnExecute: u8 = 99;
pub const METHOD_CONNECT: i32 = 5;

pub const methods: [34][]const u8 = .{
    "DELETE", "GET", "HEAD", "POST", "PUT", "CONNECT", "OPTIONS", "TRACE",
    "COPY", "LOCK", "MKCOL", "MOVE", "PROPFIND", "PROPPATCH", "SEARCH", "UNLOCK",
    "BIND", "REBIND", "UNBIND", "ACL", "REPORT", "MKACTIVITY", "CHECKOUT", "MERGE",
    "M-SEARCH", "NOTIFY", "SUBSCRIBE", "UNSUBSCRIBE", "PATCH", "PURGE", "MKCALENDAR", "LINK",
    "UNLINK", "SOURCE",
};

pub fn methodIndex(name: []const u8) -> i32 {
    let i: usize = 0;
    while (i < methods.len) {
        if (std.mem.eql(u8, methods[i], name)) return @as(i32, @intCast(i));
        i += 1;
    }
    return -1;
}

pub fn methodName(idx: usize) -> ([]const u8)? {
    return if (idx < methods.len) methods[idx] else null;
}

pub enum ParserType { REQUEST, RESPONSE }
pub enum ParserState {
    REQUEST_LINE, RESPONSE_LINE, HEADER,
    BODY_CHUNKHEAD, BODY_CHUNK, BODY_CHUNKEMPTYLINE, BODY_CHUNKTRAILERS,
    BODY_RAW, BODY_SIZED,
}

pub const ParseError = error{
    HPE_LF_EXPECTED, HPE_INVALID_CONSTANT, HPE_UNEXPECTED_CONTENT_LENGTH,
    InvalidRequestMethod, MaxHeaderSizeExceeded, InvalidStateForEOF,
    ExpectedEmptyLine, InvalidParserType, OutOfMemory,
};

pub fn parseErrorCode(code: []const u8) -> ParseError {
    if (std.mem.eql(u8, code, "HPE_LF_EXPECTED")) return ParseError.HPE_LF_EXPECTED;
    if (std.mem.eql(u8, code, "HPE_UNEXPECTED_CONTENT_LENGTH")) return ParseError.HPE_UNEXPECTED_CONTENT_LENGTH;
    return ParseError.HPE_INVALID_CONSTANT;
}

pub struct HeaderInfo {
    pub headers: std.ArrayListUnmanaged([]u8) = .empty,
    pub upgrade: bool = false,
    pub method: i32 = -1,
    pub methodName: ([]u8)? = null,
    pub url: ([]u8)? = null,
    pub versionMajor: u16 = 0,
    pub versionMinor: u16 = 0,
    pub statusCode: u16 = 0,
    pub statusMessage: ([]u8)? = null,
    pub shouldKeepAlive: bool = false,

    pub static fn initEmpty() -> HeaderInfo { return HeaderInfo{}; }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (h of _.headers.items) unsafe { allocator.free(h); }
        _.headers.deinit(allocator);
        if (m := _.methodName) { unsafe { allocator.free(m); } _.methodName = null; }
        if (u := _.url) { unsafe { allocator.free(u); } _.url = null; }
        if (s := _.statusMessage) { unsafe { allocator.free(s); } _.statusMessage = null; }
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        _.deinit(allocator);
        _.* = HeaderInfo{};
    }
}

pub type OnHeadersCallback = *const fn (*anyopaque?, []const []u8, []const u8) void;
pub type OnHeadersCompleteCallback = *const fn (*anyopaque?, *const HeaderInfo) u8;
pub type OnBodyCallback = *const fn (*anyopaque?, []const u8, usize, usize) void;
pub type OnMessageCompleteCallback = *const fn (*anyopaque?) void;

struct RequestLineMatch { method: []const u8, url: []const u8, versionMajor: u16, versionMinor: u16 }
struct ResponseLineMatch { versionMajor: u16, versionMinor: u16, statusCode: u16, statusMessage: []const u8 }
struct HeaderLineMatch { name: []const u8, value: []const u8 }

fn matchRequestLine(line: []const u8) -> RequestLineMatch? {
    let pos: usize = 0;
    while (pos < line.len and ((line[pos] >= 'A' and line[pos] <= 'Z') or line[pos] == '-')) pos += 1;
    if (pos == 0 or pos >= line.len or line[pos] != ' ') return null;
    const method_slice = line[0..pos];
    pos += 1;
    const url_start = pos;
    while (pos < line.len and line[pos] != ' ') pos += 1;
    if (pos == url_start or pos >= line.len or line[pos] != ' ') return null;
    const url_slice = line[url_start..pos];
    pos += 1;
    if (line.len - pos != 8 or !std.mem.eql(u8, line[pos .. pos + 5], "HTTP/")) return null;
    const maj = line[pos + 5];
    const min = line[pos + 7];
    if (!std.ascii.isDigit(maj) or line[pos + 6] != '.' or !std.ascii.isDigit(min)) return null;
    return RequestLineMatch{
        .method = method_slice, .url = url_slice,
        .versionMajor = @as(u16, maj - '0'), .versionMinor = @as(u16, min - '0'),
    };
}

fn matchResponseLine(line: []const u8) -> ResponseLineMatch? {
    if (line.len < 12 or !std.mem.eql(u8, line[0..5], "HTTP/")) return null;
    if (!std.ascii.isDigit(line[5]) or line[6] != '.' or !std.ascii.isDigit(line[7]) or line[8] != ' ') return null;
    const status_code = std.fmt.parseInt(u16, line[9..12], 10) catch return null;
    const msg_start: usize = if (12 < line.len and line[12] == ' ') 13 else 12;
    return ResponseLineMatch{
        .versionMajor = @as(u16, line[5] - '0'), .versionMinor = @as(u16, line[7] - '0'),
        .statusCode = status_code, .statusMessage = line[msg_start..],
    };
}

fn matchHeaderLine(line: []const u8) -> HeaderLineMatch? {
    const colon = std.mem.indexOfScalar(u8, line, ':') orelse return null;
    if (colon == 0 or std.mem.indexOfAny(u8, line[0..colon], " \t") != null) return null;
    return HeaderLineMatch{ .name = line[0..colon], .value = std.mem.trim(u8, line[colon + 1 ..], " \t") };
}

fn matchHeaderContinue(line: []const u8) -> ([]const u8)? {
    if (line.len == 0 or (line[0] != ' ' and line[0] != '\t')) return null;
    const trimmed = std.mem.trim(u8, line, " \t");
    return if (trimmed.len > 0) trimmed else null;
}

fn parseJsHexInt(s: []const u8) -> i64 {
    let t = std.mem.trimStart(u8, s, " \t");
    if (t.len >= 2 and t[0] == '0' and (t[1] == 'x' or t[1] == 'X')) t = t[2..];
    let acc: i64 = 0;
    for (ch of t) {
        const d = std.fmt.charToDigit(ch, 16) catch break;
        acc = acc * 16 + @as(i64, d);
    }
    return acc;
}

fn parseJsDecimalInt(s: []const u8) -> i64? {
    const t = std.mem.trim(u8, s, " \t");
    if (t.len == 0) return 0;
    return std.fmt.parseInt(i64, t, 10) catch null;
}

pub struct HTTPParser {
    allocator: std.mem.Allocator,
    pub parser_type: ParserType,
    pub state: ParserState,
    pub info: HeaderInfo = HeaderInfo{},
    pub trailers: std.ArrayListUnmanaged([]u8) = .empty,
    pub line: std.ArrayListUnmanaged(u8) = .empty,
    pub isChunked: bool = false,
    pub connection: std.ArrayListUnmanaged(u8) = .empty,
    pub headerSize: usize = 0,
    pub maxHeaderSize: usize = DEFAULT_MAX_HEADER_SIZE,
    pub body_bytes: i64? = null,
    pub isUserCall: bool = false,
    pub hadError: bool = false,
    pub compatMode0_11: bool = false,
    chunk: ([]const u8)? = null,
    offset: usize = 0,
    end: usize = 0,
    pub ctx: *anyopaque? = null,
    pub onHeaders: OnHeadersCallback? = null,
    pub onHeadersComplete: OnHeadersCompleteCallback? = null,
    pub onBody: OnBodyCallback? = null,
    pub onMessageComplete: OnMessageCompleteCallback? = null,

    pub static fn init(allocator: std.mem.Allocator, kind: ParserType) -> HTTPParser {
        return HTTPParser{
            .allocator = allocator,
            .parser_type = kind,
            .state = if (kind == .REQUEST) .REQUEST_LINE else .RESPONSE_LINE,
        };
    }

    pub fn deinit(*_) {
        _.info.deinit(_.allocator);
        for (t of _.trailers.items) unsafe { _.allocator.free(t); }
        _.trailers.deinit(_.allocator);
        _.line.deinit(_.allocator);
        _.connection.deinit(_.allocator);
    }

    pub fn initialize(*_, kind: ParserType) {
        _.parser_type = kind;
        _.state = if (kind == .REQUEST) .REQUEST_LINE else .RESPONSE_LINE;
        _.info.clear(_.allocator);
        for (t of _.trailers.items) unsafe { _.allocator.free(t); }
        _.trailers.clearRetainingCapacity();
        _.line.clearRetainingCapacity();
        _.isChunked = false;
        _.connection.clearRetainingCapacity();
        _.headerSize = 0;
        _.body_bytes = null;
        _.isUserCall = false;
        _.hadError = false;
    }

    pub fn reinitialize(*_, kind: ParserType) { _.initialize(kind); }
    pub fn close(*_) {}
    pub fn pause(*_) {}
    pub fn resumeParsing(*_) {}
    pub fn remove(*_) {}
    pub fn free(*_) {}
    pub fn consume(*_) {}
    pub fn unconsume(*_) {}
    pub fn getCurrentBuffer() -> ([]const u8)? { return _.chunk; }
    pub fn getAsyncId() -> u64 { return 0; }

    fn isHeaderState() -> bool { return _.state == .REQUEST_LINE or _.state == .RESPONSE_LINE or _.state == .HEADER; }
    fn isFinishAllowed() -> bool { return _.state == .REQUEST_LINE or _.state == .RESPONSE_LINE or _.state == .BODY_RAW; }

    pub fn execute(*_, data: []const u8, start_opt: usize?, length_opt: usize?) -> !usize {
        const start = start_opt orelse 0;
        const length = length_opt orelse (if (start <= data.len) data.len - start else 0);
        _.chunk = data;
        _.offset = start;
        const end_pos = start + length;
        _.end = end_pos;

        while (_.offset < end_pos) {
            const should_break = _.stepState() catch |e| {
                _.chunk = null;
                _.hadError = true;
                return e;
            };
            if (should_break) break;
        }

        _.chunk = null;
        const consumed = _.offset - start;
        if (_.isHeaderState()) {
            _.headerSize += consumed;
            const limit = if (_.maxHeaderSize > 0) _.maxHeaderSize else DEFAULT_MAX_HEADER_SIZE;
            if (_.headerSize > limit) {
                _.hadError = true;
                return ParseError.MaxHeaderSizeExceeded;
            }
        }
        return consumed;
    }

    pub fn finish(*_) -> !void {
        if (_.hadError) return;
        if (!_.isFinishAllowed()) return ParseError.InvalidStateForEOF;
        if (_.state == .BODY_RAW) _.invokeOnMessageComplete();
    }

    pub fn nextRequest(*_) {
        _.invokeOnMessageComplete();
        _.reinitialize(_.parser_type);
    }

    fn invokeOnHeaders(*_, hdrs: []const []u8, url: []const u8) {
        if (cb := _.onHeaders) { _.isUserCall = true; cb(_.ctx, hdrs, url); _.isUserCall = false; }
    }
    fn invokeOnHeadersComplete(*_) -> u8 {
        if (cb := _.onHeadersComplete) {
            _.isUserCall = true;
            const ret = cb(_.ctx, &_.info);
            _.isUserCall = false;
            return ret;
        }
        return 0;
    }
    fn invokeOnBody(*_, slice: []const u8) {
        if (cb := _.onBody) { _.isUserCall = true; cb(_.ctx, slice, 0, slice.len); _.isUserCall = false; }
    }
    fn invokeOnMessageComplete(*_) {
        if (cb := _.onMessageComplete) { _.isUserCall = true; cb(_.ctx); _.isUserCall = false; }
    }

    pub fn consumeLine(*_) -> !([]u8)? {
        const data = _.chunk.?;
        if (nl := std.mem.indexOfScalarPos(u8, data[0.._.end], _.offset, '\n')) {
            try _.line.appendSlice(_.allocator, data[_.offset..nl]);
            if (_.line.items.len > 0 and _.line.items[_.line.items.len - 1] == '\r') _.line.items.len -= 1;
            const out = try unsafe { _.allocator.dupe(u8, _.line.items) };
            _.line.clearRetainingCapacity();
            _.offset = nl + 1;
            return out;
        }
        try _.line.appendSlice(_.allocator, data[_.offset.._.end]);
        _.offset = _.end;
        return null;
    }

    pub fn parseHeader(*_, line_str: []const u8, target_headers: *std.ArrayListUnmanaged([]u8)) -> !void {
        if (std.mem.indexOfScalar(u8, line_str, '\r') != null) return ParseError.HPE_LF_EXPECTED;
        if (m := matchHeaderLine(line_str)) {
            const k = try unsafe { _.allocator.dupe(u8, m.name) };
            errdefer { unsafe { _.allocator.free(k); } }
            const v = try unsafe { _.allocator.dupe(u8, m.value) };
            errdefer { unsafe { _.allocator.free(v); } }
            try target_headers.append(_.allocator, k);
            try target_headers.append(_.allocator, v);
        } else if (cont := matchHeaderContinue(line_str)) {
            if (target_headers.items.len > 0) {
                const last_idx = target_headers.items.len - 1;
                const prev = target_headers.items[last_idx];
                const joined = if (prev.len > 0) try std.fmt.allocPrint(_.allocator, "{s} {s}", .{ prev, cont }) else try unsafe { _.allocator.dupe(u8, cont) };
                unsafe { _.allocator.free(prev); }
                target_headers.items[last_idx] = joined;
            }
        }
    }

    pub fn shouldKeepAlive() -> bool {
        if (_.info.versionMajor > 0 and _.info.versionMinor > 0) {
            if (std.mem.indexOf(u8, _.connection.items, "close") != null) return false;
        } else if (std.mem.indexOf(u8, _.connection.items, "keep-alive") == null) {
            return false;
        }
        return _.body_bytes != null or _.isChunked;
    }

    fn stepState(*_) -> !bool {
        return switch (_.state) {
            .REQUEST_LINE => try _.handleRequestLine(),
            .RESPONSE_LINE => try _.handleResponseLine(),
            .HEADER => try _.handleHeader(),
            .BODY_CHUNKHEAD => try _.handleBodyChunkHead(),
            .BODY_CHUNK => _.consumeSizedBody(.BODY_CHUNKEMPTYLINE),
            .BODY_CHUNKEMPTYLINE => try _.handleBodyChunkEmptyLine(),
            .BODY_CHUNKTRAILERS => try _.handleBodyChunkTrailers(),
            .BODY_RAW => { _.invokeOnBody(_.chunk.?[_.offset.._.end]); _.offset = _.end; return false; },
            .BODY_SIZED => _.consumeSizedBody(null),
        };
    }

    fn consumeSizedBody(*_, next_state: ParserState?) -> bool {
        const len = @min(_.end - _.offset, @as(usize, @intCast(_.body_bytes.?)));
        _.invokeOnBody(_.chunk.?[_.offset .. _.offset + len]);
        _.offset += len;
        _.body_bytes = _.body_bytes.? - @as(i64, @intCast(len));
        if (_.body_bytes.? == 0) {
            if (st := next_state) _.state = st else _.nextRequest();
        }
        return false;
    }

    fn handleRequestLine(*_) -> !bool {
        const line_str = (try _.consumeLine()) orelse return false;
        defer { unsafe { _.allocator.free(line_str); } }
        if (line_str.len == 0) return false;
        const m = matchRequestLine(line_str) orelse return ParseError.HPE_INVALID_CONSTANT;
        const idx = methodIndex(m.method);
        if (idx == -1) return ParseError.InvalidRequestMethod;
        _.info.method = idx;
        _.info.methodName = try unsafe { _.allocator.dupe(u8, m.method) };
        _.info.url = try unsafe { _.allocator.dupe(u8, m.url) };
        _.info.versionMajor = m.versionMajor;
        _.info.versionMinor = m.versionMinor;
        _.body_bytes = 0;
        _.state = .HEADER;
        return false;
    }

    fn handleResponseLine(*_) -> !bool {
        const line_str = (try _.consumeLine()) orelse return false;
        defer { unsafe { _.allocator.free(line_str); } }
        if (line_str.len == 0) return false;
        const m = matchResponseLine(line_str) orelse return ParseError.HPE_INVALID_CONSTANT;
        _.info.versionMajor = m.versionMajor;
        _.info.versionMinor = m.versionMinor;
        _.info.statusCode = m.statusCode;
        _.info.statusMessage = try unsafe { _.allocator.dupe(u8, m.statusMessage) };
        if ((m.statusCode / 100) == 1 or m.statusCode == 204 or m.statusCode == 304) _.body_bytes = 0;
        _.state = .HEADER;
        return false;
    }

    fn handleHeader(*_) -> !bool {
        const line_str = (try _.consumeLine()) orelse return false;
        defer { unsafe { _.allocator.free(line_str); } }
        if (line_str.len > 0) {
            try _.parseHeader(line_str, &_.info.headers);
            return false;
        }

        let hasContentLength = false;
        let hasUpgradeHeader = false;
        let i: usize = 0;
        while (i + 1 < _.info.headers.items.len) {
            const name = _.info.headers.items[i];
            const val = _.info.headers.items[i + 1];
            if (std.ascii.eqlIgnoreCase(name, "transfer-encoding")) {
                _.isChunked = std.ascii.eqlIgnoreCase(val, "chunked");
            } else if (std.ascii.eqlIgnoreCase(name, "content-length")) {
                const cur_val = parseJsDecimalInt(val) orelse -1;
                if (hasContentLength) {
                    if (_.body_bytes == null or cur_val != _.body_bytes.?) return ParseError.HPE_UNEXPECTED_CONTENT_LENGTH;
                } else {
                    hasContentLength = true;
                    _.body_bytes = cur_val;
                }
            } else if (std.ascii.eqlIgnoreCase(name, "connection")) {
                for (ch of val) try _.connection.append(_.allocator, std.ascii.toLower(ch));
            } else if (std.ascii.eqlIgnoreCase(name, "upgrade")) {
                hasUpgradeHeader = true;
            }
            i += 2;
        }

        if (_.isChunked and hasContentLength) { hasContentLength = false; _.body_bytes = null; }
        if (hasUpgradeHeader and std.mem.indexOf(u8, _.connection.items, "upgrade") != null) {
            _.info.upgrade = (_.parser_type == .REQUEST) or (_.info.statusCode == 101);
        } else {
            _.info.upgrade = (_.info.method == METHOD_CONNECT);
        }
        if (_.isChunked and _.info.upgrade) _.isChunked = false;

        _.info.shouldKeepAlive = _.shouldKeepAlive();
        const skipBody = _.invokeOnHeadersComplete();

        if (skipBody == 2) {
            _.nextRequest();
            return true;
        } else if (_.isChunked and skipBody == 0) {
            _.state = .BODY_CHUNKHEAD;
        } else if (skipBody != 0 or (_.body_bytes != null and _.body_bytes.? == 0)) {
            const was_upgrade = _.info.upgrade;
            _.nextRequest();
            return was_upgrade;
        } else if (_.body_bytes == null) {
            _.state = .BODY_RAW;
        } else {
            _.state = .BODY_SIZED;
        }
        return false;
    }

    fn handleBodyChunkHead(*_) -> !bool {
        const line_str = (try _.consumeLine()) orelse return false;
        defer { unsafe { _.allocator.free(line_str); } }
        const sz = parseJsHexInt(line_str);
        _.body_bytes = sz;
        _.state = if (sz == 0) .BODY_CHUNKTRAILERS else .BODY_CHUNK;
        return false;
    }

    fn handleBodyChunkEmptyLine(*_) -> !bool {
        const line_str = (try _.consumeLine()) orelse return false;
        defer { unsafe { _.allocator.free(line_str); } }
        if (line_str.len != 0) return ParseError.ExpectedEmptyLine;
        _.state = .BODY_CHUNKHEAD;
        return false;
    }

    fn handleBodyChunkTrailers(*_) -> !bool {
        const line_str = (try _.consumeLine()) orelse return false;
        defer { unsafe { _.allocator.free(line_str); } }
        if (line_str.len > 0) {
            try _.parseHeader(line_str, &_.trailers);
        } else {
            if (_.trailers.items.len > 0) _.invokeOnHeaders(_.trailers.items, "");
            _.nextRequest();
        }
        return false;
    }
}
