[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# csso

> 版本：`5.0.5` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CSS minifier with structural optimizations: CSS AST parser/generator, color/number/dimension/shorthand replacement, specificity engine, and 8-pass restructuring

## 安装与导入

```bash
cap add csso
```

```cp
import { syntaxParse } from "csso";
```

## 核心导出 API

- `export fn syntaxParse(alloc: std.mem.Allocator, source: &[]u8): !StyleSheet;`
- `export fn syntaxGenerate(alloc: std.mem.Allocator, sheet: StyleSheet): ![]u8;`
- `export fn compress(alloc: std.mem.Allocator, sheet: &mut StyleSheet, opts: MinifyOptions): !CleanStats;`
- `export fn minify(alloc: std.mem.Allocator, source: &[]u8, opts: MinifyOptions): !MinifyResult;`
- `export fn minifyBlock(alloc: std.mem.Allocator, source: &[]u8, opts: MinifyOptions): !MinifyResult;`
