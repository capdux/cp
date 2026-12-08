# test-log@0.2.21 (Agent Quickref)

> Test runner logging & tracing initialization wrapper in pure CP (1:1 port of crates.io/test-log) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "test-log";` | Full types: `src/index.d.cp`

## Functions
- `export fn initTestLogging(cfg: TestLogConfig): bool;`
- `export fn resetTestLogging();`
- `export fn activeLevel(): LogLevel;`
- `export fn isInitialized(): bool;`
- `export fn runWithLogging(comptime R: type, cfg: TestLogConfig, ctx: auto, test_fn: &(@TypeOf(ctx)) => R): R;`
