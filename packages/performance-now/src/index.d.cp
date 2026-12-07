// Type definitions for CP

import { osMonotonicNs, PerfClock } from "cap:perf";
export fn ensureInitialized(): u64;
export fn now(): f64;
export fn nowNs(): u64;
export fn nowWithClock(clock: &PerfClock, origin_ns: u64): f64;
