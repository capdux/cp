[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# leac

> Version: `0.7.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Lexer / tokenizer — 1:1 port of npm/leac

## Install & Import

```bash
cap add leac
```

```cp
import { escapeRegExp } from "leac";
```

## Core Exported API

- `export class Options`
- `export class Position`
- `export class PositionQuery`
- `export class Token`
- `export class LexerResult`
- `export class Rule`
- `export class Quant`
- `export class Lexer`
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
