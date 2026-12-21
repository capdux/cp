// Source: npm/json-parse-better-errors@1.0.2 (https://github.com/zkat/json-parse-better-errors, MIT) | Upstream LOC: 38 -> CP LOC: 43 (113.2%)
const std = @import("std");
pub const DEFAULT_CONTEXT: usize = 20;
pub struct ParseErrorInfo { pub message: []u8, pub position: usize?, pub fn deinit(*_, allocator: std.mem.Allocator) { unsafe { allocator.free(_.message); } } }
pub union(enum) ParseOutcome {
    ok: std.json.Parsed(std.json.Value), err: ParseErrorInfo,
    pub fn deinit(*_, allocator: std.mem.Allocator) { switch (_.*) { .ok => |*p| p.deinit(), .err => |*e| e.deinit(allocator) } }
}
pub fn formatNonStringError(allocator: std.mem.Allocator, is_empty_array: bool, repr: []const u8): ![]u8 {
    return if (is_empty_array) std.fmt.allocPrint(allocator, "Cannot parse an empty array", .{}) else std.fmt.allocPrint(allocator, "Cannot parse {s}", .{repr});
}
pub fn extractErrorIndex(err_msg: []const u8, txt_len: usize): usize? {
    if (std.ascii.startsWithIgnoreCase(err_msg, "Unexpected token")) {
        if (pos := cpIndexOfIgnoreCase(err_msg, "position")) {
            let p = pos + 8;
            while (p < err_msg.len && std.ascii.isWhitespace(err_msg[p])) p += 1;
            let end = p;
            while (end < err_msg.len && std.ascii.isDigit(err_msg[end])) end += 1;
            if (end > p) return std.fmt.parseInt(usize, err_msg[p..end], 10) catch null;
        }
    }
    return if (std.ascii.startsWithIgnoreCase(err_msg, "Unexpected end of JSON")) (if (txt_len > 0) txt_len - 1 else 0) else null;
}
pub fn formatContextMessage(allocator: std.mem.Allocator, base_message: []const u8, txt: []const u8, err_idx: usize?, context_opt: usize?): ![]u8 {
    const ctx: usize = if (context_opt != null && context_opt.? != 0) context_opt.? else DEFAULT_CONTEXT;
    if (idx := err_idx) {
        const s = @min(if (idx <= ctx) @as(usize, 0) else idx - ctx, txt.len);
        const e = @min(@max(if (idx + ctx >= txt.len) txt.len else idx + ctx, s), txt.len);
        return std.fmt.allocPrint(allocator, "{s} while parsing near '{s}{s}{s}'", .{ base_message, if (s == 0) "" else "...", txt[s..e], if (e == txt.len) "" else "..." });
    }
    return std.fmt.allocPrint(allocator, "{s} while parsing '{s}'", .{ base_message, txt[0..@min(txt.len, ctx * 2)] });
}
pub fn parseJson(allocator: std.mem.Allocator, txt: []const u8, context: usize?): !ParseOutcome {
    const parsed = std.json.parseFromSlice(std.json.Value, allocator, txt, .{}) catch {
        let sc = std.json.Scanner.initCompleteInput(allocator, txt); defer sc.deinit();
        let eof = false; let cur: usize = 0;
        while (true) { if ((sc.next() catch |e| { eof = (e == error.UnexpectedEndOfInput || sc.cursor >= txt.len); cur = @min(sc.cursor, txt.len); break; }) == .end_of_document) break; }
        const base = if (eof) try unsafe { allocator.dupe(u8, "Unexpected end of JSON input") } else try std.fmt.allocPrint(allocator, "Unexpected token {c} in JSON at position {d}", .{ txt[cur], cur });
        defer unsafe { allocator.free(base); } const idx = extractErrorIndex(base, txt.len);
        return ParseOutcome { .err = ParseErrorInfo { .message = try formatContextMessage(allocator, base, txt, idx, context), .position = idx } };
    };
    return ParseOutcome { .ok = parsed };
}

fn cpIndexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i..i + needle.len], needle)) return i;
    }
    return null;
}
