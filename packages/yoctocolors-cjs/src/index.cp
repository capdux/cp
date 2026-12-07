// Source: npm/yoctocolors-cjs@2.1.3 (https://github.com/sindresorhus/yoctocolors, MIT) | Upstream LOC: 98 -> CP LOC: 98 (100.0%)
const std = @import("std");

let color_override: bool? = null;

pub fn hasColors(): bool {
    if (v := color_override) return v;
    return std.c.isatty(std.posix.STDOUT_FILENO) != 0;
}

pub fn setHasColors(enabled: bool?) {
    color_override = enabled;
}

pub fn formatWith(alloc: std.mem.Allocator, open: u8, close: u8, input: []const u8, enabled: bool): ![]u8 {
    if (!enabled) return alloc.dupe(u8, input);

    let open_buf: [16]u8 = undefined;
    let close_buf: [16]u8 = undefined;
    const open_code = std.fmt.bufPrint(&open_buf, "\x1b[{d}m", .{open}) catch unreachable;
    const close_code = std.fmt.bufPrint(&close_buf, "\x1b[{d}m", .{close}) catch unreachable;

    const first_idx = std.mem.indexOf(u8, input, close_code);
    if (first_idx == null) {
        return std.mem.concat(alloc, u8, &.{ open_code, input, close_code });
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, open_code);

    const reopen_on_nested = close == 22;
    let last_index: usize = 0;
    let idx: usize? = first_idx;
    while (pos := idx) {
        try out.appendSlice(alloc, input[last_index..pos]);
        if (reopen_on_nested) {
            try out.appendSlice(alloc, close_code);
        }
        try out.appendSlice(alloc, open_code);
        last_index = pos + close_code.len;
        idx = std.mem.indexOfPos(u8, input, last_index, close_code);
    }

    try out.appendSlice(alloc, input[last_index..]);
    try out.appendSlice(alloc, close_code);
    return out.toOwnedSlice(alloc);
}

pub fn format(alloc: std.mem.Allocator, open: u8, close: u8, input: []const u8): ![]u8 {
    return formatWith(alloc, open, close, input, hasColors());
}

pub fn reset(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 0, 0, s); }
pub fn bold(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 1, 22, s); }
pub fn dim(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 2, 22, s); }
pub fn italic(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 3, 23, s); }
pub fn underline(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 4, 24, s); }
pub fn overline(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 53, 55, s); }
pub fn inverse(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 7, 27, s); }
pub fn hidden(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 8, 28, s); }
pub fn strikethrough(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 9, 29, s); }

pub fn black(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 30, 39, s); }
pub fn red(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 31, 39, s); }
pub fn green(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 32, 39, s); }
pub fn yellow(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 33, 39, s); }
pub fn blue(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 34, 39, s); }
pub fn magenta(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 35, 39, s); }
pub fn cyan(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 36, 39, s); }
pub fn white(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 37, 39, s); }
pub fn gray(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 90, 39, s); }

pub fn bgBlack(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 40, 49, s); }
pub fn bgRed(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 41, 49, s); }
pub fn bgGreen(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 42, 49, s); }
pub fn bgYellow(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 43, 49, s); }
pub fn bgBlue(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 44, 49, s); }
pub fn bgMagenta(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 45, 49, s); }
pub fn bgCyan(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 46, 49, s); }
pub fn bgWhite(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 47, 49, s); }
pub fn bgGray(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 100, 49, s); }

pub fn redBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 91, 39, s); }
pub fn greenBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 92, 39, s); }
pub fn yellowBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 93, 39, s); }
pub fn blueBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 94, 39, s); }
pub fn magentaBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 95, 39, s); }
pub fn cyanBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 96, 39, s); }
pub fn whiteBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 97, 39, s); }

pub fn bgRedBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 101, 49, s); }
pub fn bgGreenBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 102, 49, s); }
pub fn bgYellowBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 103, 49, s); }
pub fn bgBlueBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 104, 49, s); }
pub fn bgMagentaBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 105, 49, s); }
pub fn bgCyanBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 106, 49, s); }
pub fn bgWhiteBright(a: std.mem.Allocator, s: []const u8): ![]u8 { return format(a, 107, 49, s); }
