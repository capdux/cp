// Source: npm/normalize-range@0.1.2 (https://github.com/jamestalmage/normalize-range, MIT) | Upstream LOC: 54 -> CP LOC: 56 (103.7%)
const std = @import("std");

pub fn wrapRange(min: f64, max: f64, value: f64): f64 {
    const span = max - min;
    return @rem(@rem(value - min, span) + span, span) + min;
}

pub fn limitRange(min: f64, max: f64, value: f64): f64 {
    return @max(min, @min(max, value));
}

pub fn testRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): bool {
    if (value < min or value > max) return false;
    if (maxExcl and value == max) return false;
    if (minExcl and value == min) return false;
    return true;
}

pub fn validateRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64 {
    if (!testRange(min, max, value, minExcl, maxExcl)) return error.OutOfRange;
    return value;
}

pub fn formatRange(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8 {
    const l: u8 = if (minExcl) '(' else '[';
    const r: u8 = if (maxExcl) ')' else ']';
    return std.fmt.allocPrint(allocator, "{c}{d},{d}{c}", .{ l, min, max, r });
}

pub fn wrap(min: f64, max: f64, value: f64): f64 { return wrapRange(min, max, value); }
pub fn limit(min: f64, max: f64, value: f64): f64 { return limitRange(min, max, value); }
pub fn validate(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64 {
    return validateRange(min, max, value, minExcl, maxExcl);
}
pub fn name(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8 {
    return formatRange(allocator, min, max, minExcl, maxExcl);
}

pub struct Range {
    pub min: f64,
    pub max: f64,
    pub minExclusive: bool = false,
    pub maxExclusive: bool = false,

    pub fn wrap(value: f64): f64 { return wrapRange(_.min, _.max, value); }
    pub fn limit(value: f64): f64 { return limitRange(_.min, _.max, value); }
    pub fn check(value: f64): bool { return testRange(_.min, _.max, value, _.minExclusive, _.maxExclusive); }
    pub fn validate(value: f64): !f64 { return validateRange(_.min, _.max, value, _.minExclusive, _.maxExclusive); }
    pub fn name(allocator: std.mem.Allocator): ![]u8 { return formatRange(allocator, _.min, _.max, _.minExclusive, _.maxExclusive); }
    pub fn toString(allocator: std.mem.Allocator): ![]u8 { return formatRange(allocator, _.min, _.max, _.minExclusive, _.maxExclusive); }
}

pub fn curry(min: f64, max: f64, minExcl: bool, maxExcl: bool): Range {
    return Range { min: min, max: max, minExclusive: minExcl, maxExclusive: maxExcl };
}
