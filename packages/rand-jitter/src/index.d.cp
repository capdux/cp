// Type definitions for CP

export enum TimerError {
    NoTimer,
    CoarseTimer,
    NotMonotonic,
    TinyVariations,
    TooManyStuck
}

export fn timerErrorCode(err: TimerError): u32;
export fn timerErrorFromCode(code: u32): TimerError?;
export fn timerErrorDescription(err: TimerError): &[]u8;
export fn timerErrorEq(a: TimerError, b: TimerError): bool;
export fn getNstime(): u64;
export fn getMonotonicNstime(): u64;
export fn cachedRounds(): u8;
export fn resetCachedRounds();
export fn blackBoxU64(dummy: u64): u64;
export fn blackBoxU8(dummy: u8): u8;
export fn lfsrStep(init_data: u64, time: u64): u64;
export class EcState {
    prev_time: u64,
    last_delta: i32,
    last_delta2: i32,
    mem: [MEMORY_SIZE]u8,
    fn init(prev_time: u64): EcState;
    fn stuck(_: auto, current_delta: i32): bool;
}

export class TimerTestResult {
    ok: bool,
    rounds: u8,
    err: TimerError,
    fn success(rounds: u8): TimerTestResult;
    fn failure(err: TimerError): TimerTestResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): u8;
    fn errorCode(): u32;
}

export class JitterNewResult {
    ok: bool,
    rng: JitterRng,
    err: TimerError,
    fn success(rng: JitterRng): JitterNewResult;
    fn failure(err: TimerError): JitterNewResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn unwrap(): JitterRng;
}

export class JitterRng {
    data: u64,
    rounds: u8,
    timer: &() => u64,
    ctx_timer: (&((&mut anyopaque)?) => u64)?,
    ctx: (&mut anyopaque)?,
    mem_prev_index: u16,
    data_half_used: bool,
    fn new(): JitterNewResult;
    fn newWithTimer(timer_fn: &() => u64): JitterRng;
    fn newWithContext(ctx: (&mut anyopaque)?, timer_cb: &((&mut anyopaque)?) => u64): JitterRng;
    fn clone(): JitterRng;
    fn debugStr(): &[]u8;
    fn setRounds(_: auto, rounds: u8);
    fn getRounds(): u8;
    fn readTimer(): u64;
    fn randomLoopCnt(_: auto, n_bits: u32): u32;
    fn lfsrTime(_: auto, time: u64, var_rounds: bool);
    fn memaccess(_: auto, mem: &mut [MEMORY_SIZE]u8, var_rounds: bool);
    fn measureJitter(_: auto, ec: &mut EcState): bool;
    fn stirPool(_: auto);
    fn genEntropy(_: auto): u64;
    fn testTimer(_: auto): TimerTestResult;
    fn timerStats(_: auto, var_rounds: bool): i64;
    fn nextU32(_: auto): u32;
    fn nextU64(_: auto): u64;
    fn tryNextU32(_: auto): u32;
    fn tryNextU64(_: auto): u64;
    fn fillBytes(_: auto, dest: []u8);
    fn tryFillBytes(_: auto, dest: []u8);
}

