# `@cap/agent-scheduler`

Pure-CP, zero-C/FFI multi-tenant **Agent Cron, Heartbeat & Delayed-Job Scheduler** with deterministic `~init()` / `deinit()` RAII and zero memory leaks under `std.heap.DebugAllocator`.

## Features

- **5-Field Cron Expression Parser & Evaluator (`CronExpr`)**:
  - Parses standard 5-field cron (`minute hour dom month dow`) supporting `*`, exact values, ranges `a-b`, steps `*/n` and `a-b/n`, and comma lists `1,15,30` (with Sunday accepted as `0` or `7`).
  - Ultra-compact bitmask layout (`u64` minutes, `u32` hours, `u32` dom, `u16` month, `u8` dow).
  - Pure integer leap-year accurate UTC civil-date calendar arithmetic (`epochToUtc`, `utcToEpoch`, `matchesUtc`, `nextFireAfter`) with fast field-skipping across multi-year leap boundaries (e.g. `2024-02-29`, `2096 -> 2104`).
- **Multi-Tenant Heartbeat & Delayed-Job Scheduler (`AgentScheduler`)**:
  - Supports `Cron`, `Interval`, and `OneShot` jobs (`addCronJob`, `addIntervalJob`, `addOneShotJob`).
  - Deterministic FNV-1a anti-thundering-herd jitter (`computeJitterSec(tenant_id, job_id, run_count, jitter_max_sec)`) so thousands of tenant heartbeats never stampede LLM APIs at `:00`.
  - Job lifecycle & tenant isolation: `pauseJob`, `resumeJob`, `cancelJob`, `cancelTenantJobs(tenant_id)`.
  - Deterministic `pollDue(alloc, now_sec, max_batch)` ordered by `(next_run_sec, tenant_id, job_id)`, respecting `coalesce_missed` storm prevention and automatically disabling completed `OneShot` jobs.
- **Zstd-Compressed Hibernation Checkpoint (`exportCheckpoint` / `importCheckpoint`)**:
  - Serializes all tenant schedules to a compact binary frame (`CPS1`) and compresses with `cap:pack` (`zstdCompressWithLevel` level 3 / `zstdDecompress`) for ~10x smaller idle-tenant hibernation snapshots on SQLite/disk.

## Quick Example

```cp
const std = @import("std");
import {
    CronExpr,
    AgentScheduler,
    freeDueTriggers,
    utcToEpoch,
} from "@cap/agent-scheduler";

const alloc = std.heap.page_allocator;

let sched = AgentScheduler.init(alloc);
defer sched.deinit();

const now = utcToEpoch(2024, 2, 29, 8, 50, 0);
* = sched.addCronJob("tenant-acme", "heartbeat", "actor-1", "*/15 9-17 * * 1-5", now, 15, true, "{\"op\":\"ping\"}")?;
* = sched.addIntervalJob("tenant-acme", "sync", "actor-2", 60, now, 5, true, "{\"op\":\"sync\"}")?;
* = sched.addOneShotJob("tenant-acme", "followup", "actor-1", now + 30, 0, "{\"op\":\"remind\"}")?;

const triggers = sched.pollDue(alloc, now + 900, 16)?;
defer freeDueTriggers(alloc, triggers);

// Hibernate to Zstd-compressed binary checkpoint
const blob = sched.exportCheckpoint(alloc)?;
defer alloc.free(blob);
```

## License

MIT
