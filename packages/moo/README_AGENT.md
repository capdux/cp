# moo@0.5.3 (Agent Quickref)

> Highly-optimised tokenizer/lexer generator | License: BSD-3-Clause
> Import: `import { ... } from "moo";` | Full types: `src/index.d.cp`

## Functions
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
