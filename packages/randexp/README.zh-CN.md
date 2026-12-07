[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# randexp

> 版本：`0.7.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Create random strings that match a given regular expression.

## 安装与导入

```bash
cap add randexp
```

```cp
import { flipCase } from "randexp";
```

## 核心导出 API

- `export fn flipCase(ch: u8): u8;`
- `export fn addShorthand(set: &mut CharRange, esc: u8): bool;`
- `export fn decodeEscape(pat: string, idx: &mut usize): u8;`
- `export fn randexp(alloc: std.mem.Allocator, pattern: string, flags: string): ![]u8;`
