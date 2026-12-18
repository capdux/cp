# `@cap/agent-cron-scheduler`

Pure-CP, zero-FFI, deterministic `~init()`/`deinit()` RAII multi-tenant AI Agent **proactive heartbeat, 5-field POSIX Cron wakeup & anti-thundering-herd scheduling engine**.

Designed for CapClaw proactive agent tasks (morning briefings, monitors, reminders) and Capdux 10,000+ hibernating Actor wakeups.

## Features

- **Pure-CP 5-Field POSIX Cron & Gregorian Calendar Engine** (`parseCronExpr`, `nextCronFireEpochSec`, `nextCronFireEpochMs`):
  - Supports `*`, `*/step`, `a-b`, `a-b/step`, `a,b,c`, `a/step`, and preset macros (`@hourly`, `@daily`, `@midnight`, `@weekly`, `@monthly`, `@yearly`, `@annually`).
  - Exact Howard Hinnant O(1) civil calendar arithmetic handling leap years (including Feb 29), month lengths, Sunday `0`/`7` equivalence, and per-job fixed timezone offsets (`tz_offset_minutes`).
- **Deterministic Anti-Thundering-Herd Jitter** (`computeDeterministicJitterMs`):
  - Uses FNV-1a64 + SplitMix64 avalanche hashing over `(tenant_id, job_id, scheduled_epoch_ms)` to spread identical top-of-hour crons (e.g. `0 9 * * *` across 10,000 tenants) smoothly over `[0, jitter_max_ms]`.
- **Three Schedule Modes & Misfire Policies**:
  - `Cron`, `Interval` (heartbeat), and `OneShot` (auto-completing delayed reminder).
  - `MisfirePolicy`: `Skip`, `CoalesceOne`, and `FireAll` (bounded by `max_misfire_burst` and `misfire_grace_ms`).
- **Lease Re-entrancy Guard, Concurrency Caps, Retry & DLQ Circuit Breaker**:
  - Per-tenant concurrency slot limits (`setTenantConcurrencyLimit`) and per-job `max_concurrent_runs`.
  - Exclusive lease tokens prevent duplicate execution and stale completions (`LeaseMismatch` / `LeaseExpired`).
  - `reclaimExpiredLeases` automatically recovers timed-out workers.
  - Exponential backoff retries (`failRun`), Dead-Letter Queue (`listDeadLetters`, `replayDeadLetter`, `purgeDeadLetter`), and automatic `CircuitOpen` protection after consecutive failures.
- **RFC 8878 Zstd (`"CRN1"`) Schedule Archive & Cold Restore**:
  - 36-byte dual FNV-1a64 self-verifying `"CRN1"` frame compressed via `cap:pack`.
  - Supports full-hub (`exportArchive`) and single-tenant (`exportTenantArchive`) export, single-bit tamper detection (`ChecksumMismatch`), and atomic staged restore (`importArchive`).

## Quick Start

```cp
const std = @import("std");
import {
    CronSchedulerHub,
    CronJobConfig,
    MisfirePolicy,
} from "@cap/agent-cron-scheduler";

pub fn example(alloc: std.mem.Allocator): void! {
    let hub = CronSchedulerHub.init(alloc);
    defer hub.deinit();

    const now_ms: i64 = 1_767_225_600_000; // 2026-01-01T00:00:00Z

    // Register a UTC+8 09:00 morning briefing with 60s anti-thundering-herd jitter
    hub.registerCronJob(CronJobConfig {
        tenant_id: "tenant-acme",
        job_id: "morning-briefing",
        agent_id: "agent-exec-assistant",
        cron_expr: "0 9 * * *",
        payload: "{\"kind\":\"morning_briefing\"}",
        tz_offset_minutes: 480,
        jitter_max_ms: 60_000,
        misfire_policy: .CoalesceOne,
        now_ms: now_ms,
    })?;

    // Poll due runs at 2026-01-01T01:01:00Z (09:01 UTC+8)
    let batch = hub.pollDueRuns(alloc, now_ms + 3_660_000, 64)?;
    defer batch.deinit();

    let i: usize = 0;
    while (i < batch.len()) {
        const lease = batch.items[i];
        hub.completeRun(lease.tenant_id, lease.run_id, lease.lease_token, now_ms + 3_661_000)?;
        i += 1;
    }

    // Export Zstd "CRN1" state archive
    const archive = hub.exportArchive(alloc)?;
    defer alloc.free(archive);
}
```

## License

MIT
