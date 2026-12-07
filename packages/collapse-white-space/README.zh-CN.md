[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# collapse-white-space

> 版本：`2.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Replace multiple white-space characters with a single space

## 安装与导入

```bash
cap add collapse-white-space
```

```cp
import { isJsUnicodeSpace } from "collapse-white-space";
```

## 核心导出 API

- `export enum Style`
- `export fn isJsUnicodeSpace(cp: u32): bool;`
- `export fn matchWhitespaceAt(value: string, pos: usize, style: Style): usize;`
- `export fn replaceLineEnding(run: string): string;`
- `export fn replaceRun(run: string, start: usize, end: usize, total_len: usize, options: Options): string;`
- `export fn collapseWhiteSpace(allocator: std.mem.Allocator, value: string, options: Options): ![]u8;`
