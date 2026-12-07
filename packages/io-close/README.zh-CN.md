[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# io-close

> 版本：`0.3.7` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Explicit error-preserving handle close utilities for I/O writers

## 安装与导入

```bash
cap add io-close
```

```cp
import { mapErrno } from "io-close";
```

## 核心导出 API

- `export fn mapErrno(err: std.posix.E): CloseError?;`
- `export fn closeRawFd(fd: std.posix.fd_t): void ! CloseError;`
- `export fn closeWriter(writer: auto): !void;`
- `export fn ClosableBufWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;`
- `export fn ClosableLineWriter(comptime Inner: type, comptime BUF_SIZE: usize): type;`
