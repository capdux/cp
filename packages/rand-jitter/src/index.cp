// Source: crates.io/rand_jitter@0.6.1 (https://github.com/rust-random/rngs, MIT OR Apache-2.0) | Upstream LOC: 865 -> CP LOC: 926 (107.1%)
//
// Non-physical true random number generator based on timing jitter.
//
// Ported 1:1 from `crates.io/rand_jitter@0.6.1` into pure CP:
// - `error.cp`:    `ERROR_BASE`, `TimerError`, `timerErrorCode`, `timerErrorFromCode`, `timerErrorDescription`, `timerErrorEq`
// - `platform.cp`: `TimerFn`, `ContextTimerFn`, `getNstime`, `getMonotonicNstime`
// - `jitter.cp`:   `JitterRng`, `EcState`, `TimerTestResult`, `JitterNewResult`, `lfsrStep`,
//                  `MEMORY_BLOCKS`, `MEMORY_BLOCKSIZE`, `MEMORY_SIZE`, `TESTLOOPCOUNT`, `CLEARCACHE`, `DEFAULT_ROUNDS`,
//                  `cachedRounds`, `resetCachedRounds`, `blackBoxU64`, `blackBoxU8`

export {
    ERROR_BASE,
    TimerError,
    timerErrorCode,
    timerErrorFromCode,
    timerErrorDescription,
    timerErrorEq,
} from "./error.cp";

export {
    TimerFn,
    ContextTimerFn,
    getNstime,
    getMonotonicNstime,
} from "./platform.cp";

export {
    MEMORY_BLOCKS,
    MEMORY_BLOCKSIZE,
    MEMORY_SIZE,
    TESTLOOPCOUNT,
    CLEARCACHE,
    DEFAULT_ROUNDS,
    cachedRounds,
    resetCachedRounds,
    blackBoxU64,
    blackBoxU8,
    lfsrStep,
    EcState,
    TimerTestResult,
    JitterNewResult,
    JitterRng,
} from "./jitter.cp";
