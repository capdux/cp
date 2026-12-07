# batch@0.6.1 (Agent Quickref)

> Simple async/concurrent batch runner with configurable concurrency, progress tracking, and error collection | License: MIT
> Import: `import { ... } from "batch";` | Full types: `src/index.d.cp`

## Functions
- `export fn monotonicNs(): i64;`
- `export fn ProgressEvent(comptime T: type): type;`
- `export fn BatchTask(comptime Ctx: type, comptime T: type): type;`
- `export fn BatchResult(comptime T: type): type;`
- `export fn Batch(comptime Ctx: type, comptime T: type): type;`
