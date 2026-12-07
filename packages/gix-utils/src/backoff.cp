// packages/gix-utils/src/backoff.cp — Quadratic backoff utilities (mirrors gix_utils::backoff)

import { usizeInclusive } from "./rng.cp";

fn identityTransform(backoff_ms: usize): usize {
    return backoff_ms;
}

fn randomizeTransform(backoff_ms: usize): usize {
    const new_value = (usizeInclusive(750, 1250) * backoff_ms) / 1000;
    return if (new_value == 0) backoff_ms else new_value;
}

/// Duration representation in milliseconds (lightweight equivalent of `std::time::Duration`).
pub struct DurationMs {
    pub millis: u64 = 0;

    pub static fn fromMillis(ms: u64): DurationMs {
        return DurationMs { millis: ms };
    }

    pub fn asMillis(): u64 {
        return _.millis;
    }

    pub fn asNanos(): u64 {
        return _.millis * 1_000_000;
    }

    pub fn eql(other: DurationMs): bool {
        return _.millis == other.millis;
    }
}

/// A utility to calculate steps for quadratic backoff similar to how it is done in `git`.
/// Yields `1ms, 4ms, 9ms, 16ms, ...` capped at `max_multiplier` (default 1000ms).
pub struct Quadratic {
    multiplier: usize = 1;
    max_multiplier: usize = 1000;
    exponent: usize = 1;
    randomized: bool = false;

    /// Deterministic quadratic backoff: 1ms, 4ms, 9ms, 16ms, ...
    pub static fn default(): Quadratic {
        return Quadratic {
            multiplier: 1,
            max_multiplier: 1000,
            exponent: 1,
            randomized: false,
        };
    }

    /// Randomized quadratic backoff with +/-25% jitter (`Quadratic::default_with_random()`).
    pub static fn defaultWithRandom(): Quadratic {
        return Quadratic {
            multiplier: 1,
            max_multiplier: 1000,
            exponent: 1,
            randomized: true,
        };
    }

    /// Create a quadratic backoff with a custom maximum wait cap in milliseconds.
    pub static fn withMaxMillis(max_ms: usize, randomized: bool): Quadratic {
        return Quadratic {
            multiplier: 1,
            max_multiplier: if (max_ms == 0) 1 else max_ms,
            exponent: 1,
            randomized: randomized,
        };
    }

    /// Advance and return the next backoff duration.
    pub fn next(*_): DurationMs {
        const raw = if (_.randomized) randomizeTransform(_.multiplier) else identityTransform(_.multiplier);
        const wait = DurationMs.fromMillis(@intCast(raw));

        _.multiplier += 2 * _.exponent + 1;
        if (_.multiplier > _.max_multiplier) {
            _.multiplier = _.max_multiplier;
        } else {
            _.exponent += 1;
        }
        return wait;
    }

    /// Return a bounded iterator yielding waits until `budget_ms` is depleted.
    pub fn untilNoRemaining(*_, budget: DurationMs): UntilNoRemaining {
        return UntilNoRemaining {
            inner: _,
            budget_ms: budget.millis,
            elapsed_ms: 0,
            stop_next: false,
        };
    }
}

/// Bounded iterator yielding durations from `Quadratic` until the total elapsed exceeds `budget_ms`.
pub struct UntilNoRemaining {
    inner: *Quadratic;
    budget_ms: u64 = 0;
    elapsed_ms: u64 = 0;
    stop_next: bool = false;

    pub fn next(*_): DurationMs? {
        if (_.stop_next) return null;
        const d = _.inner.next();
        _.elapsed_ms += d.millis;
        if (_.elapsed_ms > _.budget_ms) {
            _.stop_next = true;
        }
        return d;
    }
}
