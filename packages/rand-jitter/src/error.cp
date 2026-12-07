// Copyright 2018 Developers of the Rand project.
// Copyright 2013-2015 The Rust Project Developers.
//
// Licensed under the Apache License, Version 2.0 or the MIT license.
// Ported 1:1 from `crates.io/rand_jitter@0.6.1` (`src/error.rs`).

/// Base code for all `JitterRng` errors (`0xAE53_0400` = 2924676096).
pub const ERROR_BASE: u32 = 0xAE53_0400;

/// An error that can occur when `JitterRng.testTimer` fails.
///
/// All variants have a value of `0xAE530400` = 2924676096 plus a small
/// increment (1 through 5).
pub enum TimerError {
    /// No timer available (`ERROR_BASE + 1`).
    NoTimer,
    /// Timer too coarse to use as an entropy source (`ERROR_BASE + 2`).
    CoarseTimer,
    /// Timer is not monotonically increasing (`ERROR_BASE + 3`).
    NotMonotonic,
    /// Variations of deltas of time too small (`ERROR_BASE + 4`).
    TinyVariations,
    /// Too many stuck results (indicating no added entropy) (`ERROR_BASE + 5`).
    TooManyStuck,
}

/// Returns the numeric `u32` error code (`ERROR_BASE + 1..5`) for a `TimerError`.
pub fn timerErrorCode(err: TimerError): u32 {
    return match (err) {
        TimerError.NoTimer => ERROR_BASE + 1,
        TimerError.CoarseTimer => ERROR_BASE + 2,
        TimerError.NotMonotonic => ERROR_BASE + 3,
        TimerError.TinyVariations => ERROR_BASE + 4,
        TimerError.TooManyStuck => ERROR_BASE + 5,
    };
}

/// Converts a raw `u32` error code back to a `TimerError`, if valid.
pub fn timerErrorFromCode(code: u32): TimerError? {
    if (code == ERROR_BASE + 1) return TimerError.NoTimer;
    if (code == ERROR_BASE + 2) return TimerError.CoarseTimer;
    if (code == ERROR_BASE + 3) return TimerError.NotMonotonic;
    if (code == ERROR_BASE + 4) return TimerError.TinyVariations;
    if (code == ERROR_BASE + 5) return TimerError.TooManyStuck;
    return null;
}

/// Returns the human-readable error description string (matching Rust `Display` / `Error::description`).
pub fn timerErrorDescription(err: TimerError): []const u8 {
    return match (err) {
        TimerError.NoTimer => "no timer available",
        TimerError.CoarseTimer => "coarse timer",
        TimerError.NotMonotonic => "timer not monotonic",
        TimerError.TinyVariations => "time delta variations too small",
        TimerError.TooManyStuck => "too many stuck results",
    };
}

/// Equality check for two `TimerError` values.
pub fn timerErrorEq(a: TimerError, b: TimerError): bool {
    return timerErrorCode(a) == timerErrorCode(b);
}
