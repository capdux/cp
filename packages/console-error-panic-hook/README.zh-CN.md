[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# console-error-panic-hook

> 版本：`0.1.7` | 许可证：`Apache-2.0/MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Panic hook that formats panic location, message, and stack trace to console/stderr with atomic setOnce guard (migrated from crates.io/console_error_panic_hook@0.1.7)

## 安装与导入

```bash
cap add console-error-panic-hook
```

```cp
import { setSink } from "console-error-panic-hook";
```

## 核心导出 API

- `export fn setSink(sink: HookSink?);`
- `export fn setStackTraceLimit(limit: u32);`
- `export fn getStackTraceLimit(): u32;`
- `export fn isInstalled(): bool;`
- `export fn invocationCount(): usize;`
- `export fn resetForTest();`
- `export fn formatPanicMessage(allocator: std.mem.Allocator, info: PanicInfo): ![]u8;`
- `export fn hook(info: PanicInfo);`
- `export fn setOnce(): bool;`
