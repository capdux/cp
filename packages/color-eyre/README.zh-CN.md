[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# color-eyre

> 版本：`0.6.5` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Error report handler for panics and eyre errors with colorful backtraces, source snippets, and custom sections — pure CP port of crates.io/color-eyre

## 安装与导入

```bash
cap add color-eyre
```

```cp
import { eyre } from "color-eyre";
```

## 核心导出 API

- `export fn eyre(alloc: std.mem.Allocator, message: &[]u8): !Report;`
- `export fn defaultHooks(alloc: std.mem.Allocator): !HooksPair;`
