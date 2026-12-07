[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# leac

> 版本：`0.7.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Lexer / tokenizer — 1:1 port of npm/leac

## 安装与导入

```bash
cap add leac
```

```cp
import { escapeRegExp } from "leac";
```

## 核心导出 API

- `export fn escapeRegExp(allocator: std.mem.Allocator, str: &[]u8): []u8 ! AnyErr;`
- `export fn toLowerAscii(c: u8): u8;`
- `export fn eqChar(a: u8, b: u8, ci: bool): bool;`
- `export fn isSpaceChar(c: u8): bool;`
- `export fn isWordChar(c: u8): bool;`
- `export fn isDigitChar(c: u8): bool;`
- `export fn matchEscapeClass(esc: u8, c: u8, ci: bool): bool;`
- `export fn matchSingleAtom(pat: &[]u8, pidx: usize, ch: u8, ci: bool): usize?;`
- `export fn atomEnd(pat: &[]u8, pidx: usize): usize;`
- `export fn parseQuantifier(pat: &[]u8, qidx: usize): Quant;`
- `export fn matchSeq(pat: &[]u8, pidx: usize, input: &[]u8, pos: usize, ci: bool): usize?;`
- `export fn matchStickyPattern(pattern: &[]u8, input: &[]u8, offset: usize, case_insensitive: bool): usize;`
- `export fn applyReplaceTemplate(allocator: std.mem.Allocator, matched: &[]u8, template: &[]u8): []u8 ! AnyErr;`
- `export fn hasFlag(flags: &[]u8, target: u8): bool;`
- `export fn createLexer(rules: &[]Rule, state: &[]u8, options: Options): Lexer ! AnyErr;`
- `export fn createLexerWithOptions(rules: &[]Rule, options: Options): Lexer ! AnyErr;`
