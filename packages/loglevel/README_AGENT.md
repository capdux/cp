# loglevel@1.9.2 (Agent Quickref)

> Minimal lightweight logging library with levels (trace/debug/info/warn/error/silent), named loggers, persistence, and custom methodFactory | License: MIT
> Import: `import { ... } from "loglevel";` | Full types: `src/index.d.cp`

## Functions
- `export fn levelName(lvl: LogLevel): &[]u8;`
- `export fn parseLevel(name: &[]u8): LogLevel ! LevelError;`
- `export fn levelFromNum(n: u8): LogLevel ! LevelError;`
- `export fn normalizeLevel(input: &[]u8): LogLevel ! LevelError;`
- `export fn noopLogFn(_ctx: (&mut anyopaque)?, _method_name: &[]u8, _level: LogLevel, _logger_name: (&[]u8)?, _msg: &[]u8);`
- `export fn defaultLogFn(_ctx: (&mut anyopaque)?, method_name: &[]u8, _level: LogLevel, logger_name: (&[]u8)?, msg: &[]u8);`
- `export fn defaultMethodFactory(_method_name: &[]u8, _level: LogLevel, _logger_name: (&[]u8)?): LogFn;`
