// Attribute argument parser, duplicate-key detector, and typed field extractors
// mirroring upstream `src/helpers.rs` from `crates.io/structmeta@0.4.0`.

const std = @import("std");
import * as at from "./arg_types.cp";

pub const StructMetaError = error{
    UnexpectedEndOfInput,
    UnclosedDelimiter,
    UnterminatedString,
    DuplicateParameter,
    MissingRequiredParameter,
    UnknownParameter,
    InvalidIntValue,
    InvalidBoolValue,
    ExpectedStringLiteral,
    ExpectedNameArgs,
    ExpectedNameValue,
    OutOfMemory,
};

/// Parsed collection of positional, flag, `name = value`, and `name(args)` attribute arguments.
pub struct MetaArgs {
    pub items: std.ArrayListUnmanaged(at.ParsedArg),

    pub static fn init(): MetaArgs {
        return MetaArgs{ .items = std.ArrayListUnmanaged(at.ParsedArg).empty };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn positionalCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].isPositional()) n += 1;
            i += 1;
        }
        return n;
    }

    /// Retrieve the `index`-th positional argument (0-based).
    pub fn getPositional(index: usize): at.ParsedArg? {
        let seen: usize = 0;
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (_.items.items[i].isPositional()) {
                if (seen == index) return _.items.items[i];
                seen += 1;
            }
            i += 1;
        }
        return null;
    }

    /// Look up a named argument (`Flag`, `NameValue`, or `NameArgs`) by key name.
    pub fn getNamed(key: []const u8): at.ParsedArg? {
        let i: usize = 0;
        while (i < _.items.items.len) {
            const it = _.items.items[i];
            if (!it.isPositional() and std.mem.eql(u8, it.name, key)) {
                return it;
            }
            i += 1;
        }
        return null;
    }

    /// Return a `Flag` for `key` (`Flag.set(span)` if present as a flag, `Flag.none()` otherwise).
    pub fn getFlag(key: []const u8): at.Flag {
        if (arg := _.getNamed(key)) {
            if (arg.isFlag()) return at.Flag.set(arg.name_span);
        }
        return at.Flag.none();
    }

    /// Extract a `NameValue([]const u8)` string literal (unquoted) for `key`.
    pub fn getStringValue(key: []const u8): !(at.NameValue([]const u8)?) {
        const arg = _.getNamed(key) orelse return null;
        if (!arg.isNameValue()) return StructMetaError.ExpectedNameValue;
        const unq = try stripQuotes(arg.value);
        return at.NameValue([]const u8).init(arg.name_span, unq);
    }

    /// Extract a `NameValue(i64)` integer for `key`.
    pub fn getIntValue(key: []const u8): !(at.NameValue(i64)?) {
        const arg = _.getNamed(key) orelse return null;
        if (!arg.isNameValue()) return StructMetaError.ExpectedNameValue;
        const v = std.fmt.parseInt(i64, arg.value, 10) catch return StructMetaError.InvalidIntValue;
        return at.NameValue(i64).init(arg.name_span, v);
    }

    /// Extract a `NameValue(bool)` boolean for `key`.
    pub fn getBoolValue(key: []const u8): !(at.NameValue(bool)?) {
        const arg = _.getNamed(key) orelse return null;
        if (!arg.isNameValue()) return StructMetaError.ExpectedNameValue;
        if (std.mem.eql(u8, arg.value, "true")) return at.NameValue(bool).init(arg.name_span, true);
        if (std.mem.eql(u8, arg.value, "false")) return at.NameValue(bool).init(arg.name_span, false);
        return StructMetaError.InvalidBoolValue;
    }

    /// Extract a `NameArgs([]const u8)` parenthesized argument slice for `key`.
    pub fn getNameArgs(key: []const u8): !(at.NameArgs([]const u8)?) {
        const arg = _.getNamed(key) orelse return null;
        if (!arg.isNameArgs()) return StructMetaError.ExpectedNameArgs;
        return at.NameArgs([]const u8).init(arg.name_span, arg.value);
    }

    /// Verify that no named parameter key appears more than once (mirrors `check_duplicate`).
    pub fn checkNoDuplicates(): !void {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (!_.items.items[i].isPositional()) {
                let j = i + 1;
                while (j < _.items.items.len) {
                    if (!_.items.items[j].isPositional() and std.mem.eql(u8, _.items.items[i].name, _.items.items[j].name)) {
                        return StructMetaError.DuplicateParameter;
                    }
                    j += 1;
                }
            }
            i += 1;
        }
    }

    /// Verify that every named parameter key is in `allowed_keys` (mirrors `StructMeta` unknown-field check).
    pub fn checkAllowedKeys(allowed_keys: []const []const u8): !void {
        let i: usize = 0;
        while (i < _.items.items.len) {
            const it = _.items.items[i];
            if (!it.isPositional()) {
                let found = false;
                let k: usize = 0;
                while (k < allowed_keys.len) {
                    if (std.mem.eql(u8, it.name, allowed_keys[k])) {
                        found = true;
                        break;
                    }
                    k += 1;
                }
                if (!found) return StructMetaError.UnknownParameter;
            }
            i += 1;
        }
    }

    /// Collect all named entries not listed in `known_keys` into a rest slice (mirrors `HashMap<String, T>` rest field).
    pub fn collectRest(
        allocator: std.mem.Allocator,
        known_keys: []const []const u8,
    ): !std.ArrayListUnmanaged(at.ParsedArg) {
        let rest: std.ArrayListUnmanaged(at.ParsedArg) = .empty;
        errdefer rest.deinit(allocator);
        let i: usize = 0;
        while (i < _.items.items.len) {
            const it = _.items.items[i];
            if (!it.isPositional()) {
                let is_known = false;
                let k: usize = 0;
                while (k < known_keys.len) {
                    if (std.mem.eql(u8, it.name, known_keys[k])) {
                        is_known = true;
                        break;
                    }
                    k += 1;
                }
                if (!is_known) try rest.append(allocator, it);
            }
            i += 1;
        }
        return rest;
    }
}

