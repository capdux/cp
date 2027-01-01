# `@cap/async-worker`

Pure-CP Strict-RAII detached background job engine inspired by CapBIM's async Showroom AI job pipeline.

## Features

- **Detached Subprocess Execution (`spawnDetached`)**: Writes job spec/payload into an isolated workspace, launches a POSIX detached runner script (with optional `timeout -k 2` enforcement and `setsid` process-group isolation), reaps the lightweight launcher immediately (0 zombies), and records the detached OS PID.
- **Non-Blocking Atomic Polling (`pollJob`)**: Reads atomically replaced `<job_id>.status.json` files (`mv -f`), checks liveness (`kill(pid, 0)`) and timeout deadlines, and attaches bounded `stdout`/`stderr` logs upon completion.
- **Cancellation & Pruning**: `cancelJob` terminates the detached process group safely (rejecting `pid <= 1`) and marks the job `Cancelled`; `pruneCompleted` evicts expired terminal jobs from both memory and disk by TTL.
- **Concurrency & Path-Safety Guards**: Enforces `max_concurrency` and strict `isSafeJobId` (`[A-Za-z0-9_-]{3,64}`) validation.
- **100% Pure-CP Strict-RAII**: Zero `zig{}`, zero `var`, zero `anyopaque`, zero raw allocator calls, verified 0-byte leaks under `std.heap.DebugAllocator`.

## Exported API

- Types: `JobStatus`, `JobError`, `JobSpec`, `JobRecord`, `JobStore`, `AsyncWorkerPool`
- Helpers: `isSafeJobId`, `generateJobId`, `toStatusJson`, `parseStatusJson`, `nowEpochMs`, `sleepMs`, `isProcessAlive`, `terminateProcess`

## Quick Start

```cp
import { AsyncWorkerPool, JobSpec, JobStatus } from "@cap/async-worker";

let pool = AsyncWorkerPool.init(alloc, "/tmp/my-jobs", 4, 3600)?;
defer pool.deinit();

let spec = JobSpec.init(alloc, "echo-demo", "/bin/sh")?;
defer spec.deinit();
spec.addArg("-c")?;
spec.addArg("echo ok")?;

let job_id = pool.spawnDetached(spec)?;
defer job_id.deinit();
```
