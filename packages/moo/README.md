[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# moo

> Version: `0.5.3` | License: `BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Highly-optimised tokenizer/lexer generator

## Install & Import

```bash
cap add moo
```

```cp
import { keywords } from "moo";
```

## Core Exported API

- `export class KeywordEntry`
- `export class KeywordMap`
- `export class RuleSpec`
- `export class StateSpec`
- `export class Token`
- `export class LexerState`
- `export class Lexer`
- `export fn keywords(allocator: std.mem.Allocator, entries: &[]KeywordEntry): KeywordMap ! MooError;`
- `export fn errorRule(type_name: string): RuleSpec;`
- `export fn fallbackRule(type_name: string): RuleSpec;`
- `export fn includeState(state_name: string): RuleSpec;`
- `export fn reEscape(allocator: std.mem.Allocator, s: string): []u8 ! MooError;`
- `export fn countCaptureGroups(pat: string): usize;`
- `export fn padLeft(allocator: std.mem.Allocator, s: string, length: usize): []u8 ! MooError;`
- `export fn lastNLines(allocator: std.mem.Allocator, input: string, num_lines: usize): []string ! MooError;`
- `export fn defaultErrorGroup(): CompiledGroup;`
- `export fn patternLessThan(_ctx: void, a: Pattern, b: Pattern): bool;`
- `export fn compileRegexPattern(allocator: std.mem.Allocator, pat: string, line_breaks: bool): CompiledRegex ! MooError;`
- `export fn freeState(allocator: std.mem.Allocator, st: &mut CompiledState);`
- `export fn compileRulesList(allocator: std.mem.Allocator, name: string, rules: &[]RuleSpec, has_states: bool): CompiledState ! MooError;`
- `export fn findStateIndex(states: &[]CompiledState, name: string): usize?;`
- `export fn checkStateGroup(g: CompiledGroup, states: &[]CompiledState): void ! MooError;`
- `export fn compile(allocator: std.mem.Allocator, rules: &[]RuleSpec): Lexer ! MooError;`
- `export fn compileStates(allocator: std.mem.Allocator, raw_states: &[]StateSpec, start: string?): Lexer ! MooError;`
