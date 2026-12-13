[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# io-close

> Version: `0.3.7` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Explicit error-preserving handle close utilities for I/O writers

## Install & Import

```bash
cap add io-close
```

```cp
import { mapErrno } from "io-close";
```

## Core Exported API

- `export class ClosableFile`
- `export class SinkCloser`
- `export fn mapErrno(err: std.posix.E): CloseError?;`
- `export fn closeRawFd(fd: std.posix.fd_t): void ! CloseError;`
- `export fn closeWriter(writer: auto): !void;`
- `export fn ClosableBufWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;`
- `export fn ClosableLineWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;`
