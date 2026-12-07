// Relax strategies for spinning_top spinlocks.
// Relax strategies control how a waiting thread behaves under lock contention.

const std = @import("std");

/// Rapid spinning relax strategy.
/// Emits `std.atomic.spinLoopHint()` on every contention iteration.
pub struct Spin {
    spins: usize,

    pub static fn init(): Spin {
        return Spin{ .spins = 0 };
    }

    pub fn relax(*_) {
        std.atomic.spinLoopHint();
        _.spins += 1;
    }

    pub fn reset(*_) {
        _.spins = 0;
    }

    pub fn spinCount(): usize {
        return _.spins;
    }
}

/// Exponential backoff relax strategy.
/// Performs `1 << step` CPU spin-loop hints per call up to `YIELD_LIMIT` to reduce
/// cache-line bouncing under heavy multi-core contention.
pub struct Backoff {
    step: u8,
    total_hints: usize,

    pub const YIELD_LIMIT: u8 = 10;

    pub static fn init(): Backoff {
        return Backoff{
            .step = 0,
            .total_hints = 0,
        };
    }

    pub fn relax(*_) {
        const shift: u4 = @intCast(_.step);
        const count: usize = (@as(usize, 1)) << shift;
        for (i of 0..count) {
            * = i;
            std.atomic.spinLoopHint();
        }
        _.total_hints += count;
        if (_.step <= YIELD_LIMIT) {
            _.step += 1;
        }
    }

    /// Resets the exponential backoff counter back to step 0.
    pub fn reset(*_) {
        _.step = 0;
    }

    /// Returns true once the backoff has reached its maximum exponent (`> YIELD_LIMIT`).
    pub fn isCompleted(): bool {
        return _.step > YIELD_LIMIT;
    }

    /// Returns the current backoff exponent step.
    pub fn currentStep(): u8 {
        return _.step;
    }

    /// Returns the total number of spin loop hints emitted so far.
    pub fn totalHints(): usize {
        return _.total_hints;
    }
}
