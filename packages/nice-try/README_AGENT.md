# nice-try@5.0.0 (Agent Quickref)

> Tries to execute a function and discards any error that occurs | License: MIT
> Import: `import { ... } from "nice-try";` | Full types: `src/index.d.cp`

## Functions
- `export fn niceTry(comptime T: type, func: &() => T ! AnyErr): T?;`
- `export fn niceTryWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr): T?;`
- `export fn niceTryOr(comptime T: type, func: &() => T ! AnyErr, fallback: T): T;`
- `export fn niceTryOrWith(comptime A: type, comptime T: type, arg: A, func: &(A) => T ! AnyErr, fallback: T): T;`
- `export fn niceTryVoid(func: &() => void ! AnyErr): bool;`
