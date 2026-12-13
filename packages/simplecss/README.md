[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# simplecss

> Version: `0.2.2` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A simple CSS 2 parser and selector (pure CP 1:1 port of crates.io/simplecss).

## Install & Import

```bash
cap add simplecss
```

```cp
import { specificityGreater } from "simplecss";
```

## Core Exported API

- `export class Declaration`
- `export class Rule`
- `export class StyleSheet`
- `export class DeclarationTokenizer`
- `export fn specificityGreater(a: [3]u8, b: [3]u8): bool;`
- `export fn consumeStatement(allocator: std.mem.Allocator, s: &mut Stream, rules: &mut std.ArrayList(Rule)): UnitResult;`
- `export fn consumeAtRule(s: &mut Stream): UnitResult;`
- `export fn consumeRuleSet(allocator: std.mem.Allocator, s: &mut Stream, rules: &mut std.ArrayList(Rule)): UnitResult;`
- `export fn consumeBlock(s: &mut Stream);`
- `export fn consumeUntilBlockEnd(s: &mut Stream);`
- `export fn consumeDeclarations(allocator: std.mem.Allocator, s: &mut Stream): std.ArrayList(Declaration);`
- `export fn consumeDeclaration(s: &mut Stream): DeclarationResult;`
- `export fn consumeDigits(s: &mut Stream);`
- `export fn consumeTerm(s: &mut Stream): UnitResult;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`simplecss@0.2.2`) (https://github.com/linebender/simplecss), License: Apache-2.0 OR MIT
