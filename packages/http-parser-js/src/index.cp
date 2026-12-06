// Source: npm/http-parser-js@0.5.10 (https://github.com/creationix/http-parser-js, MIT) | Upstream LOC: 470 -> CP LOC: 933 (198.5%)

const std = @import("std");

/// Default encoding used by `HTTPParser.encoding`.
pub const ENCODING: []const u8 = "ascii";

/// Default maximum header size in bytes (80 KB), matching `HTTPParser.maxHeaderSize`.
pub const DEFAULT_MAX_HEADER_SIZE: usize = 80 * 1024;

/// Callback slot constants matching Node/http-parser-js.
/// Note: intentionally not starting at 0 (mirroring upstream note for Node v12.19.0+).
pub const kOnHeaders: u8 = 1;
pub const kOnHeadersComplete: u8 = 2;
pub const kOnBody: u8 = 3;
pub const kOnMessageComplete: u8 = 4;
pub const kOnExecute: u8 = 99;

/// All 34 HTTP methods in exact upstream order (`HTTPParser.methods` / `exports.methods`).
pub const methods: [34][]const u8 = .{
    "DELETE",
    "GET",
    "HEAD",
    "POST",
    "PUT",
    "CONNECT",
    "OPTIONS",
    "TRACE",
    "COPY",
    "LOCK",
    "MKCOL",
    "MOVE",
    "PROPFIND",
    "PROPPATCH",
    "SEARCH",
    "UNLOCK",
    "BIND",
    "REBIND",
    "UNBIND",
    "ACL",
    "REPORT",
    "MKACTIVITY",
    "CHECKOUT",
    "MERGE",
    "M-SEARCH",
    "NOTIFY",
    "SUBSCRIBE",
    "UNSUBSCRIBE",
    "PATCH",
    "PURGE",
    "MKCALENDAR",
    "LINK",
    "UNLINK",
    "SOURCE",
};

/// Index of `"CONNECT"` in `methods`.
pub const METHOD_CONNECT: i32 = 5;

/// Look up the index of an HTTP method name in `methods`, or `-1` if unknown.
pub fn methodIndex(name: []const u8) -> i32 {
    let i: usize = 0;
    while (i < methods.len) {
        if (std.mem.eql(u8, methods[i], name)) {
            return @as(i32, @intCast(i));
        }
        i += 1;
    }
    return -1;
}

/// Look up the canonical HTTP method name by index, or `null` if out of bounds.
pub fn methodName(idx: usize) -> ([]const u8)? {
    if (idx >= methods.len) {
        return null;
    }
    return methods[idx];
}

/// Parser mode: `REQUEST` or `RESPONSE`.
pub enum ParserType {
    REQUEST,
    RESPONSE,
}

/// Internal state machine states matching `HTTPParser` prototype state methods.
pub enum ParserState {
    REQUEST_LINE,
    RESPONSE_LINE,
    HEADER,
    BODY_CHUNKHEAD,
    BODY_CHUNK,
    BODY_CHUNKEMPTYLINE,
    BODY_CHUNKTRAILERS,
    BODY_RAW,
    BODY_SIZED,
}

/// Error codes emitted by `HTTPParser`.
pub const ParseError = error{
    HPE_LF_EXPECTED,
    HPE_INVALID_CONSTANT,
    HPE_UNEXPECTED_CONTENT_LENGTH,
    InvalidRequestMethod,
    MaxHeaderSizeExceeded,
    InvalidStateForEOF,
    ExpectedEmptyLine,
    InvalidParserType,
    OutOfMemory,
};

/// Map an upstream `parseErrorCode(code)` string to its `ParseError`.
pub fn parseErrorCode(code: []const u8) -> ParseError {
    if (std.mem.eql(u8, code, "HPE_LF_EXPECTED")) {
        return ParseError.HPE_LF_EXPECTED;
    }
    if (std.mem.eql(u8, code, "HPE_INVALID_CONSTANT")) {
        return ParseError.HPE_INVALID_CONSTANT;
    }
    if (std.mem.eql(u8, code, "HPE_UNEXPECTED_CONTENT_LENGTH")) {
        return ParseError.HPE_UNEXPECTED_CONTENT_LENGTH;
    }
    return ParseError.HPE_INVALID_CONSTANT;
}

