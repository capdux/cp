// Type definitions for CP

export class Stub {
    callCount: usize,
    calls: [32]i64,
    maxCalls: usize,
    reverted: bool,
    callThrough: bool,
    returnValue: i64?,
    original: MethodFn?,
    replacement: MethodFn?,
    fn init(original: MethodFn?, replacement: MethodFn?, call_through: bool, max_calls: usize): Stub;
    fn invoke(_: auto, arg: i64): i64;
    fn reset(_: auto);
    fn recordedCalls(): &[]i64;
}

