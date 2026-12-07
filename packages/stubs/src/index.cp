// Source: npm/stubs@3.0.0 (https://github.com/stephenplusplus/stubs, MIT) | Upstream LOC: 35 -> CP LOC: 39 (111.4%)
const std = @import("std");

pub type MethodFn = *const fn (i64) i64;

pub struct Stub {
    callCount: usize,
    calls: [32]i64,
    maxCalls: usize,
    reverted: bool,
    callThrough: bool,
    returnValue: i64?,
    original: MethodFn?,
    replacement: MethodFn?,

    pub static fn init(original: MethodFn?, replacement: MethodFn?, call_through: bool, max_calls: usize): Stub {
        return Stub{
            callCount: 0, calls: std.mem.zeroes([32]i64), maxCalls: max_calls, reverted: false,
            callThrough: call_through, returnValue: null, original: original, replacement: replacement,
        };
    }

    pub fn invoke(*_, arg: i64): i64 {
        if (_.reverted) {
            if (orig := _.original) return orig(arg);
            return 0;
        }
        if (_.callCount < 32) _.calls[_.callCount] = arg;
        _.callCount += 1;
        let out: i64 = 0;
        if (_.callThrough) { if (orig := _.original) out = orig(arg); }
        if (rep := _.replacement) { out = rep(arg); } else if (rv := _.returnValue) { out = rv; }
        if (_.maxCalls > 0 && _.callCount >= _.maxCalls) _.reverted = true;
        return out;
    }

    pub fn reset(*_) { _.callCount = 0; _.reverted = false; }
    pub fn recordedCalls(): []const i64 { return _.calls[0..if (_.callCount < 32) _.callCount else 32]; }
}
