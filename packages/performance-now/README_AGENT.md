# performance-now@2.1.0 (Agent Quickref)

> Implements performance.now (based on cap:perf monotonic nanosecond clock) | License: MIT
> Import: `import { ... } from "performance-now";` | Full types: `src/index.d.cp`

## Functions
- `export fn ensureInitialized(): u64;`
- `export fn now(): f64;`
- `export fn nowNs(): u64;`
- `export fn nowWithClock(clock: &PerfClock, origin_ns: u64): f64;`
