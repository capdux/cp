# promise-retry@2.0.1 (Agent Quickref)

> Retries a function that returns a result/error with exponential backoff — pure CP port of IndigoUnited/node-promise-retry | License: MIT
> Import: `import { ... } from "promise-retry";` | Full types: `src/index.d.cp`
> Deps: `p-retry`

## Functions
- `export fn AttemptOutcome(comptime T: type): type;`
- `export fn RetryResult(comptime T: type): type;`
- `export fn isRetryError(code: &[]u8): bool;`
- `export fn promiseRetry(comptime T: type, comptime Ctx: type, options: RetryOptions, ctx: Ctx, attempt_fn: &(Ctx, u32) => AttemptOutcome(T)): RetryResult(T);`
