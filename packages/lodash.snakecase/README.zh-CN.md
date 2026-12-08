[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lodash.snakecase

> 版本：`4.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

The lodash method _.snakeCase exported as a module

## 安装与导入

```bash
cap add lodash.snakecase
```

```cp
import { isComboMark } from "lodash.snakecase";
```

## 核心导出 API

- `export enum CharClass`
- `export fn isComboMark(cp: u32): bool;`
- `export fn isApostrophe(cp: u32): bool;`
- `export fn isUnicodeSpace(cp: u32): bool;`
- `export fn isBreakCodepoint(cp: u32): bool;`
- `export fn isUpperCodepoint(cp: u32): bool;`
- `export fn isLowerCodepoint(cp: u32): bool;`
- `export fn isEmojiCodepoint(cp: u32): bool;`
- `export fn isEmojiExtend(cp: u32): bool;`
- `export fn classifyCodepoint(cp: u32): CharClass;`
- `export fn deburrLetter(cp: u32): (&[]u8)?;`
- `export fn deburr(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn stripApostrophes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn hasUnicodeWord(input: &[]u8): bool;`
- `export fn asciiWords(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn tokenizeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]CpToken;`
- `export fn unicodeWords(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn words(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn snakeCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn snakeCaseOptional(allocator: std.mem.Allocator, input: (&[]u8)?): ![]u8;`
