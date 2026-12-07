# p-finally@3.0.0 (Agent Quickref)

> Cleanup combinator helper for result/error paths — pure CP port of sindresorhus/p-finally | License: MIT
> Import: `import { ... } from "p-finally";` | Full types: `src/index.d.cp`

## Functions
- `export fn pFinally(comptime T: type, result: !T, onFinally: (&() => void)?): !T;`
- `export fn pFinallyCtx(comptime T: type, comptime Ctx: type, result: !T, ctx: Ctx, onFinally: &(Ctx) => void): !T;`