/// Parsed request/response metadata delivered to `kOnHeadersComplete`.
pub struct HeaderInfo {
    /// Alternating header name / header value strings (`[name0, val0, name1, val1, ...]`).
    pub headers: std.ArrayListUnmanaged([]u8),
    /// Whether the message is an HTTP Upgrade or CONNECT tunnel.
    pub upgrade: bool,
    /// Method index into `methods` (or `-1` for responses).
    pub method: i32,
    /// Method name string (populated for requests).
    pub methodName: ([]u8)?,
    /// Request target URL (populated for requests).
    pub url: ([]u8)?,
    /// HTTP major version digit.
    pub versionMajor: u16,
    /// HTTP minor version digit.
    pub versionMinor: u16,
    /// HTTP response status code (0 for requests).
    pub statusCode: u16,
    /// HTTP response reason phrase (populated for responses).
    pub statusMessage: ([]u8)?,
    /// Computed keep-alive decision.
    pub shouldKeepAlive: bool,

    pub static fn initEmpty() -> HeaderInfo {
        return HeaderInfo{
            .headers = .{},
            .upgrade = false,
            .method = -1,
            .methodName = null,
            .url = null,
            .versionMajor = 0,
            .versionMinor = 0,
            .statusCode = 0,
            .statusMessage = null,
            .shouldKeepAlive = false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.headers.items.len) {
            allocator.free(_.headers.items[i]);
            i += 1;
        }
        _.headers.deinit(allocator);
        if (_.methodName != null) {
            allocator.free(_.methodName.?);
            _.methodName = null;
        }
        if (_.url != null) {
            allocator.free(_.url.?);
            _.url = null;
        }
        if (_.statusMessage != null) {
            allocator.free(_.statusMessage.?);
            _.statusMessage = null;
        }
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        _.deinit(allocator);
        _.* = HeaderInfo.initEmpty();
    }
}

/// Callback invoked when trailing headers are parsed (`kOnHeaders`).
pub type OnHeadersCallback = *const fn (*anyopaque?, []const []u8, []const u8) void;

/// Callback invoked when all headers have been parsed (`kOnHeadersComplete`).
/// Return `0` to parse body normally, `1` to skip body (e.g. HEAD response), or `2` to skip body and stop `execute()`.
pub type OnHeadersCompleteCallback = *const fn (*anyopaque?, *const HeaderInfo) u8;

/// Callback invoked for each body slice (`kOnBody`).
pub type OnBodyCallback = *const fn (*anyopaque?, []const u8, usize, usize) void;

/// Callback invoked when the full HTTP message completes (`kOnMessageComplete`).
pub type OnMessageCompleteCallback = *const fn (*anyopaque?) void;

/// Parsed fields of an HTTP request line (`/^([A-Z-]+) ([^ ]+) HTTP\/(\d)\.(\d)$/`).
struct RequestLineMatch {
    method: []const u8,
    url: []const u8,
    versionMajor: u16,
    versionMinor: u16,
}

/// Parsed fields of an HTTP response line (`/^HTTP\/(\d)\.(\d) (\d{3}) ?(.*)$/`).
struct ResponseLineMatch {
    versionMajor: u16,
    versionMinor: u16,
    statusCode: u16,
    statusMessage: []const u8,
}

/// Parsed fields of an HTTP header line (`/^([^: \t]+):[ \t]*((?:.*[^ \t])|)/`).
struct HeaderLineMatch {
    name: []const u8,
    value: []const u8,
}

fn isAsciiDigit(ch: u8) -> bool {
    return ch >= '0' and ch <= '9';
}

fn isMethodChar(ch: u8) -> bool {
    return (ch >= 'A' and ch <= 'Z') or ch == '-';
}

