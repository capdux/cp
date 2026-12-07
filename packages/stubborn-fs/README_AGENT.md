# stubborn-fs@2.0.0 (Agent Quickref)

> Resilient filesystem wrappers with retriable error classification and change-error tolerance (migrated from npm/stubborn-fs@2.0.0) | License: MIT
> Import: `import { ... } from "stubborn-fs";` | Full types: `src/index.d.cp`

## Functions
- `export fn isChangeErrorOk(code: &[]u8, is_user_root: bool): bool;`
- `export fn isRetriableError(code: &[]u8): bool;`
- `export fn onChangeError(code: &[]u8, is_user_root: bool): !void;`
- `export fn attempt(comptime T: type, op: &() => !T): T?;`
- `export fn retryWithCtx(comptime T: type, comptime Ctx: type, ctx: Ctx, policy: RetryPolicy, op: &(Ctx) => !T): !T;`
- `export fn attemptExists(path: &[]u8): bool;`
- `export fn attemptMkdir(path: &[]u8);`
- `export fn attemptUnlink(path: &[]u8);`
- `export fn retryWriteFile(path: &[]u8, content: &[]u8);`
- `export fn retryReadFile(path: &[]u8): &[]u8;`
- `export fn retryRename(old_path: &[]u8, new_path: &[]u8);`
