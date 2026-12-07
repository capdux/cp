// Source: npm/expand-template@2.0.3 (https://github.com/ralphtheninja/expand-template, MIT OR WTFPL) | Upstream LOC: 26 -> CP LOC: 142 (546.2%)
//
// Expand placeholders in a template string with configurable separators and whitespace-insensitive matching.
// Ported 1:1 from `expand-template@2.0.3`.

const std = @import("std");

/// Default placeholder separator pair (`"{}"`).
export const DEFAULT_SEP: []const u8 = "{}";

/// Configuration options for creating a `TemplateExpander`.
export struct ExpandOptions {
    /// Two-half separator string (e.g. `"{}"`, `"[]"`, `"[[]]"`). Defaults to `"{}"`.
    pub sep: []const u8 = DEFAULT_SEP,
}

/// A key-value replacement pair passed to `expand`.
export struct TemplateValue {
    pub key: []const u8,
    pub value: []const u8,
}

/// Return true if `ch` is an ASCII whitespace character matched by JS `\s`.
fn isWhitespace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0b || ch == 0x0c;
}

/// Replace all occurrences of `<left>\s*<key>\s*<right>` in `input` with literal `value`.
/// Dollar signs (`$`, `$&`, `` $` ``, `$'`, `$0`) in `value` are preserved verbatim.
fn replacePlaceholder(
    alloc: std.mem.Allocator,
    input: []const u8,
    left: []const u8,
    right: []const u8,
    key: []const u8,
    value: []const u8,
): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    let pos: usize = 0;
    while (pos < input.len) {
        if (left.len > 0 && pos + left.len <= input.len && std.mem.eql(u8, input[pos..(pos + left.len)], left)) {
            let scan = pos + left.len;
            while (scan < input.len && isWhitespace(input[scan])) {
                scan += 1;
            }
            if (scan + key.len <= input.len && std.mem.eql(u8, input[scan..(scan + key.len)], key)) {
                scan += key.len;
                while (scan < input.len && isWhitespace(input[scan])) {
                    scan += 1;
                }
                if (right.len == 0 || (scan + right.len <= input.len && std.mem.eql(u8, input[scan..(scan + right.len)], right))) {
                    try out.appendSlice(alloc, value);
                    pos = scan + right.len;
                    continue;
                }
            }
        }
        try out.append(alloc, input[pos]);
        pos += 1;
    }

    return try out.toOwnedSlice(alloc);
}

/// Template expander instance holding the split left/right placeholder delimiters.
export struct TemplateExpander {
    pub sep: []const u8,
    pub left: []const u8,
    pub right: []const u8,

    /// Create a new `TemplateExpander` from optional `ExpandOptions`.
    pub static fn init(opts: ExpandOptions?): TemplateExpander {
        const sep = if (o := opts) o.sep else DEFAULT_SEP;
        const half = sep.len / 2;
        return TemplateExpander{
            .sep = sep,
            .left = sep[0..half],
            .right = sep[half..sep.len],
        };
    }

    /// Return the left delimiter half.
    pub fn leftSep(): []const u8 {
        return _.left;
    }

    /// Return the right delimiter half.
    pub fn rightSep(): []const u8 {
        return _.right;
    }

    /// Expand a single placeholder `key` with `value` in `template`.
    /// Caller owns the returned slice and must free it with `alloc.free`.
    pub fn expandOne(
        alloc: std.mem.Allocator,
        template: []const u8,
        key: []const u8,
        value: []const u8,
    ): ![]u8 {
        return try replacePlaceholder(alloc, template, _.left, _.right, key, value);
    }

    /// Expand all `(key, value)` pairs in `values` sequentially in `template`.
    /// Caller owns the returned slice and must free it with `alloc.free`.
    pub fn expand(
        alloc: std.mem.Allocator,
        template: []const u8,
        values: []const TemplateValue,
    ): ![]u8 {
        let current = try alloc.dupe(u8, template);
        errdefer alloc.free(current);

        let i: usize = 0;
        while (i < values.len) {
            const next = try replacePlaceholder(alloc, current, _.left, _.right, values[i].key, values[i].value);
            alloc.free(current);
            current = next;
            i += 1;
        }

        return current;
    }
}

/// Factory function matching upstream `module.exports = function (opts)`.
export fn createExpander(opts: ExpandOptions?): TemplateExpander {
    return TemplateExpander.init(opts);
}

/// Convenience one-shot helper that creates an expander and expands `template`.
/// Caller owns the returned slice and must free it with `alloc.free`.
export fn expandTemplate(
    alloc: std.mem.Allocator,
    template: []const u8,
    values: []const TemplateValue,
    opts: ExpandOptions?,
): ![]u8 {
    const expander = TemplateExpander.init(opts);
    return try expander.expand(alloc, template, values);
}
