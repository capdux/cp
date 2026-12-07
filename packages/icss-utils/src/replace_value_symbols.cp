// 1:1 port of icss-utils/src/replaceValueSymbols.js
const std = @import("std");
import { StringMap } from "./ast.cp";

fn isWordOrDash(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or
        (ch >= 'A' and ch <= 'Z') or
        (ch >= '0' and ch <= '9') or
        ch == '_' or
        ch == '-';
}

/// Replace ICSS symbol tokens matching `/[$]?[\w-]+/g` in `value` using `replacements`.
///
/// Mirrors `replaceValueSymbols(value, replacements)` from `icss-utils@5.1.0`.
pub fn replaceValueSymbols(allocator: std.mem.Allocator, value: []const u8, replacements: *const StringMap): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < value.len) {
        const start = i;
        let has_dollar = false;
        if (value[i] == '$' and i + 1 < value.len and isWordOrDash(value[i + 1])) {
            has_dollar = true;
            i += 1;
        }
        if (has_dollar or isWordOrDash(value[i])) {
            while (i < value.len and isWordOrDash(value[i])) {
                i += 1;
            }
            const token = value[start..i];
            if (rep := replacements.get(token)) {
                if (rep.len > 0) {
                    try out.appendSlice(allocator, rep);
                } else {
                    try out.appendSlice(allocator, token);
                }
            } else {
                try out.appendSlice(allocator, token);
            }
        } else {
            try out.append(allocator, value[i]);
            i += 1;
        }
    }

    return out.toOwnedSlice(allocator);
}
