// Source: npm/performance-now@2.1.0 (https://github.com/braveg1rl/performance-now, MIT) | Upstream LOC: 36 -> CP LOC: 36 (100.0%)
import { osMonotonicNs, PerfClock } from "cap:perf";

let module_load_ns: u64 = 0;
let initialized: bool = false;

fn ensureInitialized(): u64 {
    if (!initialized) {
        module_load_ns = osMonotonicNs();
        initialized = true;
    }
    return module_load_ns;
}

/// Returns high-resolution elapsed milliseconds since module load time,
/// matching npm `performance-now` backed by `cap:perf` monotonic clock.
pub fn now(): f64 {
    const origin = ensureInitialized();
    const current = osMonotonicNs();
    const diff_ns: u64 = if (current >= origin) current - origin else 0;
    return @as(f64, @floatFromInt(diff_ns)) / 1_000_000.0;
}

/// Returns elapsed monotonic nanoseconds since module load time.
pub fn nowNs(): u64 {
    const origin = ensureInitialized();
    const current = osMonotonicNs();
    return if (current >= origin) current - origin else 0;
}

/// Deterministic high-resolution milliseconds relative to `origin_ns` using a `PerfClock`.
pub fn nowWithClock(clock: *const PerfClock, origin_ns: u64): f64 {
    const current = clock.nowNs();
    const diff_ns: u64 = if (current >= origin_ns) current - origin_ns else 0;
    return @as(f64, @floatFromInt(diff_ns)) / 1_000_000.0;
}
