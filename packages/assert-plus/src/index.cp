// Source: npm/assert-plus@1.0.0 (https://github.com/mcavage/node-assert-plus, MIT) | Upstream LOC: 211 -> CP LOC: 233 (110.4%)
const std = @import("std");

pub const AssertError = error{ AssertionError, OutOfMemory };
pub struct AssertionFailure { pub message: []const u8, pub actual: []const u8, pub expected: []const u8, pub operator: []const u8 }

pub union(enum) Value {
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

    pub fn typeName(): []const u8 {
        return switch (_) {
            .bool_val => "boolean", .func_val => "function", .string_val => "string",
            .number_val => "number", .undefined_val => "undefined", else => "object",
        };
    }

    pub fn className(): []const u8 {
        return switch (_) {
            .bool_val => "Boolean", .func_val => "Function", .string_val => "String",
            .object_val => "Object", .number_val => "Number", .buffer_val => "Uint8Array",
            .array_val => "Array", .stream_val => "Stream", .date_val => "Date",
            .regexp_val => "RegExp", .null_val => "Null", .undefined_val => "Undefined",
        };
    }

    pub fn isNullOrUndefined(): bool { return switch (_) { .null_val, .undefined_val => true, else => false }; }

    pub fn eql(other: Value): bool {
        return switch (_) {
            .bool_val => |a| switch (other) { .bool_val => |b| a == b, else => false },
            .func_val => |a| switch (other) { .func_val => |b| a == b, else => false },
            .string_val => |a| switch (other) { .string_val => |b| std.mem.eql(u8, a, b), else => false },
            .object_val => |a| switch (other) { .object_val => |b| a == b, else => false },
            .number_val => |a| switch (other) { .number_val => |b| a == b, else => false },
            .buffer_val => |a| switch (other) { .buffer_val => |b| std.mem.eql(u8, a, b), else => false },
            .array_val => |a| switch (other) {
                .array_val => |b| blk: {
                    if (a.len != b.len) break :blk false;
                    let i: usize = 0;
                    while (i < a.len) { if (!a[i].eql(b[i])) break :blk false; i += 1; }
                    break :blk true;
                },
                else => false,
            },
            .stream_val => |a| switch (other) { .stream_val => |b| a == b, else => false },
            .date_val => |a| switch (other) { .date_val => |b| a == b, else => false },
            .regexp_val => |a| switch (other) { .regexp_val => |b| std.mem.eql(u8, a, b), else => false },
            .null_val => switch (other) { .null_val => true, else => false },
            .undefined_val => switch (other) { .undefined_val => true, else => false },
        };
    }
}

pub fn isUuid(s: []const u8): bool {
    if (s.len != 36) return false;
    let i: usize = 0;
    while (i < 36) {
        const c = s[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) { if (c != '-') return false; }
        else if (!std.ascii.isHex(c)) return false;
        i += 1;
    }
    return true;
}

pub fn capitalize(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    let out = try unsafe { allocator.dupe(u8, str) };
    if (out.len > 0) out[0] = std.ascii.toUpper(out[0]);
    return out;
}

pub fn formatAssertionMessage(allocator: std.mem.Allocator, name: []const u8, expected: []const u8): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{s} ({s}) is required", .{ name, expected });
}

pub enum TypeKind {
    bool_t, func_t, string_t, object_t, number_t, finite_t,
    buffer_t, array_t, stream_t, date_t, regexp_t, uuid_t,

    pub fn check(val: Value): bool {
        return switch (_) {
            .bool_t => switch (val) { .bool_val => true, else => false },
            .func_t => switch (val) { .func_val => true, else => false },
            .string_t => switch (val) { .string_val => true, else => false },
            .object_t => switch (val) { .object_val, .buffer_val, .array_val, .stream_val, .date_val, .regexp_val => true, else => false },
            .number_t => switch (val) { .number_val => |n| !std.math.isNan(n), else => false },
            .finite_t => switch (val) { .number_val => |n| !std.math.isNan(n) && std.math.isFinite(n), else => false },
            .buffer_t => switch (val) { .buffer_val => true, else => false },
            .array_t => switch (val) { .array_val => true, else => false },
            .stream_t => switch (val) { .stream_val => true, else => false },
            .date_t => switch (val) { .date_val => true, else => false },
            .regexp_t => switch (val) { .regexp_val => true, else => false },
            .uuid_t => switch (val) { .string_val => |s| isUuid(s), else => false },
        };
    }

