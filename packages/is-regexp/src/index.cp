// Source: npm/is-regexp@3.1.0 (https://github.com/sindresorhus/is-regexp, MIT) | Upstream LOC: 5 -> CP LOC: 150 (3000.0%)

const std = @import("std");

/// Canonical `Object.prototype.toString.call(...)` tag for JavaScript `RegExp` instances.
pub const REGEXP_TO_STRING_TAG: []const u8 = "[object RegExp]";

/// Runtime JavaScript value classification used to mirror `Object.prototype.toString`.
pub enum ValueKind {
    Null,
    Undefined,
    Boolean,
    Number,
    String,
    Array,
    Object,
    Function,
    RegExp,
    Date,
    Map,
    Set,
    Symbol,
    Error,
    Buffer,
}

/// Lightweight runtime value descriptor carrying a `ValueKind` and optional `Symbol.toStringTag`.
pub struct ValueTag {
    pub kind: ValueKind,
    pub to_string_tag: ([]const u8)?,

    /// Construct a `ValueTag` representing a `RegExp` instance.
    pub static fn regexp() -> ValueTag {
        return ValueTag{
            .kind = .RegExp,
            .to_string_tag = null,
        };
    }

    /// Construct a `ValueTag` from a `ValueKind`.
    pub static fn of(kind: ValueKind) -> ValueTag {
        return ValueTag{
            .kind = kind,
            .to_string_tag = null,
        };
    }

    /// Construct a `ValueTag` with an explicit `Object.prototype.toString` tag string.
    pub static fn fromTag(tag: []const u8) -> ValueTag {
        return ValueTag{
            .kind = .Object,
            .to_string_tag = tag,
        };
    }

    /// Return the `Object.prototype.toString.call(value)` representation.
    pub fn objectToString() -> []const u8 {
        if (_.to_string_tag != null) {
            return _.to_string_tag.?;
        }
        return switch (_.kind) {
            .Null => "[object Null]",
            .Undefined => "[object Undefined]",
            .Boolean => "[object Boolean]",
            .Number => "[object Number]",
            .String => "[object String]",
            .Array => "[object Array]",
            .Object => "[object Object]",
            .Function => "[object Function]",
            .RegExp => REGEXP_TO_STRING_TAG,
            .Date => "[object Date]",
            .Map => "[object Map]",
            .Set => "[object Set]",
            .Symbol => "[object Symbol]",
            .Error => "[object Error]",
            .Buffer => "[object Uint8Array]",
        };
    }
}

/// Check if a `Object.prototype.toString` tag string equals `"[object RegExp]"`.
pub fn isRegexpTag(tag: []const u8) -> bool {
    return std.mem.eql(u8, tag, REGEXP_TO_STRING_TAG);
}

/// Check if a value is a regular expression.
/// Mirrors `export default function isRegexp(value)` from `npm/is-regexp@3.1.0`:
/// `Object.prototype.toString.call(value) === '[object RegExp]'`.
pub fn isRegexp(value: ValueTag) -> bool {
    return isRegexpTag(value.objectToString());
}

/// Check if a string is a syntactically valid JavaScript regular expression literal (`/pattern/flags`).
pub fn isRegexpLiteral(input: []const u8) -> bool {
    if (input.len < 2 or input[0] != '/') {
        return false;
    }
    let in_class = false;
    let escaped = false;
    let close_idx: usize? = null;
    let i: usize = 1;
    while (i < input.len) {
        const ch = input[i];
        if (escaped) {
            escaped = false;
            i += 1;
            continue;
        }
        if (ch == '\\') {
            escaped = true;
            i += 1;
            continue;
        }
        if (ch == '\n' or ch == '\r') {
            return false;
        }
        if (ch == '[') {
            in_class = true;
        } else if (ch == ']' and in_class) {
            in_class = false;
        } else if (ch == '/' and !in_class) {
            close_idx = i;
            break;
        }
        i += 1;
    }
    if (close_idx == null or in_class or escaped) {
        return false;
    }
    if (close_idx.? == 1) {
        // Empty `//` is a single-line comment in JS, not a RegExp literal.
        return false;
    }
    let seen_flags: u32 = 0;
    let f = close_idx.? + 1;
    while (f < input.len) {
        const ch = input[f];
        const valid = (ch == 'd' or ch == 'g' or ch == 'i' or ch == 'm' or ch == 's' or ch == 'u' or ch == 'v' or ch == 'y');
        if (!valid) {
            return false;
        }
        const bit: u32 = @as(u32, 1) << @as(u5, @intCast(ch - 'a'));
        if ((seen_flags & bit) != 0) {
            return false;
        }
        seen_flags |= bit;
        f += 1;
    }
    return true;
}
