[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# moo

> 版本：`0.5.3` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Highly-optimised tokenizer/lexer generator

## 安装与导入

```bash
cap add moo
```

```cp
import { keywords } from "moo";
```

## 核心导出 API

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
