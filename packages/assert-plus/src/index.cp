// Source: npm/assert-plus@1.0.0 (https://github.com/mcavage/node-assert-plus, MIT) | Upstream LOC: 211 -> CP LOC: 534 (253.1%)

const std = @import("std");

/// Error set returned when an assertion fails.
pub const AssertError = error{
    AssertionError,
    OutOfMemory,
};

/// Metadata describing a failed assertion (mirrors Node's `assert.AssertionError`).
pub struct AssertionFailure {
    pub message: []const u8,
    pub actual: []const u8,
    pub expected: []const u8,
    pub operator: []const u8,
}

/// Dynamic value wrapper representing JavaScript runtime types checked by `assert-plus`.
pub union Value {
    bool_val: bool,
    func_val: usize,
    string_val: []const u8,
    object_val: usize,
    number_val: f64,
    buffer_val: []const u8,
    array_val: []const Value,
    stream_val: usize,
    date_val: i64,
    regexp_val: []const u8,
    null_val: u8,
    undefined_val: u8,

    /// Return JS `typeof (arg)` string for this value.
    pub fn typeName(): []const u8 {
        switch (_) {
            .bool_val => return "boolean",
            .func_val => return "function",
            .string_val => return "string",
            .object_val => return "object",
            .number_val => return "number",
            .buffer_val => return "object",
            .array_val => return "object",
            .stream_val => return "object",
            .date_val => return "object",
            .regexp_val => return "object",
            .null_val => return "object",
            .undefined_val => return "undefined",
        }
    }

    /// Return JS `Object.prototype.toString.call(arg).slice(8, -1)` class name.
    pub fn className(): []const u8 {
        switch (_) {
            .bool_val => return "Boolean",
            .func_val => return "Function",
            .string_val => return "String",
            .object_val => return "Object",
            .number_val => return "Number",
            .buffer_val => return "Uint8Array",
            .array_val => return "Array",
            .stream_val => return "Stream",
            .date_val => return "Date",
            .regexp_val => return "RegExp",
            .null_val => return "Null",
            .undefined_val => return "Undefined",
        }
    }

    /// Returns true if the value is `null` or `undefined`.
    pub fn isNullOrUndefined(): bool {
        switch (_) {
            .null_val, .undefined_val => return true,
            else => return false,
        }
    }

    /// Loose/strict equality helper for `equal` / `strictEqual`.
    pub fn eql(other: Value): bool {
        switch (_) {
            .bool_val => |a| switch (other) {
                .bool_val => |b| return a == b,
                else => return false,
            },
            .func_val => |a| switch (other) {
                .func_val => |b| return a == b,
                else => return false,
            },
            .string_val => |a| switch (other) {
                .string_val => |b| return std.mem.eql(u8, a, b),
                else => return false,
            },
            .object_val => |a| switch (other) {
                .object_val => |b| return a == b,
                else => return false,
            },
            .number_val => |a| switch (other) {
                .number_val => |b| return a == b,
                else => return false,
            },
            .buffer_val => |a| switch (other) {
                .buffer_val => |b| return std.mem.eql(u8, a, b),
                else => return false,
            },
            .array_val => |a| switch (other) {
                .array_val => |b| {
                    if (a.len != b.len) return false;
                    let i: usize = 0;
                    while (i < a.len) {
                        if (!a[i].eql(b[i])) return false;
                        i += 1;
                    }
                    return true;
                },
                else => return false,
            },
            .stream_val => |a| switch (other) {
                .stream_val => |b| return a == b,
                else => return false,
            },
            .date_val => |a| switch (other) {
                .date_val => |b| return a == b,
                else => return false,
            },
            .regexp_val => |a| switch (other) {
                .regexp_val => |b| return std.mem.eql(u8, a, b),
                else => return false,
            },
            .null_val => switch (other) {
                .null_val => return true,
                else => return false,
            },
            .undefined_val => switch (other) {
                .undefined_val => return true,
                else => return false,
            },
        }
    }
}

/// Check if `c` is an ASCII hexadecimal digit `[a-fA-F0-9]`.
fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

/// Mirrors `UUID_REGEXP = /^[a-fA-F0-9]{8}-[a-fA-F0-9]{4}-[a-fA-F0-9]{4}-[a-fA-F0-9]{4}-[a-fA-F0-9]{12}$/`.
pub fn isUuid(s: []const u8): bool {
    if (s.len != 36) return false;
    let i: usize = 0;
    while (i < 36) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (s[i] != '-') return false;
        } else {
            if (!isHexDigit(s[i])) return false;
        }
        i += 1;
    }
    return true;
}

/// Mirrors `_capitalize(str)`: uppercase the first character of `str`.
pub fn capitalize(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    if (str.len == 0) return try allocator.dupe(u8, "");
    let out = try allocator.dupe(u8, str);
    out[0] = std.ascii.toUpper(out[0]);
    return out;
}

