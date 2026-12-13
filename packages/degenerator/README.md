[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# degenerator

> Version: `7.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compiles sync JavaScript functions into async functions with automatic async/await injection

## Install & Import

```bash
cap add degenerator
```

```cp
import { checkName } from "degenerator";
```

## Core Exported API

- `export enum NameMatcherKind`
- `export class NameMatcher`
- `export enum TokenKind`
- `export class Token`
- `export class FunctionSpan`
- `export class CalleeInfo`
- `export class InsertEdit`
- `export class CompileOptions`
- `export class CompiledFunction`
- `export fn checkName(name: string, matchers: &[]NameMatcher): bool;`
- `export fn isIdentStart(c: u8): bool;`
- `export fn isIdentPart(c: u8): bool;`
- `export fn tokenizeJs(alloc: std.mem.Allocator, code: string): !std.ArrayListUnmanaged(Token);`
- `export fn findMatchingPair(tokens: &[]Token, open_idx: usize, open_ch: string, close_ch: string): usize;`
- `export fn extractCalleeName(tokens: &[]Token, call_paren_idx: usize, buf: []u8): CalleeInfo?;`
- `export fn isPrecededByAwait(tokens: &[]Token, call_paren_idx: usize): bool;`
- `export fn isFunctionHeader(tokens: &[]Token, call_paren_idx: usize): bool;`
- `export fn degenerator(alloc: std.mem.Allocator, code: string, initial_names: &[]NameMatcher): ![]u8;`
- `export fn degeneratorStrings(alloc: std.mem.Allocator, code: string, names: &[]string): ![]u8;`
- `export fn compile(alloc: std.mem.Allocator, code: string, return_name: string, opts: CompileOptions): !CompiledFunction;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`degenerator@7.0.2`) (https://github.com/TooTallNate/proxy-agents), License: MIT
