# scheduled-thread-pool@0.2.8 (Agent Quickref)

> Scheduled thread pool supporting immediate, delayed, fixed-rate, dynamic-rate, fixed-delay, and dynamic-delay job execution with cancellation — pure CP port of crates.io/scheduled-thread-pool | License: MIT/Apache-2.0
> Import: `import { ... } from "scheduled-thread-pool";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PoolError`
- `export enum OnPoolDropBehavior`
- `export enum JobKind`

## Functions
- `export fn workerMain(shared: &mut SharedPool, thread_name: ([]u8)?);`
- `export fn formatThreadName(allocator: std.mem.Allocator, pattern: &[]u8, index: usize): ![]u8;`