/// Format `"<name> (<expected>) is required"` matching upstream `_toss`.
pub fn formatAssertionMessage(allocator: std.mem.Allocator, name: []const u8, expected: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{s} ({s}) is required", .{ name, expected });
}

/// Enumeration of all 12 type validators in `assert-plus`.
pub enum TypeKind {
    bool_t,
    func_t,
    string_t,
    object_t,
    number_t,
    finite_t,
    buffer_t,
    array_t,
    stream_t,
    date_t,
    regexp_t,
    uuid_t,

    /// Check whether `val` satisfies this type predicate.
    pub fn check(val: Value): bool {
        switch (_) {
            .bool_t => switch (val) {
                .bool_val => return true,
                else => return false,
            },
            .func_t => switch (val) {
                .func_val => return true,
                else => return false,
            },
            .string_t => switch (val) {
                .string_val => return true,
                else => return false,
            },
            .object_t => switch (val) {
                .object_val, .buffer_val, .array_val, .stream_val, .date_val, .regexp_val => return true,
                else => return false,
            },
            .number_t => switch (val) {
                .number_val => |n| return !std.math.isNan(n),
                else => return false,
            },
            .finite_t => switch (val) {
                .number_val => |n| return !std.math.isNan(n) && std.math.isFinite(n),
                else => return false,
            },
            .buffer_t => switch (val) {
                .buffer_val => return true,
                else => return false,
            },
            .array_t => switch (val) {
                .array_val => return true,
                else => return false,
            },
            .stream_t => switch (val) {
                .stream_val => return true,
                else => return false,
            },
            .date_t => switch (val) {
                .date_val => return true,
                else => return false,
            },
            .regexp_t => switch (val) {
                .regexp_val => return true,
                else => return false,
            },
            .uuid_t => switch (val) {
                .string_val => |s| return isUuid(s),
                else => return false,
            },
        }
    }

    /// Canonical type name used in assertion messages.
    pub fn typeLabel(): []const u8 {
        switch (_) {
            .bool_t => return "bool",
            .func_t => return "func",
            .string_t => return "string",
            .object_t => return "object",
            .number_t => return "number",
            .finite_t => return "finite",
            .buffer_t => return "buffer",
            .array_t => return "array",
            .stream_t => return "stream",
            .date_t => return "date",
            .regexp_t => return "regexp",
            .uuid_t => return "uuid",
        }
    }

    /// Array expected label (`[bool]`, `[string]`, etc.).
    pub fn arrayLabel(): []const u8 {
        switch (_) {
            .bool_t => return "[bool]",
            .func_t => return "[func]",
            .string_t => return "[string]",
            .object_t => return "[object]",
            .number_t => return "[number]",
            .finite_t => return "[finite]",
            .buffer_t => return "[buffer]",
            .array_t => return "[array]",
            .stream_t => return "[stream]",
            .date_t => return "[date]",
            .regexp_t => return "[regexp]",
            .uuid_t => return "[uuid]",
        }
    }

    /// Operator string recorded in `AssertionFailure`.
    pub fn operatorName(): []const u8 {
        switch (_) {
            .buffer_t => return "Buffer.isBuffer",
            .array_t => return "Array.isArray",
            .stream_t, .date_t, .regexp_t => return "instanceof",
            .uuid_t => return "isUUID",
            else => return "===",
        }
    }

    /// Whether this type reports `_getClass(arg)` instead of `typeof (arg)`.
    pub fn usesClassName(): bool {
        switch (_) {
            .stream_t, .date_t, .regexp_t => return true,
            else => return false,
        }
    }
}

/// Configured `assert-plus` instance supporting `ndebug` (`NODE_NDEBUG`) no-op mode.
pub struct AssertPlus {
    pub ndebug: bool,
    pub last_failure: AssertionFailure?,

    /// Mirrors `_setExports(ndebug)`.
    pub static fn init(ndebug: bool): AssertPlus {
        return AssertPlus {
            ndebug: ndebug,
            last_failure: null,
        };
    }

    /// Mirrors `process.env.NODE_NDEBUG` auto-detection.
    pub static fn fromEnv(): AssertPlus {
        const env_val = std.c.getenv("NODE_NDEBUG");
        const is_ndebug = env_val != null && std.mem.span(env_val.?).len > 0;
        return AssertPlus.init(is_ndebug);
    }

    fn toss(*_, msg: []const u8, expected: []const u8, op: []const u8, actual: []const u8): AssertError!bool {
        _.last_failure = AssertionFailure {
            message: msg,
            actual: actual,
            expected: expected,
            operator: op,
        };
        return AssertError.AssertionError;
    }

