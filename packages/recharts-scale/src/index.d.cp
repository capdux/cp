// Type definitions for CP

export class Interval {
    min: f64,
    max: f64,
}

export class StepResult {
    step: f64,
    tick_min: f64,
    tick_max: f64,
}

export fn pow10(exp: i32): f64;
export fn cleanDecimal(value: f64): f64;
export fn dAdd(a: f64, b: f64): f64;
export fn dSub(a: f64, b: f64): f64;
export fn dMul(a: f64, b: f64): f64;
export fn dDiv(a: f64, b: f64): f64;
export fn dMod(a: f64, b: f64): f64;
export fn isIntFloat(value: f64): bool;
export fn getDigitCount(value: f64): i32;
export fn rangeStep(alloc: std.mem.Allocator, start: f64, end: f64, step: f64): []f64 ! AnyErr;
export fn interpolateNumber(a: f64, b: f64, t: f64): f64;
export fn uninterpolateNumber(a: f64, b: f64, x: f64): f64;
export fn uninterpolateTruncation(a: f64, b: f64, x: f64): f64;
export fn range(alloc: std.mem.Allocator, begin: i64, end: i64): []i64 ! AnyErr;
export fn reverseSlice(items: []f64);
export fn getValidInterval(min: f64, max: f64): Interval;
export fn getFormatStep(rough_step: f64, allow_decimals: bool, correction_factor: i32): f64;
export fn getTickOfSingleValue(alloc: std.mem.Allocator, value: f64, tick_count: usize, allow_decimals: bool): []f64 ! AnyErr;
export fn calculateStep(min: f64, max: f64, tick_count: usize, allow_decimals: bool, correction_factor: i32): StepResult;
export fn getNiceTickValues(alloc: std.mem.Allocator, min: f64, max: f64, tick_count_opt: usize?, allow_decimals_opt: bool?): []f64 ! AnyErr;
export fn getTickValues(alloc: std.mem.Allocator, min: f64, max: f64, tick_count_opt: usize?, allow_decimals_opt: bool?): []f64 ! AnyErr;
export fn getTickValuesFixedDomain(alloc: std.mem.Allocator, min: f64, max: f64, tick_count: usize, allow_decimals_opt: bool?): []f64 ! AnyErr;
export class NiceTickCache {
    alloc: std.mem.Allocator,
    has_entry: bool,
    last_min: f64,
    last_max: f64,
    last_count: usize,
    last_decimals: bool,
    last_result: []f64,
    fn init(alloc: std.mem.Allocator): NiceTickCache;
    fn deinit(_: auto);
    fn get(_: auto, min: f64, max: f64, tick_count: usize, allow_decimals: bool): &[]f64 ! AnyErr;
}

