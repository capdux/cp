// packages/tiny-http/src/common.cp — HTTPVersion, Method, StatusCode, HeaderField, Header, and RFC 7231 Date

const std = @import("std");
import { eqIgnoreCase, trim, isDigit } from "cap:ascii";

pub const DEFAULT_SERVER_HEADER: []const u8 = "tiny-http (CP)";
pub const MAX_HEADERS_PER_MSG: usize = 64;

/// Unified error set for `tiny-http` parsing, framing, networking, and server lifecycle.
pub const TinyHttpError = error {
    InvalidHttpVersion,
    InvalidMethod,
    InvalidRequestLine,
    InvalidHeader,
    HeaderTooLarge,
    TooManyHeaders,
    InvalidContentLength,
    InvalidChunkedEncoding,
    UnexpectedEof,
    AlreadyResponded,
    InvalidAddress,
    BindFailed,
    ListenFailed,
    AcceptFailed,
    ConnectFailed,
    SocketError,
    Timeout,
    QueueClosed,
    QueueFull,
    SslConfigInvalid,
    SslNotSupported,
    IoError,
    OutOfMemory,
};

/// Represents an HTTP protocol version (`major.minor`, e.g. `1.1`).
pub struct HTTPVersion {
    pub major: u8 = 1;
    pub minor: u8 = 1;

    pub static fn init(major: u8, minor: u8): HTTPVersion {
        return HTTPVersion { major: major, minor: minor };
    }

    pub static fn http10(): HTTPVersion {
        return HTTPVersion { major: 1, minor: 0 };
    }

    pub static fn http11(): HTTPVersion {
        return HTTPVersion { major: 1, minor: 1 };
    }

    pub static fn parse(raw: []const u8): !HTTPVersion {
        const s = trim(raw);
        if (!std.mem.startsWith(u8, s, "HTTP/")) return TinyHttpError.InvalidHttpVersion;
        const rest = s[5..];
        const dot_idx = std.mem.indexOfScalar(u8, rest, '.') orelse return TinyHttpError.InvalidHttpVersion;
        if (dot_idx == 0 or dot_idx + 1 >= rest.len) return TinyHttpError.InvalidHttpVersion;
        const maj = std.fmt.parseInt(u8, rest[0..dot_idx], 10) catch return TinyHttpError.InvalidHttpVersion;
        const min = std.fmt.parseInt(u8, rest[(dot_idx + 1)..], 10) catch return TinyHttpError.InvalidHttpVersion;
        return HTTPVersion { major: maj, minor: min };
    }

    pub fn eql(other: HTTPVersion): bool {
        return _.major == other.major and _.minor == other.minor;
    }

    pub fn isAtLeast(major: u8, minor: u8): bool {
        if (_.major != major) return _.major > major;
        return _.minor >= minor;
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "HTTP/{d}.{d}", .{ _.major, _.minor }) catch return TinyHttpError.OutOfMemory;
    }
}

/// Standard and extension HTTP request methods.
pub enum MethodKind {
    Get,
    Head,
    Post,
    Put,
    Delete,
    Connect,
    Options,
    Trace,
    Patch,
    NonStandard,
}

/// HTTP method value supporting all RFC 7231 / RFC 5789 standard methods plus custom extension methods.
pub struct Method {
    pub kind: MethodKind = MethodKind.Get;
    pub custom: []const u8 = "";

    pub static fn get(): Method { return Method { kind: MethodKind.Get }; }
    pub static fn head(): Method { return Method { kind: MethodKind.Head }; }
    pub static fn post(): Method { return Method { kind: MethodKind.Post }; }
    pub static fn put(): Method { return Method { kind: MethodKind.Put }; }
    pub static fn delete(): Method { return Method { kind: MethodKind.Delete }; }
    pub static fn connect(): Method { return Method { kind: MethodKind.Connect }; }
    pub static fn options(): Method { return Method { kind: MethodKind.Options }; }
    pub static fn trace(): Method { return Method { kind: MethodKind.Trace }; }
    pub static fn patch(): Method { return Method { kind: MethodKind.Patch }; }

    pub static fn nonStandard(raw: []const u8): Method {
        return Method { kind: MethodKind.NonStandard, custom: raw };
    }

    pub static fn fromStr(raw: []const u8): !Method {
        if (raw.len == 0) return TinyHttpError.InvalidMethod;
        if (std.mem.eql(u8, raw, "GET")) return Method.get();
        if (std.mem.eql(u8, raw, "HEAD")) return Method.head();
        if (std.mem.eql(u8, raw, "POST")) return Method.post();
        if (std.mem.eql(u8, raw, "PUT")) return Method.put();
        if (std.mem.eql(u8, raw, "DELETE")) return Method.delete();
        if (std.mem.eql(u8, raw, "CONNECT")) return Method.connect();
        if (std.mem.eql(u8, raw, "OPTIONS")) return Method.options();
        if (std.mem.eql(u8, raw, "TRACE")) return Method.trace();
        if (std.mem.eql(u8, raw, "PATCH")) return Method.patch();
        // Validate RFC 7230 token characters for NonStandard methods
        for (i of 0..raw.len) {
            if (!isTokenChar(raw[i])) return TinyHttpError.InvalidMethod;
        }
        return Method.nonStandard(raw);
    }

