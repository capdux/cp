// Source: npm/string-argv@0.4.0 (https://github.com/mccormicka/string-argv, MIT) | Upstream LOC: 55 -> CP LOC: 238 (432.7%)
//
// Parses a command-line argument string into an argv array mimicking `process.argv`.
// Follows bash-compatible word-splitting and quoting rules from upstream `string-argv`:
// - Single (`'`) and double (`"`) quotes group text into a single argument and are stripped.
// - Adjacent quoted and unquoted segments concatenate into a single argument (`--foo="bar"'baz'` -> `--foo=barbaz`).
// - Opposite quotes inside quotes are preserved literally (`--title="Peter's Friends"`).
// - Empty quotes produce an empty string token (`""` -> `[""]`).
// - Whitespace separates arguments only outside quotes.
// - Optional `env` and `file` arguments are prepended to mimic `[node, script.js, ...args]`.

const std = @import("std");

/// Owned result of parsing a command-line string into an argv list.
pub struct ArgvResult {
    pub items: [][]u8,
    pub alloc: std.mem.Allocator,

    /// Releases all allocated argument strings and the backing slice.
    pub fn deinit(*_) {
        for (item of _.items) {
            _.alloc.free(item);
        }
        _.alloc.free(_.items);
        _.items = _.items[0..0];
    }

    /// Returns the number of parsed arguments.
    pub fn len(): usize {
        return _.items.len;
    }

    /// Returns the argument at `idx`, or `null` if out of bounds.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.len) return null;
        return _.items[idx];
    }
}

/// Returns true if byte `ch` is ASCII whitespace matching JS `/\s/` for ASCII bytes.
pub fn isWhitespaceByte(ch: u8): bool {
    return ch == ' ' or ch == '\t' or ch == '\n' or ch == '\r' or ch == 0x0B or ch == 0x0C;
}

/// Parses `value` into an argument array mimicking `process.argv`.
///
/// Matches upstream `parseArgsStringToArgv(value, env, file)` 1:1:
/// - If `env` is provided and non-empty, it is pushed first.
/// - If `file` is provided and non-empty, it is pushed second.
/// - Backslash escapes are NOT processed (per upstream `string-argv@0.4.0` specification).
/// - Unclosed quotes consume the rest of the input instead of raising an error.
pub fn parseArgsStringToArgv(
    alloc: std.mem.Allocator,
    value: []const u8,
    env: ([]const u8)?,
    file: ([]const u8)?,
): ArgvResult! {
    let my_array: std.ArrayList([]u8) = .empty;
    errdefer {
        for (item of my_array.items) {
            alloc.free(item);
        }
        my_array.deinit(alloc);
    }

    if (e := env) {
        if (e.len > 0) {
            try my_array.append(alloc, try alloc.dupe(u8, e));
        }
    }
    if (f := file) {
        if (f.len > 0) {
            try my_array.append(alloc, try alloc.dupe(u8, f));
        }
    }

    let current: std.ArrayList(u8) = .empty;
    errdefer current.deinit(alloc);

    let in_quote: u8 = 0;
    let has_token: bool = false; // Track if we've started a token (for empty quotes)
    let i: usize = 0;

    while (i < value.len) {
        const ch = value[i];
        if (in_quote != 0) {
            // Inside quotes - look for the closing quote
            if (ch == in_quote) {
                // End of quoted section
                in_quote = 0;
            } else {
                // Add character to current token (without the quotes)
                try current.append(alloc, ch);
            }
        } else {
            // Outside quotes
            if (ch == '"' or ch == '\'') {
                // Start of quoted section - this means we have a token even if empty
                in_quote = ch;
                has_token = true;
            } else if (isWhitespaceByte(ch)) {
                // Whitespace - end current token if we have one
                if (has_token) {
                    try my_array.append(alloc, try current.toOwnedSlice(alloc));
                    has_token = false;
                }
            } else if (ch == 0xC2 and i + 1 < value.len and value[i + 1] == 0xA0) {
                // UTF-8 NBSP (\u00A0) matches JS `/\s/`
                if (has_token) {
                    try my_array.append(alloc, try current.toOwnedSlice(alloc));
                    has_token = false;
                }
                i += 1;
            } else {
                // Regular character - add to current token
                try current.append(alloc, ch);
                has_token = true;
            }
        }
        i += 1;
    }

    // Don't forget the last token
    if (has_token) {
        try my_array.append(alloc, try current.toOwnedSlice(alloc));
    } else {
        current.deinit(alloc);
    }

    return ArgvResult{
        .items = try my_array.toOwnedSlice(alloc),
        .alloc = alloc,
    };
}

/// Convenience wrapper matching the default export `stringArgv(value)` without `env`/`file`.
pub fn stringArgv(alloc: std.mem.Allocator, value: []const u8): ArgvResult! {
    return parseArgsStringToArgv(alloc, value, null, null);
}

/// Extended shell-style argv tokenizer that additionally supports backslash (`\`) escapes
/// outside single quotes (e.g. `foo\ bar` -> `foo bar`, `"a\"b"` -> `a"b`).
pub fn parseArgsStringToArgvWithEscapes(
    alloc: std.mem.Allocator,
    value: []const u8,
    env: ([]const u8)?,
    file: ([]const u8)?,
): ArgvResult! {
    let my_array: std.ArrayList([]u8) = .empty;
    errdefer {
        for (item of my_array.items) {
            alloc.free(item);
        }
        my_array.deinit(alloc);
    }

    if (e := env) {
        if (e.len > 0) {
            try my_array.append(alloc, try alloc.dupe(u8, e));
        }
    }
    if (f := file) {
        if (f.len > 0) {
            try my_array.append(alloc, try alloc.dupe(u8, f));
        }
    }

    let current: std.ArrayList(u8) = .empty;
    errdefer current.deinit(alloc);

    let in_quote: u8 = 0;
    let has_token: bool = false;
    let i: usize = 0;

    while (i < value.len) {
        const ch = value[i];
        if (in_quote == '\'') {
            // Single quotes preserve everything literally until the closing `'`
            if (ch == '\'') {
                in_quote = 0;
            } else {
                try current.append(alloc, ch);
            }
        } else if (in_quote == '"') {
            if (ch == '\\' and i + 1 < value.len) {
                const next = value[i + 1];
                if (next == '"' or next == '\\' or next == '$' or next == '`') {
                    try current.append(alloc, next);
                    i += 2;
                    continue;
                }
                try current.append(alloc, ch);
            } else if (ch == '"') {
                in_quote = 0;
            } else {
                try current.append(alloc, ch);
            }
        } else {
            if (ch == '\\' and i + 1 < value.len) {
                try current.append(alloc, value[i + 1]);
                has_token = true;
                i += 2;
                continue;
            } else if (ch == '"' or ch == '\'') {
                in_quote = ch;
                has_token = true;
            } else if (isWhitespaceByte(ch)) {
                if (has_token) {
                    try my_array.append(alloc, try current.toOwnedSlice(alloc));
                    has_token = false;
                }
            } else {
                try current.append(alloc, ch);
                has_token = true;
            }
        }
        i += 1;
    }

    if (has_token) {
        try my_array.append(alloc, try current.toOwnedSlice(alloc));
    } else {
        current.deinit(alloc);
    }

    return ArgvResult{
        .items = try my_array.toOwnedSlice(alloc),
        .alloc = alloc,
    };
}

export {
    ArgvResult,
    isWhitespaceByte,
    parseArgsStringToArgv,
    stringArgv,
    parseArgsStringToArgvWithEscapes,
};
