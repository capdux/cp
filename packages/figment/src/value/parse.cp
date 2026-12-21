// Recursive-descent parser for Figment environment variable values.
// Mirrors `figment::value::parse` (booleans, numbers, chars, escaped strings,
// arrays `[a, b]`, and inline dicts `{k=v, "a.b"=c}` with infallible string fallback).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { isSpace, isAlnum, trim } from "cap:ascii";
import { Value, Num, FigmentDict } from "./value.cp";
import { escape } from "./escape.cp";

const MAX_PARSE_DEPTH: usize = 64;

fn isSeparator(b: u8): bool {
    return b == ',' || b == '{' || b == '}' || b == '[' || b == ']';
}

fn isIdentChar(b: u8): bool {
    return isAlnum(b) || b == '_' || b == '-';
}

/// Stateful cursor over a Figment value string.
pub struct ValueParser {
    input: []const u8 = "",
    pos: usize = 0,
    depth: usize = 0,

    static fn init(input: []const u8): ValueParser {
        return ValueParser{ input: input, pos: 0, depth: 0 };
    }

    fn isEof(): bool {
        return _.pos >= _.input.len;
    }

    fn peek(): u8? {
        if (_.pos >= _.input.len) return null;
        return _.input[_.pos];
    }

    fn remaining(): []const u8 {
        if (_.pos >= _.input.len) return "";
        return _.input[_.pos.._.input.len];
    }

    fn skipWhitespace(*_) {
        while (_.pos < _.input.len && isSpace(_.input[_.pos])) {
            _.pos += 1;
        }
    }

    fn eatByte(*_, expected: u8): bool {
        if (_.pos < _.input.len && _.input[_.pos] == expected) {
            _.pos += 1;
            return true;
        }
        return false;
    }

    fn eatSlice(*_, lit: []const u8): bool {
        if (_.pos + lit.len > _.input.len) return false;
        if (!std.mem.eql(u8, _.input[_.pos .. _.pos + lit.len], lit)) return false;
        // Ensure keyword boundary (EOF, whitespace, or structural separator)
        if (_.pos + lit.len < _.input.len) {
            const next_b = _.input[_.pos + lit.len];
            if (!isSpace(next_b) && !isSeparator(next_b)) return false;
        }
        _.pos += lit.len;
        return true;
    }

    /// Parses a double-quoted string with Figment/TOML escape sequences.
    fn parseQuotedString(*_, alloc: std.mem.Allocator): ([]u8)?! {
        if (!_.eatByte('"')) return null;
        const start = _.pos;
        let is_escaped: bool = false;
        while (_.pos < _.input.len) {
            const b = _.input[_.pos];
            if (is_escaped) {
                is_escaped = false;
                _.pos += 1;
            } else if (b == '\\') {
                is_escaped = true;
                _.pos += 1;
            } else if (b == '"') {
                const raw_inner = _.input[start.._.pos];
                _.pos += 1; // consume closing '"'
                let esc = escape(alloc, raw_inner)?;
                if (!esc.isOk()) {
                    return null;
                }
                if (esc.owned) {
                    return unsafe { @constCast(esc.text) };
                }
                return unsafe { alloc.dupe(u8, esc.text) }?;
            } else {
                _.pos += 1;
            }
        }
        // Unterminated string
        return null;
    }

    /// Parses a single-quoted character literal `'c'`.
    fn parseCharLiteral(*_): u21? {
        if (!_.eatByte('\'')) return null;
        if (_.pos >= _.input.len) return null;
        const b0 = _.input[_.pos];
        const seq_len: usize = std.unicode.utf8ByteSequenceLength(b0) catch return null;
        if (_.pos + seq_len >= _.input.len) return null;
        const cp: u21 = std.unicode.utf8Decode(_.input[_.pos .. _.pos + seq_len]) catch return null;
        _.pos += seq_len;
        if (!_.eatByte('\'')) return null;
        return cp;
    }

    /// Parses a dictionary key: either a quoted string or an identifier (`[A-Za-z0-9_-]+`).
    fn parseKey(*_, alloc: std.mem.Allocator): ([]u8)?! {
        _.skipWhitespace();
        if (_.peek() == '"') {
            return _.parseQuotedString(alloc);
        }
        const start = _.pos;
        while (_.pos < _.input.len && isIdentChar(_.input[_.pos])) {
            _.pos += 1;
        }
        if (_.pos == start) return null;
        return unsafe { alloc.dupe(u8, _.input[start.._.pos]) }?;
    }