    fn checkSingle(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (!kind.check(arg)) {
            const actual = if (kind.usesClassName()) arg.className() else arg.typeName();
            return _.toss(msg, kind.typeLabel(), kind.operatorName(), actual);
        }
        return true;
    }

    fn checkOptional(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (arg.isNullOrUndefined()) return true;
        if (!kind.check(arg)) {
            const actual = if (kind.usesClassName()) arg.className() else arg.typeName();
            return _.toss(msg, kind.typeLabel(), kind.operatorName(), actual);
        }
        return true;
    }

    fn checkArrayOf(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        const actual = if (kind.usesClassName()) arg.className() else arg.typeName();
        switch (arg) {
            .array_val => |elems| {
                let i: usize = 0;
                while (i < elems.len) {
                    if (!kind.check(elems[i])) {
                        return _.toss(msg, kind.arrayLabel(), kind.operatorName(), actual);
                    }
                    i += 1;
                }
                return true;
            },
            else => return _.toss(msg, kind.arrayLabel(), kind.operatorName(), actual),
        }
    }

    fn checkOptionalArrayOf(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (arg.isNullOrUndefined()) return true;
        return _.checkArrayOf(kind, arg, msg);
    }

    // --- Built-in assert re-exports ---

    pub fn ok(*_, arg: bool, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (!arg) return _.toss(msg, "true", "===", "false");
        return true;
    }

    pub fn equal(*_, a: Value, b: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (!a.eql(b)) return _.toss(msg, b.typeName(), "==", a.typeName());
        return true;
    }

    pub fn notEqual(*_, a: Value, b: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (a.eql(b)) return _.toss(msg, b.typeName(), "!=", a.typeName());
        return true;
    }

    pub fn strictEqual(*_, a: Value, b: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (!a.eql(b)) return _.toss(msg, b.typeName(), "===", a.typeName());
        return true;
    }

    pub fn notStrictEqual(*_, a: Value, b: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        if (a.eql(b)) return _.toss(msg, b.typeName(), "!==", a.typeName());
        return true;
    }

    pub fn fail(*_, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        return _.toss(msg, "fail", "fail", "fail");
    }

    // --- Standard 12 type checks ---

    pub fn assertBool(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.bool_t, arg, msg); }
    pub fn func(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.func_t, arg, msg); }
    pub fn string(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.string_t, arg, msg); }
    pub fn object(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.object_t, arg, msg); }
    pub fn number(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.number_t, arg, msg); }
    pub fn finite(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.finite_t, arg, msg); }
    pub fn buffer(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.buffer_t, arg, msg); }
    pub fn array(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.array_t, arg, msg); }
    pub fn stream(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.stream_t, arg, msg); }
    pub fn date(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.date_t, arg, msg); }
    pub fn regexp(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.regexp_t, arg, msg); }
    pub fn uuid(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkSingle(.uuid_t, arg, msg); }

    // --- Optional 12 type checks ---

    pub fn optionalBool(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.bool_t, arg, msg); }
    pub fn optionalFunc(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.func_t, arg, msg); }
    pub fn optionalString(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.string_t, arg, msg); }
    pub fn optionalObject(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.object_t, arg, msg); }
    pub fn optionalNumber(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.number_t, arg, msg); }
    pub fn optionalFinite(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.finite_t, arg, msg); }
    pub fn optionalBuffer(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.buffer_t, arg, msg); }
    pub fn optionalArray(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.array_t, arg, msg); }
    pub fn optionalStream(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.stream_t, arg, msg); }
    pub fn optionalDate(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.date_t, arg, msg); }
    pub fn optionalRegexp(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.regexp_t, arg, msg); }
    pub fn optionalUuid(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptional(.uuid_t, arg, msg); }

    // --- arrayOf 12 type checks ---

    pub fn arrayOfBool(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.bool_t, arg, msg); }
    pub fn arrayOfFunc(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.func_t, arg, msg); }
    pub fn arrayOfString(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.string_t, arg, msg); }
    pub fn arrayOfObject(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.object_t, arg, msg); }
    pub fn arrayOfNumber(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.number_t, arg, msg); }
    pub fn arrayOfFinite(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.finite_t, arg, msg); }
    pub fn arrayOfBuffer(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.buffer_t, arg, msg); }
    pub fn arrayOfArray(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.array_t, arg, msg); }
    pub fn arrayOfStream(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.stream_t, arg, msg); }
    pub fn arrayOfDate(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.date_t, arg, msg); }
    pub fn arrayOfRegexp(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.regexp_t, arg, msg); }
    pub fn arrayOfUuid(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkArrayOf(.uuid_t, arg, msg); }

    // --- optionalArrayOf 12 type checks ---

    pub fn optionalArrayOfBool(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.bool_t, arg, msg); }
    pub fn optionalArrayOfFunc(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.func_t, arg, msg); }
    pub fn optionalArrayOfString(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.string_t, arg, msg); }
    pub fn optionalArrayOfObject(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.object_t, arg, msg); }
    pub fn optionalArrayOfNumber(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.number_t, arg, msg); }
    pub fn optionalArrayOfFinite(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.finite_t, arg, msg); }
    pub fn optionalArrayOfBuffer(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.buffer_t, arg, msg); }
    pub fn optionalArrayOfArray(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.array_t, arg, msg); }
    pub fn optionalArrayOfStream(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.stream_t, arg, msg); }
    pub fn optionalArrayOfDate(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.date_t, arg, msg); }
    pub fn optionalArrayOfRegexp(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.regexp_t, arg, msg); }
    pub fn optionalArrayOfUuid(*_, arg: Value, msg: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.uuid_t, arg, msg); }
}

