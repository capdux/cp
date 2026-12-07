// cap/test/testPkgRandJitter.cp — Comprehensive tests for rand-jitter package
import { test, expect } from "cap:test";
import {
    ERROR_BASE,
    TimerError,
    timerErrorCode,
    timerErrorFromCode,
    timerErrorDescription,
    timerErrorEq,
    getNstime,
    getMonotonicNstime,
    MEMORY_BLOCKS,
    MEMORY_BLOCKSIZE,
    MEMORY_SIZE,
    DEFAULT_ROUNDS,
    EcState,
    lfsrStep,
    JitterRng,
    cachedRounds,
    resetCachedRounds,
} from "rand-jitter";

fn zeroTimer(): u64 {
    return 0;
}

fn constantTimer(): u64 {
    return 12345;
}

let g_backwards_t: u64 = 1_000_000_000;
fn backwardsTimer(): u64 {
    g_backwards_t -= 7;
    return g_backwards_t;
}

let g_coarse_t: u64 = 1000;
fn coarse100Timer(): u64 {
    g_coarse_t += 100;
    return g_coarse_t;
}

let g_linear_t: u64 = 1000;
fn linearStuckTimer(): u64 {
    g_linear_t += 13;
    return g_linear_t;
}

let g_good_state: u64 = 0x1234_5678_9abc_def0;
let g_good_t: u64 = 10_000;
fn goodSyntheticTimer(): u64 {
    // xorshift64 to produce non-constant, non-stuck deltas
    g_good_state ^= g_good_state << 13;
    g_good_state ^= g_good_state >> 7;
    g_good_state ^= g_good_state << 17;
    const step: u64 = 17 + (g_good_state & 0x3FF);
    g_good_t += step;
    return g_good_t;
}

test("rand-jitter: TimerError codes, roundtrip, and descriptions", () => {
    expect(ERROR_BASE == 0xAE53_0400).toBe(true);
    expect(timerErrorCode(TimerError.NoTimer) == ERROR_BASE + 1).toBe(true);
    expect(timerErrorCode(TimerError.CoarseTimer) == ERROR_BASE + 2).toBe(true);
    expect(timerErrorCode(TimerError.NotMonotonic) == ERROR_BASE + 3).toBe(true);
    expect(timerErrorCode(TimerError.TinyVariations) == ERROR_BASE + 4).toBe(true);
    expect(timerErrorCode(TimerError.TooManyStuck) == ERROR_BASE + 5).toBe(true);

    expect(timerErrorEq(TimerError.NoTimer, TimerError.NoTimer)).toBe(true);
    expect(timerErrorEq(TimerError.NoTimer, TimerError.CoarseTimer)).toBe(false);

    const decoded = timerErrorFromCode(ERROR_BASE + 3);
    expect(decoded != null).toBe(true);
    if (e := decoded) {
        expect(timerErrorEq(e, TimerError.NotMonotonic)).toBe(true);
    }
    expect(timerErrorFromCode(0) == null).toBe(true);
    expect(timerErrorDescription(TimerError.NoTimer).len > 0).toBe(true);
    expect(timerErrorDescription(TimerError.TooManyStuck).len > 0).toBe(true);
});

test("rand-jitter: EcState stuck test and LFSR step", () => {
    expect(MEMORY_BLOCKS == 64).toBe(true);
    expect(MEMORY_BLOCKSIZE == 32).toBe(true);
    expect(MEMORY_SIZE == 2048).toBe(true);
    expect(DEFAULT_ROUNDS == 64).toBe(true);

    let ec = EcState.init(100);
    // delta = 0 is always stuck
    expect(ec.stuck(0)).toBe(true);
    // constant non-zero delta becomes stuck on second call (delta2 == 0)
    expect(ec.stuck(10)).toBe(false);
    expect(ec.stuck(10)).toBe(true);
    // varying deltas with non-zero 1st, 2nd, 3rd derivatives are not stuck
    expect(ec.stuck(25)).toBe(false);
    expect(ec.stuck(47)).toBe(false);

    const l1 = lfsrStep(0, 0x12345678);
    const l2 = lfsrStep(l1, 0x9abcdef0);
    expect(l1 != 0).toBe(true);
    expect(l2 != l1).toBe(true);
});

test("rand-jitter: testTimer error detection on faulty timers", () => {
    let r_zero = JitterRng.newWithTimer(zeroTimer);
    const res_zero = r_zero.testTimer();
    expect(res_zero.isErr()).toBe(true);
    expect(res_zero.errorCode() == timerErrorCode(TimerError.NoTimer)).toBe(true);

    let r_const = JitterRng.newWithTimer(constantTimer);
    const res_const = r_const.testTimer();
    expect(res_const.isErr()).toBe(true);
    expect(res_const.errorCode() == timerErrorCode(TimerError.CoarseTimer)).toBe(true);

    g_backwards_t = 1_000_000_000;
    let r_back = JitterRng.newWithTimer(backwardsTimer);
    const res_back = r_back.testTimer();
    expect(res_back.isErr()).toBe(true);
    expect(res_back.errorCode() == timerErrorCode(TimerError.NotMonotonic)).toBe(true);

    g_coarse_t = 1000;
    let r_coarse = JitterRng.newWithTimer(coarse100Timer);
    const res_coarse = r_coarse.testTimer();
    expect(res_coarse.isErr()).toBe(true);

    g_linear_t = 1000;
    let r_stuck = JitterRng.newWithTimer(linearStuckTimer);
    const res_stuck = r_stuck.testTimer();
    expect(res_stuck.isErr()).toBe(true);
});

test("rand-jitter: synthetic timer generation, nextU32/nextU64/fillBytes/clone", () => {
    g_good_state = 0x1234_5678_9abc_def0;
    g_good_t = 10_000;

    let rng = JitterRng.newWithTimer(goodSyntheticTimer);
    const tr = rng.testTimer();
    expect(tr.isOk()).toBe(true);
    expect(tr.rounds > 0).toBe(true);

    rng.setRounds(4);
    expect(rng.getRounds() == 4).toBe(true);
    expect(rng.debugStr().len > 0).toBe(true);

    const v1 = rng.nextU64();
    const v2 = rng.nextU64();
    expect(v1 != v2).toBe(true);

    const u1 = rng.nextU32();
    const u2 = rng.nextU32();
    expect(u1 != u2).toBe(true);

    let buf: [24]u8 = [0; 24];
    rng.fillBytes(buf[0..24]);
    let nonzero: usize = 0;
    let i: usize = 0;
    while (i < 24) {
        if (buf[i] != 0) nonzero += 1;
        i += 1;
    }
    expect(nonzero > 0).toBe(true);

    const stats = rng.timerStats(false);
    expect(stats > 0).toBe(true);

    let cloned = rng.clone();
    expect(cloned.getRounds() == 4).toBe(true);
    const cv = cloned.tryNextU64();
    expect(cv != 0).toBe(true);
});

test("rand-jitter: platform timer and cachedRounds API", () => {
    const t1 = getNstime();
    const t2 = getMonotonicNstime();
    expect(t1 > 0).toBe(true);
    expect(t2 > 0).toBe(true);

    resetCachedRounds();
    expect(cachedRounds() == 0).toBe(true);
});
