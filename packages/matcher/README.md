[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# matcher

> Version: `7.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Simple wildcard matching (pure CP 1:1 port of npm matcher).

## Install & Import

```bash
cap add matcher
```

```cp
import { splitOnWildcards } from "matcher";
```

## Core Exported API

- `export class MatcherOptions`
- `export class CompiledPattern`
- `export class CompiledMatcher`
- `export fn splitOnWildcards(alloc: std.mem.Allocator, pattern: &[]u8): ![][]u8;`
- `export fn matchesParts(input: &[]u8, parts: &[]&[]u8): bool;`
- `export fn normalizeCase(alloc: std.mem.Allocator, input: &[]u8, case_sensitive: bool): ![]u8;`
- `export fn matcher(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): ![]&[]u8;`
- `export fn isMatch(alloc: std.mem.Allocator, inputs: &[]&[]u8, patterns: &[]&[]u8, options: MatcherOptions): !bool;`
- `export fn isMatchOne(alloc: std.mem.Allocator, input: &[]u8, pattern: &[]u8, options: MatcherOptions): !bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`matcher@7.0.0`) (https://github.com/sindresorhus/matcher), License: MIT