    pub fn typeLabel(): []const u8 {
        return switch (_) {
            .bool_t => "bool", .func_t => "func", .string_t => "string", .object_t => "object",
            .number_t => "number", .finite_t => "finite", .buffer_t => "buffer", .array_t => "array",
            .stream_t => "stream", .date_t => "date", .regexp_t => "regexp", .uuid_t => "uuid",
        };
    }

    pub fn arrayLabel(): []const u8 {
        return switch (_) {
            .bool_t => "[bool]", .func_t => "[func]", .string_t => "[string]", .object_t => "[object]",
            .number_t => "[number]", .finite_t => "[finite]", .buffer_t => "[buffer]", .array_t => "[array]",
            .stream_t => "[stream]", .date_t => "[date]", .regexp_t => "[regexp]", .uuid_t => "[uuid]",
        };
    }

    pub fn operatorName(): []const u8 {
        return switch (_) {
            .buffer_t => "Buffer.isBuffer", .array_t => "Array.isArray",
            .stream_t, .date_t, .regexp_t => "instanceof", .uuid_t => "isUUID", else => "===",
        };
    }

    pub fn usesClassName(): bool { return switch (_) { .stream_t, .date_t, .regexp_t => true, else => false }; }
}

pub struct AssertPlus {
    pub ndebug: bool,
    pub last_failure: AssertionFailure?,

    pub static fn init(ndebug: bool): AssertPlus { return AssertPlus { ndebug: ndebug, last_failure: null }; }
    pub static fn fromEnv(): AssertPlus {
        const env_val = std.c.getenv("NODE_NDEBUG");
        return AssertPlus.init(env_val != null && std.mem.span(env_val.?).len > 0);
    }

    fn toss(*_, msg: []const u8, expected: []const u8, op: []const u8, actual: []const u8): AssertError!bool {
        _.last_failure = AssertionFailure { message: msg, actual: actual, expected: expected, operator: op };
        return AssertError.AssertionError;
    }

