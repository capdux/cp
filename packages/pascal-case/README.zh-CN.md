[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# pascal-case

> 版本：`4.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Transform into a string of capitalized words without separators

## 安装与导入

```bash
cap add pascal-case
```

```cp
import { isLowerCodepoint } from "pascal-case";
```

## 核心导出 API

- `export fn isLowerCodepoint(cp: u21): bool;`
- `export fn isUpperCodepoint(cp: u21): bool;`
- `export fn isDigitCodepoint(cp: u21): bool;`
- `export fn isLetterCodepoint(cp: u21): bool;`
- `export fn isWordCodepoint(cp: u21): bool;`
- `export fn isTurkicLocale(locale: &[]u8): bool;`
- `export fn toLowerCodepoint(cp: u21, locale: &[]u8): u21;`
- `export fn toUpperCodepoint(cp: u21, locale: &[]u8): u21;`
- `export fn decodeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u21;`
- `export fn encodeCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn toLower(allocator: std.mem.Allocator, input: &[]u8, locale: &[]u8): ![]u8;`
- `export fn toUpper(allocator: std.mem.Allocator, input: &[]u8, locale: &[]u8): ![]u8;`
- `export fn split(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![][]u8;`
- `export fn freeWords(allocator: std.mem.Allocator, words: [][]u8);`
- `export fn pascalCaseTransform(allocator: std.mem.Allocator, word: &[]u8, index: usize, locale: &[]u8): ![]u8;`
- `export fn pascalCaseTransformMerge(allocator: std.mem.Allocator, word: &[]u8, locale: &[]u8): ![]u8;`
- `export fn containsByte(haystack: &[]u8, needle: u8): bool;`
- `export fn pascalCaseWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn pascalCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
