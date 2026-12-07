# one-time@1.0.0 (Agent Quickref)

> Run the supplied function exactly one time (once) — 1:1 port of npm/one-time | License: MIT
> Import: `import { ... } from "one-time";` | Full types: `src/index.d.cp`

## Functions
- `export fn extractFnName(raw_name: &[]u8): &[]u8;`
- `export fn one(comptime Arg: type, comptime Ret: type, callback: &(Arg) => Ret, raw_name: &[]u8): OneTime<Arg, Ret>;`
- `export fn oneVoid(comptime Ret: type, callback: &() => Ret, raw_name: &[]u8): OneTimeVoid<Ret>;`
- `export fn oneCtx(comptime Ctx: type, comptime Arg: type, comptime Ret: type, ctx: &mut Ctx, callback: &(&mut Ctx, Arg) => Ret, raw_name: &[]u8): OneTimeCtx<Ctx, Arg, Ret>;`
- `export fn oneAsync(comptime Arg: type, comptime Ret: type, callback: &(Arg) => Ret ! AnyErr, raw_name: &[]u8): OneTimeAsync<Arg, Ret>;`
