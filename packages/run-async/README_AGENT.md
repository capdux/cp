# run-async@4.0.6 (Agent Quickref)

> Utility method to run a function either synchronously or asynchronously using a callback or deferred result (npm run-async 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "run-async";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum OutcomeKind`
- `export enum WarningKind`

## Functions
- `export fn isPromise(obj: Deferred?): bool;`
- `export fn runAsyncInto(ctx: &mut RunContext, func: TaskFn, args: &[]&[]u8);`
- `export fn runAsync(func: TaskFn, args: &[]&[]u8, cb: CompletionCb?, proxy_property: &[]u8): RunContext;`
- `export fn runAsyncCb(func: CbTaskFn, args: &[]&[]u8, expected_arity: usize, cb: CompletionCb?): RunContext;`
