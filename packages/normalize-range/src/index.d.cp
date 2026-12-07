// Type definitions for CP

export fn wrapRange(min: f64, max: f64, value: f64): f64;
export fn limitRange(min: f64, max: f64, value: f64): f64;
export fn testRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): bool;
export fn validateRange(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;
export fn formatRange(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;
export fn wrap(min: f64, max: f64, value: f64): f64;
export fn limit(min: f64, max: f64, value: f64): f64;
export fn validate(min: f64, max: f64, value: f64, minExcl: bool, maxExcl: bool): !f64;
export fn name(allocator: std.mem.Allocator, min: f64, max: f64, minExcl: bool, maxExcl: bool): ![]u8;
export class Range {
    min: f64,
    max: f64,
    minExclusive: bool,
    maxExclusive: bool,
    fn wrap(value: f64): f64;
    fn limit(value: f64): f64;
    fn check(value: f64): bool;
    fn validate(value: f64): !f64;
    fn name(allocator: std.mem.Allocator): ![]u8;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export fn curry(min: f64, max: f64, minExcl: bool, maxExcl: bool): Range;