fn matchRequestLine(line: []const u8) -> RequestLineMatch? {
    // /^([A-Z-]+) ([^ ]+) HTTP\/(\d)\.(\d)$/
    let pos: usize = 0;
    while (pos < line.len and isMethodChar(line[pos])) {
        pos += 1;
    }
    if (pos == 0 or pos >= line.len or line[pos] != ' ') {
        return null;
    }
    const method_slice = line[0..pos];
    pos += 1; // skip ' '

    const url_start = pos;
    while (pos < line.len and line[pos] != ' ') {
        pos += 1;
    }
    if (pos == url_start or pos >= line.len or line[pos] != ' ') {
        return null;
    }
    const url_slice = line[url_start..pos];
    pos += 1; // skip ' '

    // Expect exact "HTTP/d.d" at end of line (8 bytes)
    if (line.len - pos != 8) {
        return null;
    }
    if (!std.mem.eql(u8, line[pos .. pos + 5], "HTTP/")) {
        return null;
    }
    const maj = line[pos + 5];
    const dot = line[pos + 6];
    const min = line[pos + 7];
    if (!isAsciiDigit(maj) or dot != '.' or !isAsciiDigit(min)) {
        return null;
    }
    return RequestLineMatch{
        .method = method_slice,
        .url = url_slice,
        .versionMajor = @as(u16, @intCast(maj - '0')),
        .versionMinor = @as(u16, @intCast(min - '0')),
    };
}

fn matchResponseLine(line: []const u8) -> ResponseLineMatch? {
    // /^HTTP\/(\d)\.(\d) (\d{3}) ?(.*)$/
    if (line.len < 12) {
        return null;
    }
    if (!std.mem.eql(u8, line[0..5], "HTTP/")) {
        return null;
    }
    const maj = line[5];
    const dot = line[6];
    const min = line[7];
    const sp = line[8];
    const d0 = line[9];
    const d1 = line[10];
    const d2 = line[11];
    if (!isAsciiDigit(maj) or dot != '.' or !isAsciiDigit(min) or sp != ' ') {
        return null;
    }
    if (!isAsciiDigit(d0) or !isAsciiDigit(d1) or !isAsciiDigit(d2)) {
        return null;
    }
    const status_code: u16 =
        @as(u16, @intCast(d0 - '0')) * 100 +
        @as(u16, @intCast(d1 - '0')) * 10 +
        @as(u16, @intCast(d2 - '0'));

    let msg_start: usize = 12;
    if (msg_start < line.len and line[msg_start] == ' ') {
        msg_start += 1;
    }
    return ResponseLineMatch{
        .versionMajor = @as(u16, @intCast(maj - '0')),
        .versionMinor = @as(u16, @intCast(min - '0')),
        .statusCode = status_code,
        .statusMessage = line[msg_start..],
    };
}

fn matchHeaderLine(line: []const u8) -> HeaderLineMatch? {
    // /^([^: \t]+):[ \t]*((?:.*[^ \t])|)/
    let colon: usize = 0;
    while (colon < line.len) {
        const ch = line[colon];
        if (ch == ':') {
            break;
        }
        if (ch == ' ' or ch == '\t') {
            return null;
        }
        colon += 1;
    }
    if (colon == 0 or colon >= line.len or line[colon] != ':') {
        return null;
    }
    const name_slice = line[0..colon];
    let vstart = colon + 1;
    while (vstart < line.len and (line[vstart] == ' ' or line[vstart] == '\t')) {
        vstart += 1;
    }
    let vend = line.len;
    while (vend > vstart and (line[vend - 1] == ' ' or line[vend - 1] == '\t')) {
        vend -= 1;
    }
    return HeaderLineMatch{
        .name = name_slice,
        .value = line[vstart..vend],
    };
}

fn matchHeaderContinue(line: []const u8) -> ([]const u8)? {
    // /^[ \t]+(.*[^ \t])/
    let start: usize = 0;
    while (start < line.len and (line[start] == ' ' or line[start] == '\t')) {
        start += 1;
    }
    if (start == 0 or start >= line.len) {
        return null;
    }
    let vend = line.len;
    while (vend > start and (line[vend - 1] == ' ' or line[vend - 1] == '\t')) {
        vend -= 1;
    }
    if (vend <= start) {
        return null;
    }
    return line[start..vend];
}

