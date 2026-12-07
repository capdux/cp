// SQL literal and identifier escaping — 1:1 port of crates.io/postgres-protocol@0.6.13 src/escape/mod.rs.
// Direct translation of PostgreSQL libpq's `PQescapeInternal()`.
const std = @import("std");

/// Escape a literal and surround result with single quotes.
///
/// If input contains backslashes, result will be of the form ` E'...'` so it is safe
/// to use regardless of the setting of `standard_conforming_strings`.
pub fn escapeLiteral(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return escapeInternal(alloc, input, false);
}

/// Escape an identifier and surround result with double quotes.
pub fn escapeIdentifier(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    return escapeInternal(alloc, input, true);
}

fn escapeInternal(alloc: std.mem.Allocator, input: []const u8, as_ident: bool): ![]u8 {
    let num_backslashes: usize = 0;
    let num_quotes: usize = 0;
    const quote_char: u8 = if (as_ident) '"' else '\'';

    for (i of 0..input.len) {
        const ch = input[i];
        if (ch == quote_char) {
            num_quotes += 1;
        } else if (ch == '\\') {
            num_backslashes += 1;
        }
    }

    let result_size: usize = input.len + num_quotes + 2;
    if (!as_ident and num_backslashes > 0) {
        result_size += num_backslashes + 2;
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, result_size);

    // If escaping a literal containing backslashes, emit leading ` E` so
    // it is valid regardless of `standard_conforming_strings`.
    if (!as_ident and num_backslashes > 0) {
        try out.append(alloc, ' ');
        try out.append(alloc, 'E');
    }

    try out.append(alloc, quote_char);

    if (num_quotes == 0 and (num_backslashes == 0 or as_ident)) {
        try out.appendSlice(alloc, input);
    } else {
        for (i of 0..input.len) {
            const ch = input[i];
            if (ch == quote_char or (!as_ident and ch == '\\')) {
                try out.append(alloc, ch);
            }
            try out.append(alloc, ch);
        }
    }

    try out.append(alloc, quote_char);
    return out.toOwnedSlice(alloc);
}
