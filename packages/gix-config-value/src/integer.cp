// packages/gix-config-value/src/integer.cp — Git-config integer parsing with base detection and k/m/g suffixes

const std = @import("std");
import { isValidUtf8, isCharBoundary } from "cap:utf8";
import { ErrorKind, ConfigValueError } from "./error.cp";

pub const INT_ERR_MSG: []const u8 =
    "Integers needs to be positive or negative numbers which may have a suffix like 1k, 42, or 50G";
pub const INT_OVERFLOW_MSG: []const u8 = "integer suffix multiplication overflows `i64`";
pub const INT_OUT_OF_RANGE_MSG: []const u8 = "integer is out of range for target type";

/// Integer suffixes supported by `git-config` (base-2 units: k=2^10, m=2^20, g=2^30).
pub enum Suffix {
    Kibi,
    Mebi,
    Gibi,

    pub fn bitwiseOffset(): usize {
        if (_ == Suffix.Kibi) return 10;
        if (_ == Suffix.Mebi) return 20;
        return 30;
    }

    pub fn multiplier(): i64 {
        if (_ == Suffix.Kibi) return 1024;
        if (_ == Suffix.Mebi) return 1024 * 1024;
        return 1024 * 1024 * 1024;
    }

    pub fn asStr(): []const u8 {
        if (_ == Suffix.Kibi) return "k";
        if (_ == Suffix.Mebi) return "m";
        return "g";
    }

    pub fn order(): u8 {
        if (_ == Suffix.Kibi) return 0;
        if (_ == Suffix.Mebi) return 1;
        return 2;
    }

    pub static fn tryFromBytes(input: []const u8): Suffix? {
        if (input.len != 1) {
            return null;
        }
        const b = input[0];
        if (b == 'k' || b == 'K') return Suffix.Kibi;
        if (b == 'm' || b == 'M') return Suffix.Mebi;
        if (b == 'g' || b == 'G') return Suffix.Gibi;
        return null;
    }

    pub static fn tryFromStr(s: []const u8): Suffix? {
        return Suffix.tryFromBytes(s);
    }
}

