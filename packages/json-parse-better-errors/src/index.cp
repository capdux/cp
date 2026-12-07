// Source: npm/json-parse-better-errors@1.0.2 (https://github.com/zkat/json-parse-better-errors, MIT) | Upstream LOC: 38 -> CP LOC: 204 (536.8%)

const std = @import("std");

/// Default number of characters of surrounding context included on each side of a JSON parse error.
pub const DEFAULT_CONTEXT: usize = 20;

/// Structured error details returned when `parseJson` fails to parse a JSON string.
pub struct ParseErrorInfo {
    /// Full formatted error message including `while parsing near '...'` or `while parsing '...'` context.
    pub message: []u8,
    /// Zero-based byte position in the input where parsing failed, if determinable.
    pub position: usize?,
    /// Underlying syntax error message before context augmentation.
    pub base_message: []u8,

    /// Release all heap-allocated strings owned by this error info.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.message);
        allocator.free(_.base_message);
    }
}

/// Outcome of `parseJson`: either a parsed `std.json.Parsed(std.json.Value)` or a `ParseErrorInfo`.
pub union(enum) ParseOutcome {
    ok: std.json.Parsed(std.json.Value),
    err: ParseErrorInfo,

    /// Release all resources held by this outcome.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .ok => |*parsed| parsed.deinit(),
            .err => |*info| info.deinit(allocator),
        }
    }
}

/// Format the TypeError message when a non-string value is passed to `parseJson`.
/// 1:1 with `index.js`: `'Cannot parse ' + (isEmptyArray ? 'an empty array' : String(txt))`.
pub fn formatNonStringError(
    allocator: std.mem.Allocator,
    is_empty_array: bool,
    repr: []const u8,
): ![]u8 {
    if (is_empty_array) {
        return std.fmt.allocPrint(allocator, "Cannot parse an empty array", .{});
    }
    return std.fmt.allocPrint(allocator, "Cannot parse {s}", .{repr});
}

fn asciiStartsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) {
        if (std.ascii.toLower(haystack[i]) != std.ascii.toLower(prefix[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Extract the byte/character error index from a V8-style JSON syntax error message.
/// Mirrors `index.js`:
/// - `/^Unexpected token.*position\s+(\d+)/i` -> parsed position
/// - `/^Unexpected end of JSON.*/i` -> `txt_len - 1` (or `0` when empty)
/// - otherwise -> `null`
pub fn extractErrorIndex(err_msg: []const u8, txt_len: usize): usize? {
    if (asciiStartsWithIgnoreCase(err_msg, "Unexpected token")) {
        const needle = "position";
        let i: usize = 0;
        while (i + needle.len <= err_msg.len) {
            if (asciiStartsWithIgnoreCase(err_msg[i..], needle)) {
                let p = i + needle.len;
                let saw_ws = false;
                while (p < err_msg.len && std.ascii.isWhitespace(err_msg[p])) {
                    saw_ws = true;
                    p += 1;
                }
                if (saw_ws && p < err_msg.len && std.ascii.isDigit(err_msg[p])) {
                    let end = p;
                    while (end < err_msg.len && std.ascii.isDigit(err_msg[end])) {
                        end += 1;
                    }
                    const parsed = std.fmt.parseInt(usize, err_msg[p..end], 10) catch return null;
                    return parsed;
                }
            }
            i += 1;
        }
    }
    if (asciiStartsWithIgnoreCase(err_msg, "Unexpected end of JSON")) {
        return if (txt_len > 0) txt_len - 1 else 0;
    }
    return null;
}

/// Augment `base_message` with a context snippet from `txt` around `err_idx` (or prefix if `null`).
/// Exact 1:1 port of lines 21-35 of `index.js`.
pub fn formatContextMessage(
    allocator: std.mem.Allocator,
    base_message: []const u8,
    txt: []const u8,
    err_idx: usize?,
    context_opt: usize?,
): ![]u8 {
    const ctx: usize = if (context_opt != null && context_opt.? != 0) context_opt.? else DEFAULT_CONTEXT;
    if (err_idx != null) {
        const idx = err_idx.?;
        const start: usize = if (idx <= ctx) 0 else idx - ctx;
        const end: usize = if (idx + ctx >= txt.len) txt.len else idx + ctx;
        const clamped_start = @min(start, txt.len);
        const clamped_end = @min(@max(end, clamped_start), txt.len);
        const lead: []const u8 = if (clamped_start == 0) "" else "...";
        const trail: []const u8 = if (clamped_end == txt.len) "" else "...";
        return std.fmt.allocPrint(
            allocator,
            "{s} while parsing near '{s}{s}{s}'",
            .{ base_message, lead, txt[clamped_start..clamped_end], trail },
        );
    }
    const max_len = @min(txt.len, ctx * 2);
    return std.fmt.allocPrint(
        allocator,
        "{s} while parsing '{s}'",
        .{ base_message, txt[0..max_len] },
    );
}

struct LocatedError {
    pos: usize?,
    is_eof: bool,
    bad_byte: u8?,
}

fn locateJsonError(allocator: std.mem.Allocator, txt: []const u8): LocatedError {
    let scanner = std.json.Scanner.initCompleteInput(allocator, txt);
    defer scanner.deinit();

    while (true) {
        const tok = scanner.next() catch |e| {
            if (e == error.UnexpectedEndOfInput) {
                return LocatedError {
                    pos: if (txt.len > 0) txt.len - 1 else 0,
                    is_eof: true,
                    bad_byte: null,
                };
            }
            const cur = @min(scanner.cursor, txt.len);
            const bad: u8? = if (cur < txt.len) txt[cur] else null;
            return LocatedError {
                pos: cur,
                is_eof: cur >= txt.len,
                bad_byte: bad,
            };
        };
        if (tok == .end_of_document) {
            break;
        }
    }
    return LocatedError {
        pos: null,
        is_eof: false,
        bad_byte: null,
    };
}

/// Parse a JSON string with rich contextual error messages on failure.
///
/// Mirrors `json-parse-better-errors` (`parseJson(txt, reviver, context)`):
/// - On valid JSON, returns `.ok` containing `std.json.Parsed(std.json.Value)`.
/// - On invalid JSON, locates the failing token/position and appends
///   `while parsing near '...'` (or `while parsing '...'` when position is unknown).
pub fn parseJson(
    allocator: std.mem.Allocator,
    txt: []const u8,
    context: usize?,
): !ParseOutcome {
    const parsed = std.json.parseFromSlice(std.json.Value, allocator, txt, .{}) catch {
        const loc = locateJsonError(allocator, txt);
        const base_msg = if (loc.is_eof)
            try allocator.dupe(u8, "Unexpected end of JSON input")
        else if (loc.bad_byte != null && loc.pos != null)
            try std.fmt.allocPrint(
                allocator,
                "Unexpected token {c} in JSON at position {d}",
                .{ loc.bad_byte.?, loc.pos.? },
            )
        else
            try allocator.dupe(u8, "SyntaxError: Invalid JSON");
        errdefer allocator.free(base_msg);

        const extracted = extractErrorIndex(base_msg, txt.len);
        const full_msg = try formatContextMessage(allocator, base_msg, txt, extracted, context);
        return ParseOutcome {
            .err = ParseErrorInfo {
                .message = full_msg,
                .position = extracted,
                .base_message = base_msg,
            },
        };
    };
    return ParseOutcome { .ok = parsed };
}
