# standard-as-callback@2.1.0 (Agent Quickref)

> Bridge Result/Promise-style outcomes to Node-style (err, value) callbacks with spread and error normalization (migrated from npm/standard-as-callback@2.1.0) | License: MIT
> Import: `import { ... } from "standard-as-callback";` | Full types: `src/index.d.cp`

## Functions
- `export fn Outcome(comptime T: type): type;`
- `export fn normalizeReason(reason: &[]u8): &[]u8;`
- `export fn asCallback(comptime T: type, outcome: Outcome(T), nodeback: (&((&[]u8)?, T?) => void)?, _: Options): Outcome(T);`
- `export fn asCallbackWithCtx(comptime T: type, comptime Ctx: type, outcome: Outcome(T), ctx: Ctx, nodeback: (&(Ctx, (&[]u8)?, T?) => !void)?): !Outcome(T);`
- `export fn asCallbackSpread(comptime T: type, outcome: Outcome([]const T), nodeback: (&((&[]u8)?, &[]T) => void)?, options: Options): Outcome([]const T);`