/// Factory function mirroring `_setExports(ndebug)`.
pub fn setExports(ndebug: bool): AssertPlus {
    return AssertPlus.init(ndebug);
}

// --- Top-level module convenience exports (default ndebug = false) ---

pub fn ok(arg: bool, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.ok(arg, msg); }
pub fn equal(a: Value, b: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.equal(a, b, msg); }
pub fn notEqual(a: Value, b: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.notEqual(a, b, msg); }
pub fn strictEqual(a: Value, b: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.strictEqual(a, b, msg); }
pub fn notStrictEqual(a: Value, b: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.notStrictEqual(a, b, msg); }
pub fn fail(msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.fail(msg); }

pub fn assertBool(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.assertBool(arg, msg); }
pub fn func(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.func(arg, msg); }
pub fn assertString(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.string(arg, msg); }
pub fn object(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.object(arg, msg); }
pub fn number(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.number(arg, msg); }
pub fn finite(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.finite(arg, msg); }
pub fn buffer(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.buffer(arg, msg); }
pub fn array(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.array(arg, msg); }
pub fn stream(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.stream(arg, msg); }
pub fn date(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.date(arg, msg); }
pub fn regexp(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.regexp(arg, msg); }
pub fn uuid(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.uuid(arg, msg); }

pub fn optionalBool(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalBool(arg, msg); }
pub fn optionalFunc(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalFunc(arg, msg); }
pub fn optionalString(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalString(arg, msg); }
pub fn optionalObject(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalObject(arg, msg); }
pub fn optionalNumber(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalNumber(arg, msg); }
pub fn optionalFinite(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalFinite(arg, msg); }
pub fn optionalBuffer(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalBuffer(arg, msg); }
pub fn optionalArray(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArray(arg, msg); }
pub fn optionalStream(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalStream(arg, msg); }
pub fn optionalDate(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalDate(arg, msg); }
pub fn optionalRegexp(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalRegexp(arg, msg); }
pub fn optionalUuid(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalUuid(arg, msg); }

pub fn arrayOfBool(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfBool(arg, msg); }
pub fn arrayOfFunc(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfFunc(arg, msg); }
pub fn arrayOfString(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfString(arg, msg); }
pub fn arrayOfObject(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfObject(arg, msg); }
pub fn arrayOfNumber(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfNumber(arg, msg); }
pub fn arrayOfFinite(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfFinite(arg, msg); }
pub fn arrayOfBuffer(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfBuffer(arg, msg); }
pub fn arrayOfArray(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfArray(arg, msg); }
pub fn arrayOfStream(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfStream(arg, msg); }
pub fn arrayOfDate(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfDate(arg, msg); }
pub fn arrayOfRegexp(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfRegexp(arg, msg); }
pub fn arrayOfUuid(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.arrayOfUuid(arg, msg); }

pub fn optionalArrayOfBool(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfBool(arg, msg); }
pub fn optionalArrayOfFunc(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfFunc(arg, msg); }
pub fn optionalArrayOfString(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfString(arg, msg); }
pub fn optionalArrayOfObject(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfObject(arg, msg); }
pub fn optionalArrayOfNumber(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfNumber(arg, msg); }
pub fn optionalArrayOfFinite(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfFinite(arg, msg); }
pub fn optionalArrayOfBuffer(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfBuffer(arg, msg); }
pub fn optionalArrayOfArray(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfArray(arg, msg); }
pub fn optionalArrayOfStream(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfStream(arg, msg); }
pub fn optionalArrayOfDate(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfDate(arg, msg); }
pub fn optionalArrayOfRegexp(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfRegexp(arg, msg); }
pub fn optionalArrayOfUuid(arg: Value, msg: []const u8): AssertError!bool { let ap = AssertPlus.init(false); return ap.optionalArrayOfUuid(arg, msg); }
