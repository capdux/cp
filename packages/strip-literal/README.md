[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# strip-literal

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Strip comments and string literals from JavaScript code

## Install & Import

```bash
cap add strip-literal
```

```cp
import { isIdentStart } from "strip-literal";
```

## Core Exported API

- `export enum TokenType`
- `export class Token`
- `export class StripLiteralOptions`
- `export class StripLiteralDetailedResult`
- `export fn isIdentStart(b: u8): bool;`
- `export fn isIdentPart(b: u8): bool;`
- `export fn isDigit(b: u8): bool;`
- `export fn isHexDigit(b: u8): bool;`
- `export fn isSpace(b: u8): bool;`
- `export fn isRegexPrecedingKeyword(word: &[]u8): bool;`
- `export fn isRegexPrecedingPunctuator(tok: &[]u8): bool;`
- `export fn scanTemplateContinuation(code: &[]u8, start: usize): Token;`
- `export fn tokenize(allocator: std.mem.Allocator, code: &[]u8): ![]Token;`
- `export fn appendFilledPreservingNewlines(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), body: &[]u8, fillChar: u8): !void;`
- `export fn shouldStrip(body: &[]u8, filter: FilterFn?): bool;`
- `export fn stripLiteralFromToken(allocator: std.mem.Allocator, token: Token, fillChar: u8, filter: FilterFn?): ![]u8;`
- `export fn stripLiteral(allocator: std.mem.Allocator, code: &[]u8, options: StripLiteralOptions): ![]u8;`
- `export fn stripLiteralDetailed(allocator: std.mem.Allocator, code: &[]u8, options: StripLiteralOptions): !StripLiteralDetailedResult;`
- `export fn stripLiteralJsTokens(allocator: std.mem.Allocator, code: &[]u8, options: StripLiteralOptions): !StripLiteralDetailedResult;`