/// Parse a Rust attribute argument list (`"a", 42, flag, key = "val", group(x, y)`) into `MetaArgs`.
pub fn parseMetaArgs(allocator: std.mem.Allocator, raw: []const u8): !MetaArgs {
    let args = MetaArgs.init();
    errdefer args.deinit(allocator);

    let pos: usize = 0;
    while (pos < raw.len) {
        pos = skipWs(raw, pos);
        if (pos >= raw.len) break;

        const seg_start = pos;
        const seg_end = try scanUntilTopLevelComma(raw, pos);
        const seg = trimWs(raw[seg_start..seg_end]);

        if (seg.len > 0) {
            const parsed_item = try parseSingleArg(seg, seg_start);
            try args.items.append(allocator, parsed_item);
        }

        pos = if (seg_end < raw.len and raw[seg_end] == ',') seg_end + 1 else seg_end;
    }
    return args;
}

fn parseSingleArg(seg: []const u8, base_offset: usize): !at.ParsedArg {
    // Check for `ident = value` or `ident(inner)` or bare `ident` (Flag) vs literal/expr (Positional).
    if (at.isIdentifier(seg)) {
        if (std.mem.eql(u8, seg, "true") or std.mem.eql(u8, seg, "false")) {
            return at.ParsedArg.positional(seg, at.Span.init(base_offset, base_offset + seg.len));
        }
        return at.ParsedArg.flag(seg, at.Span.init(base_offset, base_offset + seg.len));
    }

    // Check if it begins with an identifier followed by `=` or `(`
    let ident_end: usize = 0;
    if (seg.len > 0 and isIdentStart(seg[0])) {
        ident_end = 1;
        while (ident_end < seg.len and isIdentCont(seg[ident_end])) ident_end += 1;
        const after_ident = skipWs(seg, ident_end);
        const key = seg[0..ident_end];
        const kspan = at.Span.init(base_offset, base_offset + ident_end);

        if (after_ident < seg.len and seg[after_ident] == '=') {
            const val_start = skipWs(seg, after_ident + 1);
            const val = trimWs(seg[val_start..]);
            const vspan = at.Span.init(base_offset + val_start, base_offset + val_start + val.len);
            return at.ParsedArg.nameValue(key, kspan, val, vspan);
        }

        if (after_ident < seg.len and seg[after_ident] == '(' and seg[seg.len - 1] == ')') {
            const inner = trimWs(seg[after_ident + 1 .. seg.len - 1]);
            const vspan = at.Span.init(base_offset + after_ident + 1, base_offset + seg.len - 1);
            return at.ParsedArg.nameArgs(key, kspan, inner, vspan);
        }
    }

    return at.ParsedArg.positional(seg, at.Span.init(base_offset, base_offset + seg.len));
}

fn scanUntilTopLevelComma(raw: []const u8, start: usize): !usize {
    let depth: usize = 0;
    let in_str = false;
    let i = start;
    while (i < raw.len) {
        const ch = raw[i];
        if (in_str) {
            if (ch == '\\' and i + 1 < raw.len) {
                i += 2;
                continue;
            }
            if (ch == '"') in_str = false;
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_str = true;
        } else if (ch == '(' or ch == '[' or ch == '{') {
            depth += 1;
        } else if (ch == ')' or ch == ']' or ch == '}') {
            if (depth == 0) return StructMetaError.UnclosedDelimiter;
            depth -= 1;
        } else if (ch == ',' and depth == 0) {
            return i;
        }
        i += 1;
    }
    if (in_str) return StructMetaError.UnterminatedString;
    if (depth != 0) return StructMetaError.UnclosedDelimiter;
    return raw.len;
}

/// Strip surrounding double quotes from a string literal slice.
pub fn stripQuotes(s: []const u8): ![]const u8 {
    const t = trimWs(s);
    if (t.len < 2 or t[0] != '"' or t[t.len - 1] != '"') return StructMetaError.ExpectedStringLiteral;
    return t[1 .. t.len - 1];
}

fn trimWs(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\n\r");
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len and (s[i] == ' ' or s[i] == '\t' or s[i] == '\n' or s[i] == '\r')) i += 1;
    return i;
}

fn isIdentStart(ch: u8): bool {
    return (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or ch == '_';
}

fn isIdentCont(ch: u8): bool {
    return isIdentStart(ch) or (ch >= '0' and ch <= '9');
}
