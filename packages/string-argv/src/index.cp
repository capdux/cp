// Source: npm/string-argv@0.4.0 (https://github.com/mccormicka/string-argv, MIT) | Upstream LOC: 55 -> CP LOC: 64 (116.4%)

const std = @import("std");

pub struct ArgvResult {
    pub items: [][]u8,
    pub alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        for (item of _.items) unsafe { _.alloc.free(item); }
        unsafe { _.alloc.free(_.items); }
        _.items = _.items[0..0];
    }
    pub fn len(): usize { return _.items.len; }
    pub fn get(idx: usize): ([]const u8)? { return if (idx < _.items.len) _.items[idx] else null; }
}

pub fn isWhitespaceByte(ch: u8): bool {
    return ch == ' ' or ch == '\t' or ch == '\n' or ch == '\r' or ch == 0x0B or ch == 0x0C;
}

pub fn parseArgsStringToArgv(
    alloc: std.mem.Allocator,
    value: []const u8,
    env: ([]const u8)?,
    file: ([]const u8)?,
): ArgvResult! {
    let arr: std.ArrayList([]u8) = .empty;
    errdefer { for (item of arr.items) unsafe { alloc.free(item); } arr.deinit(alloc); }
    if (e := env) { if (e.len > 0) try arr.append(alloc, try unsafe { alloc.dupe(u8, e) }); }
    if (f := file) { if (f.len > 0) try arr.append(alloc, try unsafe { alloc.dupe(u8, f) }); }

    let cur: std.ArrayList(u8) = .empty;
    errdefer cur.deinit(alloc);
    let in_quote: u8 = 0;
    let has_token = false;
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const ch = value[i];
        if (in_quote != 0) {
            if (ch == in_quote) in_quote = 0 else try cur.append(alloc, ch);
        } else if (ch == '"' or ch == '\'') {
            in_quote = ch;
            has_token = true;
        } else if (isWhitespaceByte(ch) or (ch == 0xC2 and i + 1 < value.len and value[i + 1] == 0xA0)) {
            if (ch == 0xC2) i += 1;
            if (has_token) {
                try arr.append(alloc, try cur.toOwnedSlice(alloc));
                has_token = false;
            }
        } else {
            try cur.append(alloc, ch);
            has_token = true;
        }
    }
    if (has_token) try arr.append(alloc, try cur.toOwnedSlice(alloc)) else cur.deinit(alloc);
    return ArgvResult{ .items = try arr.toOwnedSlice(alloc), .alloc = alloc };
}

pub fn stringArgv(alloc: std.mem.Allocator, value: []const u8): ArgvResult! {
    return parseArgsStringToArgv(alloc, value, null, null);
}

export { ArgvResult, isWhitespaceByte, parseArgsStringToArgv, stringArgv };
