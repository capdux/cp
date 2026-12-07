# console-error-panic-hook@0.1.7 (Agent Quickref)

> Panic hook that formats panic location, message, and stack trace to console/stderr with atomic setOnce guard (migrated from crates.io/console_error_panic_hook@0.1.7) | License: Apache-2.0/MIT
> Import: `import { ... } from "console-error-panic-hook";` | Full types: `src/index.d.cp`

## Functions
- `export fn setSink(sink: HookSink?);`
- `export fn setStackTraceLimit(limit: u32);`
- `export fn getStackTraceLimit(): u32;`
- `export fn isInstalled(): bool;`
- `export fn invocationCount(): usize;`
- `export fn resetForTest();`
- `export fn formatPanicMessage(allocator: std.mem.Allocator, info: PanicInfo): ![]u8;`
- `export fn hook(info: PanicInfo);`
- `export fn setOnce(): bool;`