    pub fn asStr(): []const u8 {
        return switch (_.kind) {
            .Get => "GET",
            .Head => "HEAD",
            .Post => "POST",
            .Put => "PUT",
            .Delete => "DELETE",
            .Connect => "CONNECT",
            .Options => "OPTIONS",
            .Trace => "TRACE",
            .Patch => "PATCH",
            .NonStandard => _.custom,
        };
    }

    pub fn eql(other: Method): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == MethodKind.NonStandard) {
            return std.mem.eql(u8, _.custom, other.custom);
        }
        return true;
    }

    pub fn isIdempotent(): bool {
        return switch (_.kind) {
            .Get, .Head, .Put, .Delete, .Options, .Trace => true,
            else => false,
        };
    }
}

/// HTTP status code (100..599) with standard IANA reason phrases.
pub struct StatusCode {
    pub code: u16 = 200;

    pub static fn init(code: u16): StatusCode {
        return StatusCode { code: code };
    }

    pub fn asU16(): u16 {
        return _.code;
    }

    pub fn isInformational(): bool { return _.code >= 100 and _.code < 200; }
    pub fn isSuccess(): bool { return _.code >= 200 and _.code < 300; }
    pub fn isRedirection(): bool { return _.code >= 300 and _.code < 400; }
    pub fn isClientError(): bool { return _.code >= 400 and _.code < 500; }
    pub fn isServerError(): bool { return _.code >= 500 and _.code < 600; }

    /// Return true if RFC 7230 forbids a message body for this status code (1xx, 204, 304).
    pub fn forbidsBody(): bool {
        return _.isInformational() or _.code == 204 or _.code == 304;
    }

    /// Return the standard RFC / IANA default reason phrase for this status code.
    pub fn defaultReasonPhrase(): []const u8 {
        return switch (_.code) {
            100 => "Continue",
            101 => "Switching Protocols",
            102 => "Processing",
            103 => "Early Hints",
            200 => "OK",
            201 => "Created",
            202 => "Accepted",
            203 => "Non-Authoritative Information",
            204 => "No Content",
            205 => "Reset Content",
            206 => "Partial Content",
            207 => "Multi-Status",
            208 => "Already Reported",
            226 => "IM Used",
            300 => "Multiple Choices",
            301 => "Moved Permanently",
            302 => "Found",
            303 => "See Other",
            304 => "Not Modified",
            305 => "Use Proxy",
            307 => "Temporary Redirect",
            308 => "Permanent Redirect",
            400 => "Bad Request",
            401 => "Unauthorized",
            402 => "Payment Required",
            403 => "Forbidden",
            404 => "Not Found",
            405 => "Method Not Allowed",
            406 => "Not Acceptable",
            407 => "Proxy Authentication Required",
            408 => "Request Timeout",
            409 => "Conflict",
            410 => "Gone",
            411 => "Length Required",
            412 => "Precondition Failed",
            413 => "Payload Too Large",
            414 => "URI Too Long",
            415 => "Unsupported Media Type",
            416 => "Range Not Satisfiable",
            417 => "Expectation Failed",
            418 => "I'm a teapot",
            421 => "Misdirected Request",
            422 => "Unprocessable Entity",
            423 => "Locked",
            424 => "Failed Dependency",
            426 => "Upgrade Required",
            428 => "Precondition Required",
            429 => "Too Many Requests",
            431 => "Request Header Fields Too Large",
            451 => "Unavailable For Legal Reasons",
            500 => "Internal Server Error",
            501 => "Not Implemented",
            502 => "Bad Gateway",
            503 => "Service Unavailable",
            504 => "Gateway Timeout",
            505 => "HTTP Version Not Supported",
            506 => "Variant Also Negotiates",
            507 => "Insufficient Storage",
            508 => "Loop Detected",
            510 => "Not Extended",
            511 => "Network Authentication Required",
            else => "Unknown",
        };
    }
}

/// Case-insensitive HTTP header field name (e.g. `Content-Type`).
pub struct HeaderField {
    pub raw: []u8;

    pub static fn init(alloc: std.mem.Allocator, field_name: []const u8): !HeaderField {
        if (field_name.len == 0) return TinyHttpError.InvalidHeader;
        for (i of 0..field_name.len) {
            if (!isTokenChar(field_name[i])) return TinyHttpError.InvalidHeader;
        }
        const duped = unsafe { alloc.dupe(u8, field_name) } catch return TinyHttpError.OutOfMemory;
        return HeaderField { raw: duped };
    }

    pub fn asStr(): []const u8 {
        return _.raw;
    }

