# io-close@0.3.7 (Agent Quickref)

> Explicit error-preserving handle close utilities for I/O writers | License: MIT OR Apache-2.0
> Import: `import { ... } from "io-close";` | Full types: `src/index.d.cp`

## Functions
- `export fn mapErrno(err: std.posix.E): CloseError?;`
- `export fn closeRawFd(fd: std.posix.fd_t): void ! CloseError;`
- `export fn closeWriter(writer: auto): !void;`
- `export fn ClosableBufWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;`
- `export fn ClosableLineWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;`