pub struct IntegerResult {
    pub value: Integer = Integer {},
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub struct I64Result {
    pub value: i64 = 0,
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub struct U64Result {
    pub value: u64 = 0,
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub struct I32Result {
    pub value: i32 = 0,
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub struct U32Result {
    pub value: u32 = 0,
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub struct UsizeResult {
    pub value: usize = 0,
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub struct IsizeResult {
    pub value: isize = 0,
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

fn digitValue(b: u8, radix: u8): u8? {
    let val: u8 = 0;
    if (b >= '0' && b <= '9') {
        val = b - '0';
    } else if (b >= 'a' && b <= 'f') {
        val = b - 'a' + 10;
    } else if (b >= 'A' && b <= 'F') {
        val = b - 'A' + 10;
    } else {
        return null;
    }
    if (val >= radix) {
        return null;
    }
    return val;
}

fn parseMagnitudeRadix(digits: []const u8, radix: u8): i128? {
    if (digits.len == 0) {
        return null;
    }
    let acc: i128 = 0;
    const base: i128 = @as(i128, radix);
    const max_abs: i128 = 9223372036854775808;
    for (i of 0..digits.len) {
        const d = digitValue(digits[i], radix) ?? return null;
        acc = acc * base + @as(i128, d);
        if (acc > max_abs) {
            return null;
        }
    }
    return acc;
}

/// Parse `input` the way `git_parse_signed()` does (`strtoimax` with base 0):
/// optional sign, then hex (`0x`/`0X`), binary (`0b`/`0B`), octal (`0`), or decimal.
pub fn parseLikeGit(input: []const u8): i64? {
    if (input.len == 0) {
        return null;
    }

    let negative: bool = false;
    let rest: []const u8 = input;
    if (input[0] == '+') {
        rest = input[1..];
    } else if (input[0] == '-') {
        negative = true;
        rest = input[1..];
    }

    if (rest.len == 0) {
        return null;
    }

    let digits: []const u8 = rest;
    let radix: u8 = 10;

    if (rest[0] == '0') {
        const prefixed = rest[1..];
        if (prefixed.len == 0) {
            return 0;
        }
        if (prefixed[0] == 'x' || prefixed[0] == 'X') {
            digits = prefixed[1..];
            radix = 16;
        } else if (prefixed[0] == 'b' || prefixed[0] == 'B') {
            digits = prefixed[1..];
            radix = 2;
        } else {
            digits = prefixed;
            radix = 8;
        }
    }

    if (digits.len == 0 || digits[0] == '+' || digits[0] == '-') {
        return null;
    }

    const magnitude = parseMagnitudeRadix(digits, radix) ?? return null;
    const signed_val: i128 = if (negative) -magnitude else magnitude;
    if (signed_val < @as(i128, std.math.minInt(i64)) || signed_val > @as(i128, std.math.maxInt(i64))) {
        return null;
    }
    return @as(i64, @intCast(signed_val));
}

fn checkedMulI64(a: i64, b: i64): i64? {
    const prod: i128 = @as(i128, a) * @as(i128, b);
    if (prod < @as(i128, std.math.minInt(i64)) || prod > @as(i128, std.math.maxInt(i64))) {
        return null;
    }
    return @as(i64, @intCast(prod));
}

/// Any git-config value that can be interpreted as a signed integer with optional k/m/g suffix.
pub struct Integer {
    pub value: i64 = 0;
    pub suffix: Suffix? = null;

    pub static fn defaultVal(): Integer {
        return Integer { value: 0, suffix: null };
    }

    pub static fn init(val: i64, suf: Suffix?): Integer {
        return Integer { value: val, suffix: suf };
    }

    pub static fn tryFromBytes(input: []const u8): IntegerResult {
        if (!isValidUtf8(input)) {
            return IntegerResult { err: ConfigValueError.validation(INT_ERR_MSG, input) };
        }
        if (val := parseLikeGit(input)) {
            return IntegerResult { value: Integer { value: val, suffix: null } };
        }
        if (input.len <= 1) {
            return IntegerResult { err: ConfigValueError.validation(INT_ERR_MSG, input) };
        }
        const last_idx = input.len - 1;
        if (!isCharBoundary(input, last_idx)) {
            return IntegerResult { err: ConfigValueError.validation(INT_ERR_MSG, input) };
        }
        const number_part = input[0..last_idx];
        const suffix_part = input[last_idx..];
        if (val := parseLikeGit(number_part)) {
            if (suf := Suffix.tryFromBytes(suffix_part)) {
                return IntegerResult { value: Integer { value: val, suffix: suf } };
            }
        }
        return IntegerResult { err: ConfigValueError.validation(INT_ERR_MSG, input) };
    }

    pub static fn tryFromStr(s: []const u8): IntegerResult {
        return Integer.tryFromBytes(s);
    }

    /// Canonicalize as simple decimal `i64`, applying any suffix multiplier.
    pub fn toDecimal(): i64? {
        if (suf := _.suffix) {
            return checkedMulI64(_.value, suf.multiplier());
        }
        return _.value;
    }

    pub static fn fromBytesI64(input: []const u8): I64Result {
        const parsed = Integer.tryFromBytes(input);
        if (!parsed.isOk()) return I64Result { err: parsed.err };
        if (decimal_val := parsed.value.toDecimal()) {
            return I64Result { value: decimal_val };
        }
        return I64Result { err: ConfigValueError.overflow(INT_OVERFLOW_MSG, input) };
    }

    pub static fn fromBytesU64(input: []const u8): U64Result {
        const res = Integer.fromBytesI64(input);
        if (!res.isOk()) return U64Result { err: res.err };
        if (res.value < 0) return U64Result { err: ConfigValueError.outOfRange(INT_OUT_OF_RANGE_MSG, input) };
        return U64Result { value: @as(u64, @intCast(res.value)) };
    }

    pub static fn fromBytesI32(input: []const u8): I32Result {
        const res = Integer.fromBytesI64(input);
        if (!res.isOk()) return I32Result { err: res.err };
        if (res.value < @as(i64, std.math.minInt(i32)) || res.value > @as(i64, std.math.maxInt(i32))) {
            return I32Result { err: ConfigValueError.outOfRange(INT_OUT_OF_RANGE_MSG, input) };
        }
        return I32Result { value: @as(i32, @intCast(res.value)) };
    }

    pub static fn fromBytesU32(input: []const u8): U32Result {
        const res = Integer.fromBytesI64(input);
        if (!res.isOk()) return U32Result { err: res.err };
        if (res.value < 0 || res.value > @as(i64, std.math.maxInt(u32))) {
            return U32Result { err: ConfigValueError.outOfRange(INT_OUT_OF_RANGE_MSG, input) };
        }
        return U32Result { value: @as(u32, @intCast(res.value)) };
    }

    pub static fn fromBytesUsize(input: []const u8): UsizeResult {
        const res = Integer.fromBytesI64(input);
        if (!res.isOk()) return UsizeResult { err: res.err };
        if (res.value < 0) return UsizeResult { err: ConfigValueError.outOfRange(INT_OUT_OF_RANGE_MSG, input) };
        return UsizeResult { value: @as(usize, @intCast(res.value)) };
    }

    pub static fn fromBytesIsize(input: []const u8): IsizeResult {
        const res = Integer.fromBytesI64(input);
        if (!res.isOk()) return IsizeResult { err: res.err };
        if (res.value < @as(i64, std.math.minInt(isize)) || res.value > @as(i64, std.math.maxInt(isize))) {
            return IsizeResult { err: ConfigValueError.outOfRange(INT_OUT_OF_RANGE_MSG, input) };
        }
        return IsizeResult { value: @as(isize, @intCast(res.value)) };
    }

    pub fn formatInto(buf: []u8): []const u8 {
        if (suf := _.suffix) {
            return std.fmt.bufPrint(buf, "{d}{s}", .{ _.value, suf.asStr() }) catch "";
        }
        return std.fmt.bufPrint(buf, "{d}", .{_.value}) catch "";
    }

    pub fn toString(alloc: std.mem.Allocator): ([]u8)? {
        if (suf := _.suffix) {
            return std.fmt.allocPrint(alloc, "{d}{s}", .{ _.value, suf.asStr() }) catch null;
        }
        return std.fmt.allocPrint(alloc, "{d}", .{_.value}) catch null;
    }

    pub fn eql(other: Integer): bool {
        if (_.value != other.value) {
            return false;
        }
        if (a := _.suffix) {
            if (b := other.suffix) {
                return a == b;
            }
            return false;
        }
        return other.suffix == null;
    }

    pub fn cmp(other: Integer): i8 {
        if (_.value < other.value) return -1;
        if (_.value > other.value) return 1;
        if (a := _.suffix) {
            if (b := other.suffix) {
                if (a.order() < b.order()) return -1;
                if (a.order() > b.order()) return 1;
                return 0;
            }
            return 1;
        }
        if (other.suffix != null) return -1;
        return 0;
    }
}