fn asciiEqlLower(a: []const u8, lower_b: []const u8) -> bool {
    if (a.len != lower_b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        const c = std.ascii.toLower(a[i]);
        if (c != lower_b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn parseJsHexInt(s: []const u8) -> i64 {
    // Mirrors JS `parseInt(line, 16)`: skips leading whitespace, parses hex digits until first non-hex char (e.g. `;` chunk ext).
    let i: usize = 0;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t')) {
        i += 1;
    }
    if (i + 1 < s.len and s[i] == '0' and (s[i + 1] == 'x' or s[i + 1] == 'X')) {
        i += 2;
    }
    let acc: i64 = 0;
    let digits: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        let val: i64 = -1;
        if (ch >= '0' and ch <= '9') {
            val = @as(i64, @intCast(ch - '0'));
        } else if (ch >= 'a' and ch <= 'f') {
            val = @as(i64, @intCast(ch - 'a' + 10));
        } else if (ch >= 'A' and ch <= 'F') {
            val = @as(i64, @intCast(ch - 'A' + 10));
        } else {
            break;
        }
        acc = acc * 16 + val;
        digits += 1;
        i += 1;
    }
    if (digits == 0) {
        return 0;
    }
    return acc;
}

fn parseJsDecimalInt(s: []const u8) -> i64? {
    let start: usize = 0;
    while (start < s.len and (s[start] == ' ' or s[start] == '\t')) {
        start += 1;
    }
    let vend = s.len;
    while (vend > start and (s[vend - 1] == ' ' or s[vend - 1] == '\t')) {
        vend -= 1;
    }
    if (start >= vend) {
        return 0;
    }
    return std.fmt.parseInt(i64, s[start..vend], 10) catch null;
}

/// Pure CP streaming HTTP/1.x request and response parser.
/// 1:1 port of `HTTPParser` from `npm/http-parser-js@0.5.10`.
pub struct HTTPParser {
    allocator: std.mem.Allocator,
    pub parser_type: ParserType,
    pub state: ParserState,
    pub info: HeaderInfo,
    pub trailers: std.ArrayListUnmanaged([]u8),
    pub line: std.ArrayListUnmanaged(u8),
    pub isChunked: bool,
    pub connection: std.ArrayListUnmanaged(u8),
    pub headerSize: usize,
    pub maxHeaderSize: usize,
    pub body_bytes: i64?,
    pub isUserCall: bool,
    pub hadError: bool,
    pub compatMode0_11: bool,

    chunk: ([]const u8)?,
    offset: usize,
    end: usize,

    pub ctx: *anyopaque?,
    pub onHeaders: OnHeadersCallback?,
    pub onHeadersComplete: OnHeadersCompleteCallback?,
    pub onBody: OnBodyCallback?,
    pub onMessageComplete: OnMessageCompleteCallback?,

    /// Construct and initialize a new `HTTPParser` for `ParserType.REQUEST` or `ParserType.RESPONSE`.
    pub static fn init(allocator: std.mem.Allocator, kind: ParserType) -> HTTPParser {
        let p = HTTPParser{
            .allocator = allocator,
            .parser_type = kind,
            .state = if (kind == .REQUEST) .REQUEST_LINE else .RESPONSE_LINE,
            .info = HeaderInfo.initEmpty(),
            .trailers = .{},
            .line = .{},
            .isChunked = false,
            .connection = .{},
            .headerSize = 0,
            .maxHeaderSize = DEFAULT_MAX_HEADER_SIZE,
            .body_bytes = null,
            .isUserCall = false,
            .hadError = false,
            .compatMode0_11 = false,
            .chunk = null,
            .offset = 0,
            .end = 0,
            .ctx = null,
            .onHeaders = null,
            .onHeadersComplete = null,
            .onBody = null,
            .onMessageComplete = null,
        };
        return p;
    }

    /// Release all heap allocations owned by this parser.
    pub fn deinit(*_) {
        _.info.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.trailers.items.len) {
            _.allocator.free(_.trailers.items[i]);
            i += 1;
        }
        _.trailers.deinit(_.allocator);
        _.line.deinit(_.allocator);
        _.connection.deinit(_.allocator);
    }

    /// Reset internal parser state for a new request or response (`HTTPParser.prototype.initialize`).
    pub fn initialize(*_, kind: ParserType) {
        _.parser_type = kind;
        _.state = if (kind == .REQUEST) .REQUEST_LINE else .RESPONSE_LINE;
        _.info.clear(_.allocator);
        let i: usize = 0;
        while (i < _.trailers.items.len) {
            _.allocator.free(_.trailers.items[i]);
            i += 1;
        }
        _.trailers.clearRetainingCapacity();
        _.line.clearRetainingCapacity();
        _.isChunked = false;
        _.connection.clearRetainingCapacity();
        _.headerSize = 0;
        _.body_bytes = null;
        _.isUserCall = false;
        _.hadError = false;
    }

    /// Reinitialize the parser for a new message (`HTTPParser.prototype.reinitialize`).
    pub fn reinitialize(*_, kind: ParserType) {
        _.initialize(kind);
    }

    // Compatibility no-op lifecycle methods matching upstream.
    pub fn close(*_) {}
    pub fn pause(*_) {}
    pub fn resumeParsing(*_) {}
    pub fn remove(*_) {}
    pub fn free(*_) {}
    pub fn consume(*_) {}
    pub fn unconsume(*_) {}

    pub fn getCurrentBuffer() -> ([]const u8)? {
        return _.chunk;
    }

    pub fn getAsyncId() -> u64 {
        return 0;
    }

    fn isHeaderState() -> bool {
        return _.state == .REQUEST_LINE or _.state == .RESPONSE_LINE or _.state == .HEADER;
    }

    fn isFinishAllowed() -> bool {
        return _.state == .REQUEST_LINE or _.state == .RESPONSE_LINE or _.state == .BODY_RAW;
    }

    /// Feed a byte slice into the parser (`HTTPParser.prototype.execute`).
    /// Returns the number of bytes consumed, or a `ParseError`.
    pub fn execute(*_, data: []const u8, start_opt: usize?, length_opt: usize?) -> !usize {
        const start = if (start_opt != null) start_opt.? else 0;
        const length = if (length_opt != null) length_opt.? else (if (start <= data.len) data.len - start else 0);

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
            if (should_break) {
                break;
            }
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

    /// Signal EOF to the parser (`HTTPParser.prototype.finish`).
    pub fn finish(*_) -> !void {
        if (_.hadError) {
            return;
        }
        if (!_.isFinishAllowed()) {
            return ParseError.InvalidStateForEOF;
        }
        if (_.state == .BODY_RAW) {
            _.invokeOnMessageComplete();
        }
    }

    /// Complete the current message and reinitialize for the next pipelined message.
    pub fn nextRequest(*_) {
        _.invokeOnMessageComplete();
        _.reinitialize(_.parser_type);
    }

    fn invokeOnHeaders(*_, hdrs: []const []u8, url: []const u8) {
        if (_.onHeaders != null) {
            _.isUserCall = true;
            _.onHeaders.?( _.ctx, hdrs, url );
            _.isUserCall = false;
        }
    }

    fn invokeOnHeadersComplete(*_) -> u8 {
        if (_.onHeadersComplete != null) {
            _.isUserCall = true;
            const ret = _.onHeadersComplete.?( _.ctx, &_.info );
            _.isUserCall = false;
            return ret;
        }
        return 0;
    }

    fn invokeOnBody(*_, slice: []const u8) {
        if (_.onBody != null) {
            _.isUserCall = true;
            _.onBody.?( _.ctx, slice, 0, slice.len );
            _.isUserCall = false;
        }
    }

    fn invokeOnMessageComplete(*_) {
        if (_.onMessageComplete != null) {
            _.isUserCall = true;
            _.onMessageComplete.?( _.ctx );
            _.isUserCall = false;
        }
    }

    /// Consume up to the next `\n`, stripping a trailing `\r`, buffering partial lines across chunks.
    pub fn consumeLine(*_) -> !([]u8)? {
        const data = _.chunk.?;
        let i = _.offset;
        while (i < _.end) {
            if (data[i] == 0x0a) {
                try _.line.appendSlice(_.allocator, data[_.offset..i]);
                if (_.line.items.len > 0 and _.line.items[_.line.items.len - 1] == '\r') {
                    _.line.items.len -= 1;
                }
                const out = try _.allocator.dupe(u8, _.line.items);
                _.line.clearRetainingCapacity();
                _.offset = i + 1;
                return out;
            }
            i += 1;
        }
        try _.line.appendSlice(_.allocator, data[_.offset.._.end]);
        _.offset = _.end;
        return null;
    }

    /// Parse a single header or folded continuation line into `target_headers`.
    pub fn parseHeader(*_, line_str: []const u8, target_headers: *std.ArrayListUnmanaged([]u8)) -> !void {
        if (std.mem.indexOfScalar(u8, line_str, '\r') != null) {
            return ParseError.HPE_LF_EXPECTED;
        }
        const m = matchHeaderLine(line_str);
        if (m != null) {
            const k = try _.allocator.dupe(u8, m.?.name);
            errdefer _.allocator.free(k);
            const v = try _.allocator.dupe(u8, m.?.value);
            errdefer _.allocator.free(v);
            try target_headers.append(_.allocator, k);
            try target_headers.append(_.allocator, v);
        } else {
            const cont = matchHeaderContinue(line_str);
            if (cont != null and target_headers.items.len > 0) {
                const last_idx = target_headers.items.len - 1;
                const prev = target_headers.items[last_idx];
                const joined = if (prev.len > 0)
                    try std.fmt.allocPrint(_.allocator, "{s} {s}", .{ prev, cont.? })
                else
                    try _.allocator.dupe(u8, cont.?);
                _.allocator.free(prev);
                target_headers.items[last_idx] = joined;
            }
        }
    }

    /// Compute whether the connection should be kept alive (`HTTPParser.prototype.shouldKeepAlive`).
    pub fn shouldKeepAlive() -> bool {
        if (_.info.versionMajor > 0 and _.info.versionMinor > 0) {
            if (std.mem.indexOf(u8, _.connection.items, "close") != null) {
                return false;
            }
        } else if (std.mem.indexOf(u8, _.connection.items, "keep-alive") == null) {
            return false;
        }
        if (_.body_bytes != null or _.isChunked) {
            return true;
        }
        return false;
    }

    fn stepState(*_) -> !bool {
        return switch (_.state) {
            .REQUEST_LINE => try _.handleRequestLine(),
            .RESPONSE_LINE => try _.handleResponseLine(),
            .HEADER => try _.handleHeader(),
            .BODY_CHUNKHEAD => try _.handleBodyChunkHead(),
            .BODY_CHUNK => try _.handleBodyChunk(),
            .BODY_CHUNKEMPTYLINE => try _.handleBodyChunkEmptyLine(),
            .BODY_CHUNKTRAILERS => try _.handleBodyChunkTrailers(),
            .BODY_RAW => try _.handleBodyRaw(),
            .BODY_SIZED => try _.handleBodySized(),
        };
    }

    fn handleRequestLine(*_) -> !bool {
        const line_opt = try _.consumeLine();
        if (line_opt == null) {
            return false;
        }
        const line_str = line_opt.?;
        defer _.allocator.free(line_str);
        if (line_str.len == 0) {
            return false;
        }
        const m = matchRequestLine(line_str);
        if (m == null) {
            return ParseError.HPE_INVALID_CONSTANT;
        }
        const idx = methodIndex(m.?.method);
        if (idx == -1) {
            return ParseError.InvalidRequestMethod;
        }
        _.info.method = idx;
        _.info.methodName = try _.allocator.dupe(u8, m.?.method);
        _.info.url = try _.allocator.dupe(u8, m.?.url);
        _.info.versionMajor = m.?.versionMajor;
        _.info.versionMinor = m.?.versionMinor;
        _.body_bytes = 0;
        _.state = .HEADER;
        return false;
    }

    fn handleResponseLine(*_) -> !bool {
        const line_opt = try _.consumeLine();
        if (line_opt == null) {
            return false;
        }
        const line_str = line_opt.?;
        defer _.allocator.free(line_str);
        if (line_str.len == 0) {
            return false;
        }
        const m = matchResponseLine(line_str);
        if (m == null) {
            return ParseError.HPE_INVALID_CONSTANT;
        }
        _.info.versionMajor = m.?.versionMajor;
        _.info.versionMinor = m.?.versionMinor;
        const sc = m.?.statusCode;
        _.info.statusCode = sc;
        _.info.statusMessage = try _.allocator.dupe(u8, m.?.statusMessage);
        // Implied zero length for 1xx, 204, 304.
        if ((sc / 100) == 1 or sc == 204 or sc == 304) {
            _.body_bytes = 0;
        }
        _.state = .HEADER;
        return false;
    }

    fn handleHeader(*_) -> !bool {
        const line_opt = try _.consumeLine();
        if (line_opt == null) {
            return false;
        }
        const line_str = line_opt.?;
        defer _.allocator.free(line_str);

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
            if (asciiEqlLower(name, "transfer-encoding")) {
                _.isChunked = asciiEqlLower(val, "chunked");
            } else if (asciiEqlLower(name, "content-length")) {
                const parsed = parseJsDecimalInt(val);
                const cur_val: i64 = if (parsed != null) parsed.? else -1;
                if (hasContentLength) {
                    if (_.body_bytes == null or cur_val != _.body_bytes.?) {
                        return ParseError.HPE_UNEXPECTED_CONTENT_LENGTH;
                    }
                } else {
                    hasContentLength = true;
                    _.body_bytes = cur_val;
                }
            } else if (asciiEqlLower(name, "connection")) {
                let c: usize = 0;
                while (c < val.len) {
                    try _.connection.append(_.allocator, std.ascii.toLower(val[c]));
                    c += 1;
                }
            } else if (asciiEqlLower(name, "upgrade")) {
                hasUpgradeHeader = true;
            }
            i += 2;
        }

        // If both isChunked and hasContentLength, isChunked wins.
        if (_.isChunked and hasContentLength) {
            hasContentLength = false;
            _.body_bytes = null;
        }

        if (hasUpgradeHeader and std.mem.indexOf(u8, _.connection.items, "upgrade") != null) {
            _.info.upgrade = (_.parser_type == .REQUEST) or (_.info.statusCode == 101);
        } else {
            _.info.upgrade = (_.info.method == METHOD_CONNECT);
        }

        if (_.isChunked and _.info.upgrade) {
            _.isChunked = false;
        }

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
        const line_opt = try _.consumeLine();
        if (line_opt == null) {
            return false;
        }
        const line_str = line_opt.?;
        defer _.allocator.free(line_str);
        const sz = parseJsHexInt(line_str);
        _.body_bytes = sz;
        if (sz == 0) {
            _.state = .BODY_CHUNKTRAILERS;
        } else {
            _.state = .BODY_CHUNK;
        }
        return false;
    }

    fn handleBodyChunk(*_) -> !bool {
        const avail = _.end - _.offset;
        const rem = @as(usize, @intCast(_.body_bytes.?));
        const len = if (avail < rem) avail else rem;
        const data = _.chunk.?;
        _.invokeOnBody(data[_.offset .. _.offset + len]);
        _.offset += len;
        _.body_bytes = _.body_bytes.? - @as(i64, @intCast(len));
        if (_.body_bytes.? == 0) {
            _.state = .BODY_CHUNKEMPTYLINE;
        }
        return false;
    }

    fn handleBodyChunkEmptyLine(*_) -> !bool {
        const line_opt = try _.consumeLine();
        if (line_opt == null) {
            return false;
        }
        const line_str = line_opt.?;
        defer _.allocator.free(line_str);
        if (line_str.len != 0) {
            return ParseError.ExpectedEmptyLine;
        }
        _.state = .BODY_CHUNKHEAD;
        return false;
    }

    fn handleBodyChunkTrailers(*_) -> !bool {
        const line_opt = try _.consumeLine();
        if (line_opt == null) {
            return false;
        }
        const line_str = line_opt.?;
        defer _.allocator.free(line_str);
        if (line_str.len > 0) {
            try _.parseHeader(line_str, &_.trailers);
        } else {
            if (_.trailers.items.len > 0) {
                _.invokeOnHeaders(_.trailers.items, "");
            }
            _.nextRequest();
        }
        return false;
    }

    fn handleBodyRaw(*_) -> !bool {
        const data = _.chunk.?;
        _.invokeOnBody(data[_.offset.._.end]);
        _.offset = _.end;
        return false;
    }

    fn handleBodySized(*_) -> !bool {
        const avail = _.end - _.offset;
        const rem = @as(usize, @intCast(_.body_bytes.?));
        const len = if (avail < rem) avail else rem;
        const data = _.chunk.?;
        _.invokeOnBody(data[_.offset .. _.offset + len]);
        _.offset += len;
        _.body_bytes = _.body_bytes.? - @as(i64, @intCast(len));
        if (_.body_bytes.? == 0) {
            _.nextRequest();
        }
        return false;
    }
}
