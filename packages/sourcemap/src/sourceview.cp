// SourceView: indexed line access and JS identifier / function name resolution on source text.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { extractJsIdentifier, isJsIdentifierContinue, isJsIdentifierStart } from "./utils.cp";

/// Indexed view over an embedded JavaScript/TypeScript source file (`sourcesContent[i]`).
pub struct SourceView {
    pub source: []u8,
    pub line_starts: std.ArrayList(usize),

    pub static fn init(allocator: std.mem.Allocator, src: []const u8): SourceView! {
        const owned = try unsafe { allocator.dupe(u8, src) };
        errdefer { unsafe { allocator.free(owned); } }
        let starts = ManagedVec<usize>.init(allocator);

        try starts.push(0);
        for (i of 0..owned.len) {
            if (owned[i] == '\n') {
                try starts.push(i + 1);
            }
        }
        return SourceView {
            .source = owned,
            .line_starts = starts,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.source); }
        _.line_starts.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): SourceView! {
        return SourceView.init(allocator, _.source);
    }

    pub fn getSource(): []const u8 {
        return _.source;
    }

    pub fn lineCount(): usize {
        return _.line_starts.items.len;
    }

    /// Returns the 0-based line `idx` with any trailing `\r` or `\n` stripped.
    pub fn getLine(idx: u32): ([]const u8)? {
        const line_idx: usize = @intCast(idx);
        if (line_idx >= _.line_starts.items.len) return null;
        const start = _.line_starts.items[line_idx];
        let end = if (line_idx + 1 < _.line_starts.items.len)
            _.line_starts.items[line_idx + 1]
        else
            _.source.len;
        while (end > start and (_.source[end - 1] == '\n' or _.source[end - 1] == '\r')) {
            end -= 1;
        }
        return _.source[start..end];
    }

    /// Returns a slice of `line` starting at column `col`, or null if out of bounds.
    pub fn getLineSlice(line: u32, col: u32): ([]const u8)? {
        const l = _.getLine(line) orelse return null;
        const c: usize = @intCast(col);
        if (c > l.len) return null;
        return l[c..];
    }

    /// Extracts the JavaScript identifier at `(line, col)` if present.
    pub fn getIdentifierAt(line: u32, col: u32): ([]const u8)? {
        const l = _.getLine(line) orelse return null;
        return extractJsIdentifier(l, @intCast(col));
    }

    /// Heuristic matching Sentry's `SourceView::get_original_function_name`:
    /// inspects the token at `(line, col)` (and nearby `function name(` / `name = function` / `name:`)
    /// to recover an original function name when the minified stack frame has a mangled name.
    pub fn getOriginalFunctionName(line: u32, col: u32): ([]const u8)? {
        const l = _.getLine(line) orelse return null;
        const c: usize = @intCast(col);
        if (c >= l.len) return null;

        // Direct identifier at (line, col)
        if (ident := extractJsIdentifier(l, c)) {
            if (!isJsKeyword(ident)) {
                return ident;
            }
            // If pointing at `function foo(` or `class Foo`, scan forward for the name
            if (std.mem.eql(u8, ident, "function") or std.mem.eql(u8, ident, "class") or std.mem.eql(u8, ident, "async")) {
                let p = c + ident.len;
                while (p < l.len and (l[p] == ' ' or l[p] == '\t' or l[p] == '*')) {
                    p += 1;
                }
                if (next_id := extractJsIdentifier(l, p)) {
                    if (std.mem.eql(u8, next_id, "function")) {
                        p += next_id.len;
                        while (p < l.len and (l[p] == ' ' or l[p] == '\t' or l[p] == '*')) p += 1;
                        if (fn_id := extractJsIdentifier(l, p)) {
                            if (!isJsKeyword(fn_id)) return fn_id;
                        }
                    } else if (!isJsKeyword(next_id)) {
                        return next_id;
                    }
                }
            }
        }

        // Look backwards across `= ` or `: ` for `const myFn = (...) =>` or `myMethod: function()`
        if (c > 0) {
            let p = c;
            while (p > 0 and (l[p - 1] == ' ' or l[p - 1] == '\t' or l[p - 1] == '=' or l[p - 1] == ':')) {
                p -= 1;
            }
            if (p > 0 and isJsIdentifierContinue(l[p - 1])) {
                let start = p;
                while (start > 0 and isJsIdentifierContinue(l[start - 1])) {
                    start -= 1;
                }
                if (start < p and isJsIdentifierStart(l[start])) {
                    const candidate = l[start..p];
                    if (!isJsKeyword(candidate)) return candidate;
                }
            }
        }
        return null;
    }

    /// Returns a slice of surrounding context lines `[line - radius ..= line + radius]`.
    pub fn getContextLines(allocator: std.mem.Allocator, line: u32, radius: u32): ([][]const u8)! {
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);
        const start_line: u32 = if (line > radius) line - radius else 0;
        const max_line: u32 = @intCast(if (_.line_starts.items.len > 0) _.line_starts.items.len - 1 else 0);
        const end_line: u32 = @min(line + radius, max_line);
        let cur = start_line;
        while (cur <= end_line) {
            if (l := _.getLine(cur)) {
                try out.append(allocator, l);
            }
            if (cur == max_line) break;
            cur += 1;
        }
        return out.toOwnedSlice(allocator);
    }
}

fn isJsKeyword(s: []const u8): bool {
    const keywords: [22][]const u8 = [
        "function", "return", "const", "let", "var", "if", "else", "for",
        "while", "do", "switch", "case", "break", "continue", "class",
        "extends", "new", "this", "super", "async", "await", "export",
    ];
    for (i of 0..keywords.len) {
        if (std.mem.eql(u8, s, keywords[i])) return true;
    }
    return false;
}
