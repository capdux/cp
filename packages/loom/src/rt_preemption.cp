// packages/loom/src/rt_preemption.cp — Preemption-bounded exploration, livelock & starvation detection
// Ported from crates.io/loom@0.7.3 (preemption_bound & branch-limit enforcement in src/model.rs & src/rt/path.rs)

import { Vec } from "cap:collections";
import { MAX_THREADS } from "./rt_vv.cp";

/// Policy governing preemption-bounded context-switch exploration (CHESS / Musuvathi-Qadeer).
pub enum PreemptionPolicy {
    Unbounded,
    Bounded,
    CooperativeOnly,
}

/// Tracks remaining preemption budget and pruning statistics during DFS exploration.
pub struct PreemptionBudget {
    pub policy: PreemptionPolicy;
    pub max_preemptions: usize;
    pub used_preemptions: usize;
    pub pruned_branches: usize;
    pub total_switches: usize;

    pub static fn unbounded(): PreemptionBudget {
        return PreemptionBudget {
            policy: PreemptionPolicy.Unbounded,
            max_preemptions: 0,
            used_preemptions: 0,
            pruned_branches: 0,
            total_switches: 0,
        };
    }

    pub static fn bounded(max_preemptions: usize): PreemptionBudget {
        return PreemptionBudget {
            policy: PreemptionPolicy.Bounded,
            max_preemptions: max_preemptions,
            used_preemptions: 0,
            pruned_branches: 0,
            total_switches: 0,
        };
    }

    pub static fn cooperativeOnly(): PreemptionBudget {
        return PreemptionBudget {
            policy: PreemptionPolicy.CooperativeOnly,
            max_preemptions: 0,
            used_preemptions: 0,
            pruned_branches: 0,
            total_switches: 0,
        };
    }

    pub fn canPreempt(): bool {
        match (_.policy) {
            PreemptionPolicy.Unbounded => return true,
            PreemptionPolicy.Bounded => return _.used_preemptions < _.max_preemptions,
            PreemptionPolicy.CooperativeOnly => return false,
        }
    }

    /// Consumes one preemption unit if allowed; otherwise records a pruned branch.
    pub fn consumePreemption(*_): bool {
        if (!_.canPreempt()) {
            _.pruned_branches += 1;
            return false;
        }
        _.used_preemptions += 1;
        _.total_switches += 1;
        return true;
    }

    pub fn recordVoluntarySwitch(*_) {
        _.total_switches += 1;
    }

    pub fn resetForIteration(*_) {
        _.used_preemptions = 0;
    }

    pub fn remaining(): usize {
        if (_.policy != PreemptionPolicy.Bounded) {
            return 0;
        }
        if (_.used_preemptions >= _.max_preemptions) {
            return 0;
        }
        return _.max_preemptions - _.used_preemptions;
    }
}

/// Detects spin-loop livelocks and thread starvation across simulated threads.
pub struct FairnessMonitor {
    pub consecutive_yields: [5]usize;
    pub total_steps: [5]usize;
    pub max_consecutive_yields: usize;
    pub livelock_detected: bool;
    pub starved_tid: usize?;

    pub static fn new(max_consecutive_yields: usize): FairnessMonitor {
        return FairnessMonitor {
            consecutive_yields: [0, 0, 0, 0, 0],
            total_steps: [0, 0, 0, 0, 0],
            max_consecutive_yields: max_consecutive_yields,
            livelock_detected: false,
            starved_tid: null,
        };
    }

    pub fn reset(*_) {
        let i: usize = 0;
        while (i < MAX_THREADS) {
            _.consecutive_yields[i] = 0;
            _.total_steps[i] = 0;
            i += 1;
        }
        _.livelock_detected = false;
        _.starved_tid = null;
    }

    /// Records a productive (non-yield) step by `tid`, clearing its consecutive yield counter.
    pub fn recordProgress(*_, tid: usize) {
        if (tid < MAX_THREADS) {
            _.consecutive_yields[tid] = 0;
            _.total_steps[tid] += 1;
        }
    }

    /// Records a spin-loop yield by `tid`. Returns true if the livelock threshold is exceeded.
    pub fn recordYield(*_, tid: usize): bool {
        if (tid >= MAX_THREADS) {
            return false;
        }
        _.consecutive_yields[tid] += 1;
        _.total_steps[tid] += 1;
        if (_.consecutive_yields[tid] >= _.max_consecutive_yields) {
            _.livelock_detected = true;
            _.starved_tid = tid;
            return true;
        }
        return false;
    }

    pub fn stepsFor(tid: usize): usize {
        if (tid >= MAX_THREADS) {
            return 0;
        }
        return _.total_steps[tid];
    }

    pub fn isFair(): bool {
        return !_.livelock_detected;
    }
}

/// Deterministic PRNG (xorshift64*) used for randomized stress-mode schedule sampling
/// when the full DPOR state space exceeds `max_permutations`.
pub struct ScheduleRng {
    pub state: u64;

    pub static fn seeded(seed: u64): ScheduleRng {
        let s = seed;
        if (s == 0) {
            s = 0x9E3779B97F4A7C15;
        }
        return ScheduleRng { state: s };
    }

    pub fn nextU64(*_): u64 {
        let x = _.state;
        x = x ^ (x >> 12);
        x = x ^ (x << 25);
        x = x ^ (x >> 27);
        _.state = x;
        return x *% 2685821657736338717;
    }

    pub fn chooseIndex(*_, upper_bound: usize): usize {
        if (upper_bound <= 1) {
            return 0;
        }
        return (_.nextU64() as usize) % upper_bound;
    }
}
