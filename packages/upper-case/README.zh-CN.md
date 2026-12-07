[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# upper-case

> 版本：`3.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform into upper case string

## 安装与导入

```bash
cap add upper-case
```

```cp
import { startsWithAt } from "upper-case";
```

## 核心导出 API

- `export fn startsWithAt(s: string, pos: usize, prefix: string): bool;`
- `export fn upperCodepoint(cp: u32): u32;`
- `export fn upperCase(allocator: std.mem.Allocator, str: string): ![]u8;`
- `export fn localeUpperCase(allocator: std.mem.Allocator, str: string, locale: string): ![]u8;`
