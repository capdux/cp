[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# repeat-string

> 版本：`1.6.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Repeat the given string n times. Fastest implementation for repeating a string.

## 安装与导入

```bash
cap add repeat-string
```

```cp
import { repeat } from "repeat-string";
```

## 核心导出 API

- `export fn repeat(alloc: std.mem.Allocator, str: &[]u8, num_in: usize): ![]u8;`
