# bs-logger@0.2.6 (Agent Quickref)

> Lightweight structured logger with LogLevels, LogContexts, targets, formatters, and testing mock | License: MIT
> Import: `import { ... } from "bs-logger";` | Full types: `src/index.d.cp`

## Functions
- `export fn resetSequence(next: u64);`
- `export fn lastSequenceNumber(): u64;`
- `export fn createLogger(alloc: std.mem.Allocator, reg: &FormatterRegistry, opts: LoggerOptions): !Logger;`
- `export fn createLoggerMock(alloc: std.mem.Allocator, reg: &FormatterRegistry, mock: &mut LogTargetMock, entries: &[]ContextEntry): !Logger;`