    /// Parses an array `[v1, v2, ...]`.
    fn parseArray(*_, alloc: std.mem.Allocator): Value?! {
        if (_.depth >= MAX_PARSE_DEPTH) return null;
        if (!_.eatByte('[')) return null;
        _.depth += 1;
        defer _.depth -= 1;

        let arr = ManagedVec<Value>.init(alloc);
        errdefer {
            for (*item of arr.items) item.deinit(alloc);
            arr.deinit();
        }

        _.skipWhitespace();
        if (_.eatByte(']')) {
            return Value.fromArray(arr);
        }

        while (true) {
            _.skipWhitespace();
            if (_.eatByte(']')) {
                return Value.fromArray(arr);
            }
            const elem_opt = _.parseValueInner(alloc)?;
            const elem = elem_opt orelse {
                for (*item of arr.items) item.deinit(alloc);
                arr.deinit();
                return null;
            };
            arr.push(elem)?;
            _.skipWhitespace();
            if (_.eatByte(',')) {
                continue;
            }
            if (_.eatByte(']')) {
                return Value.fromArray(arr);
            }
            for (*item of arr.items) item.deinit(alloc);
            arr.deinit();
            return null;
        }
    }

    /// Parses an inline dictionary `{k1=v1, "k2"=v2}`.
    fn parseDict(*_, alloc: std.mem.Allocator): Value?! {
        if (_.depth >= MAX_PARSE_DEPTH) return null;
        if (!_.eatByte('{')) return null;
        _.depth += 1;
        defer _.depth -= 1;

        let dict = FigmentDict.init();
        errdefer dict.deinit(alloc);

        _.skipWhitespace();
        if (_.eatByte('}')) {
            return Value.fromDict(dict);
        }

        while (true) {
            _.skipWhitespace();
            if (_.eatByte('}')) {
                return Value.fromDict(dict);
            }
            const k_opt = _.parseKey(alloc)?;
            const k = k_opt orelse {
                dict.deinit(alloc);
                return null;
            };
            defer { unsafe { alloc.free(k); } }

            _.skipWhitespace();
            if (!_.eatByte('=')) {
                dict.deinit(alloc);
                return null;
            }
            _.skipWhitespace();

            const v_opt = _.parseValueInner(alloc)?;
            const v = v_opt orelse {
                dict.deinit(alloc);
                return null;
            };
            dict.insert(alloc, k, v)?;

            _.skipWhitespace();
            if (_.eatByte(',')) {
                continue;
            }
            if (_.eatByte('}')) {
                return Value.fromDict(dict);
            }
            dict.deinit(alloc);
            return null;
        }
    }

    /// Parses a single `Value` at the current cursor position.
    fn parseValueInner(*_, alloc: std.mem.Allocator): Value?! {
        _.skipWhitespace();
        const ch = _.peek() orelse return Value.fromStrOwned(alloc, "")?;

        let result: Value = Value.none();
        if (_.eatSlice("true")) {
            result = Value.fromBool(true);
        } else if (_.eatSlice("false")) {
            result = Value.fromBool(false);
        } else if (ch == '{') {
            const d_opt = _.parseDict(alloc)?;
            result = d_opt orelse return null;
        } else if (ch == '[') {
            const a_opt = _.parseArray(alloc)?;
            result = a_opt orelse return null;
        } else if (ch == '"') {
            const s_opt = _.parseQuotedString(alloc)?;
            const s = s_opt orelse return null;
            result = Value.adoptStr(s);
        } else if (ch == '\'') {
            const cp = _.parseCharLiteral() orelse return null;
            result = Value.fromChar(cp);
        } else {
            const start = _.pos;
            while (_.pos < _.input.len && !isSeparator(_.input[_.pos])) {
                _.pos += 1;
            }
            const raw = trim(_.input[start.._.pos]);
            if (std.mem.indexOfScalar(u8, raw, '.') != null) {
                if (fv := std.fmt.parseFloat(f64, raw) catch null) {
                    result = Value.fromF64(fv);
                    _.skipWhitespace();
                    return result;
                }
            }
            if (uv := std.fmt.parseInt(usize, raw, 10) catch null) {
                result = Value.fromUsize(uv);
            } else if (iv := std.fmt.parseInt(isize, raw, 10) catch null) {
                result = Value.fromIsize(iv);
            } else {
                result = Value.fromStrOwned(alloc, raw)?;
            }
        }

        _.skipWhitespace();
        return result;
    }
}

/// Parses `input` into a Figment `Value`, matching `Value::from_str` in upstream Figment.
/// Infallible on syntax errors: if structured parsing fails or leaves trailing tokens,
/// falls back to returning `Value.fromStrOwned(alloc, input)`.
pub fn parseValue(alloc: std.mem.Allocator, input: []const u8): Value! {
    let parser = ValueParser.init(input);
    const parsed_opt = parser.parseValueInner(alloc)?;
    if (val := parsed_opt) {
        if (parser.isEof()) {
            return val;
        }
        let mut_val = val;
        mut_val.deinit(alloc);
    }
    return Value.fromStrOwned(alloc, input);
}

/// Strictly parses `input` into a `Value`, returning `null` if structured parsing fails
/// or trailing tokens remain (does NOT fall back to raw string).
pub fn parseValueStrict(alloc: std.mem.Allocator, input: []const u8): Value?! {
    let parser = ValueParser.init(input);
    const parsed_opt = parser.parseValueInner(alloc)?;
    if (val := parsed_opt) {
        if (parser.isEof()) {
            return val;
        }
        let mut_val = val;
        mut_val.deinit(alloc);
    }
    return null;
}