    pub fn checkSingle(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug || kind.check(arg)) return true;
        return _.toss(msg, kind.typeLabel(), kind.operatorName(), if (kind.usesClassName()) arg.className() else arg.typeName());
    }
    pub fn checkOptional(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug || arg.isNullOrUndefined()) return true;
        return _.checkSingle(kind, arg, msg);
    }
    pub fn checkArrayOf(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug) return true;
        const actual = if (kind.usesClassName()) arg.className() else arg.typeName();
        switch (arg) {
            .array_val => |elems| {
                for (e of elems) { if (!kind.check(e)) return _.toss(msg, kind.arrayLabel(), kind.operatorName(), actual); }
                return true;
            },
            else => return _.toss(msg, kind.arrayLabel(), kind.operatorName(), actual),
        }
    }
    pub fn checkOptionalArrayOf(*_, kind: TypeKind, arg: Value, msg: []const u8): AssertError!bool {
        if (_.ndebug || arg.isNullOrUndefined()) return true;
        return _.checkArrayOf(kind, arg, msg);
    }

    pub fn ok(*_, arg: bool, msg: []const u8): AssertError!bool { return if (_.ndebug || arg) true else _.toss(msg, "true", "===", "false"); }
    pub fn equal(*_, a: Value, b: Value, msg: []const u8): AssertError!bool { return if (_.ndebug || a.eql(b)) true else _.toss(msg, b.typeName(), "==", a.typeName()); }
    pub fn notEqual(*_, a: Value, b: Value, msg: []const u8): AssertError!bool { return if (_.ndebug || !a.eql(b)) true else _.toss(msg, b.typeName(), "!=", a.typeName()); }
    pub fn strictEqual(*_, a: Value, b: Value, msg: []const u8): AssertError!bool { return if (_.ndebug || a.eql(b)) true else _.toss(msg, b.typeName(), "===", a.typeName()); }
    pub fn notStrictEqual(*_, a: Value, b: Value, msg: []const u8): AssertError!bool { return if (_.ndebug || !a.eql(b)) true else _.toss(msg, b.typeName(), "!==", a.typeName()); }
    pub fn fail(*_, msg: []const u8): AssertError!bool { return if (_.ndebug) true else _.toss(msg, "fail", "fail", "fail"); }

    pub fn assertBool(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.bool_t, a, m); }
    pub fn func(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.func_t, a, m); }
    pub fn string(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.string_t, a, m); }
    pub fn object(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.object_t, a, m); }
    pub fn number(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.number_t, a, m); }
    pub fn finite(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.finite_t, a, m); }
    pub fn buffer(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.buffer_t, a, m); }
    pub fn array(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.array_t, a, m); }
    pub fn stream(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.stream_t, a, m); }
    pub fn date(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.date_t, a, m); }
    pub fn regexp(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.regexp_t, a, m); }
    pub fn uuid(*_, a: Value, m: []const u8): AssertError!bool { return _.checkSingle(.uuid_t, a, m); }

    pub fn optionalBool(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.bool_t, a, m); }
    pub fn optionalFunc(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.func_t, a, m); }
    pub fn optionalString(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.string_t, a, m); }
    pub fn optionalObject(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.object_t, a, m); }
    pub fn optionalNumber(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.number_t, a, m); }
    pub fn optionalFinite(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.finite_t, a, m); }
    pub fn optionalBuffer(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.buffer_t, a, m); }
    pub fn optionalArray(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.array_t, a, m); }
    pub fn optionalStream(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.stream_t, a, m); }
    pub fn optionalDate(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.date_t, a, m); }
    pub fn optionalRegexp(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.regexp_t, a, m); }
    pub fn optionalUuid(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptional(.uuid_t, a, m); }

    pub fn arrayOfBool(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.bool_t, a, m); }
    pub fn arrayOfFunc(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.func_t, a, m); }
    pub fn arrayOfString(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.string_t, a, m); }
    pub fn arrayOfObject(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.object_t, a, m); }
    pub fn arrayOfNumber(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.number_t, a, m); }
    pub fn arrayOfFinite(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.finite_t, a, m); }
    pub fn arrayOfBuffer(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.buffer_t, a, m); }
    pub fn arrayOfArray(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.array_t, a, m); }
    pub fn arrayOfStream(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.stream_t, a, m); }
    pub fn arrayOfDate(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.date_t, a, m); }
    pub fn arrayOfRegexp(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.regexp_t, a, m); }
    pub fn arrayOfUuid(*_, a: Value, m: []const u8): AssertError!bool { return _.checkArrayOf(.uuid_t, a, m); }

    pub fn optionalArrayOfBool(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.bool_t, a, m); }
    pub fn optionalArrayOfFunc(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.func_t, a, m); }
    pub fn optionalArrayOfString(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.string_t, a, m); }
    pub fn optionalArrayOfObject(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.object_t, a, m); }
    pub fn optionalArrayOfNumber(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.number_t, a, m); }
    pub fn optionalArrayOfFinite(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.finite_t, a, m); }
    pub fn optionalArrayOfBuffer(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.buffer_t, a, m); }
    pub fn optionalArrayOfArray(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.array_t, a, m); }
    pub fn optionalArrayOfStream(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.stream_t, a, m); }
    pub fn optionalArrayOfDate(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.date_t, a, m); }
    pub fn optionalArrayOfRegexp(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.regexp_t, a, m); }
    pub fn optionalArrayOfUuid(*_, a: Value, m: []const u8): AssertError!bool { return _.checkOptionalArrayOf(.uuid_t, a, m); }
}

pub fn setExports(ndebug: bool): AssertPlus { return AssertPlus.init(ndebug); }