    /// Case-insensitive comparison matching upstream `HeaderField::equiv()`.
    pub fn equiv(other: []const u8): bool {
        return eqIgnoreCase(_.raw, other);
    }

    pub fn eql(other: HeaderField): bool {
        return eqIgnoreCase(_.raw, other.raw);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.raw.len > 0) {
            unsafe { alloc.free(_.raw); }
            let empty: [0]u8 = [];
            _.raw = empty[0..0];
        }
    }
}

/// Represents an HTTP header (`Field: Value`).
pub struct Header {
    pub field: HeaderField;
    pub value: []u8;

    /// Construct a `Header` from validated field name and value slices.
    pub static fn fromBytes(alloc: std.mem.Allocator, field_bytes: []const u8, value_bytes: []const u8): !Header {
        let f = try HeaderField.init(alloc, trim(field_bytes));
        errdefer f.deinit(alloc);
        const trimmed_val = trim(value_bytes);
        // Reject CR/LF in header values to prevent response splitting
        for (i of 0..trimmed_val.len) {
            const c = trimmed_val[i];
            if (c == '\r' or c == '\n') return TinyHttpError.InvalidHeader;
        }
        const v = unsafe { alloc.dupe(u8, trimmed_val) } catch return TinyHttpError.OutOfMemory;
        return Header { field: f, value: v };
    }

    /// Parse a single header line `"Name: Value"` into a `Header`.
    pub static fn fromStr(alloc: std.mem.Allocator, line: []const u8): !Header {
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse return TinyHttpError.InvalidHeader;
        return Header.fromBytes(alloc, line[0..colon], line[(colon + 1)..]);
    }

    /// Clone this header using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): !Header {
        return Header.fromBytes(alloc, _.field.asStr(), _.value);
    }

    /// Format as `"Field: Value"`.
    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{s}: {s}", .{ _.field.asStr(), _.value }) catch return TinyHttpError.OutOfMemory;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.field.deinit(alloc);
        if (_.value.len > 0) {
            unsafe { alloc.free(_.value); }
            let empty: [0]u8 = [];
            _.value = empty[0..0];
        }
    }
}

/// Transfer-Encoding mode chosen for HTTP/1.1 response serialization.
pub enum TransferEncoding {
    Identity,
    Chunked,
}

/// Check RFC 7230 `tchar` token character validity.
pub fn isTokenChar(c: u8): bool {
    if ((c >= '0' and c <= '9') or (c >= 'A' and c <= 'Z') or (c >= 'a' and c <= 'z')) {
        return true;
    }
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

/// Format a Unix epoch timestamp (seconds) as an RFC 7231 IMF-fixdate string,
/// e.g. `"Thu, 01 Jan 1970 00:00:00 GMT"`.
pub fn formatHttpDateFromEpoch(alloc: std.mem.Allocator, epoch_secs: i64): ![]u8 {
    const secs: u64 = if (epoch_secs < 0) 0 else @intCast(epoch_secs);
    const days = secs / 86400;
    const rem = secs % 86400;
    const hour = rem / 3600;
    const minute = (rem % 3600) / 60;
    const second = rem % 60;

    // Day of week: 1970-01-01 was Thursday (index 4)
    const dow_names: [7][]const u8 = ["Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"];
    const dow = dow_names[(days + 4) % 7];

    // Civil date from days since 1970-01-01 (Howard Hinnant's algorithm)
    const z: i64 = @as(i64, @intCast(days)) + 719468;
    const era: i64 = @divFloor(if (z >= 0) z else (z - 146096), 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const day: u64 = doy - (153 * mp + 2) / 5 + 1;
    const month: u64 = if (mp < 10) (mp + 3) else (mp - 9);
    if (month <= 2) y += 1;

    const mon_names: [12][]const u8 = [
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
    ];
    const mon = mon_names[month - 1];

    const year_u: u64 = if (y < 0) 0 else @intCast(y);
    return std.fmt.allocPrint(
        alloc,
        "{s}, {d:0>2} {s} {d:0>4} {d:0>2}:{d:0>2}:{d:0>2} GMT",
        .{ dow, day, mon, year_u, hour, minute, second },
    ) catch return TinyHttpError.OutOfMemory;
}

extern fn time(tloc: (*i64)?): i64;

/// Format the current UTC wall-clock time as an RFC 7231 IMF-fixdate string.
pub fn formatCurrentHttpDate(alloc: std.mem.Allocator): ![]u8 {
    const now: i64 = time(null);
    return formatHttpDateFromEpoch(alloc, now);
}

/// Parse an unsigned decimal integer (used for `Content-Length`).
pub fn parseUsizeStrict(raw: []const u8): !usize {
    const s = trim(raw);
    if (s.len == 0) return TinyHttpError.InvalidContentLength;
    for (i of 0..s.len) {
        if (!isDigit(s[i])) return TinyHttpError.InvalidContentLength;
    }
    return std.fmt.parseInt(usize, s, 10) catch return TinyHttpError.InvalidContentLength;
}
