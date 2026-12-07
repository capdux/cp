# peg-runtime@0.8.6 (Agent Quickref)

> Support types for rust-peg parsers | License: MIT
> Import: `import { ... } from "peg-runtime";` | Full types: `src/index.d.cp`

## Functions
- `export fn Matched(comptime T: type): type;`
- `export fn RuleResult(comptime T: type): type;`
- `export fn ParseError(comptime L: type): type;`
- `export fn SliceInput(comptime T: type): type;`
- `export fn callCustomClosure(comptime I: type, comptime T: type, f: (I, usize) => RuleResult(T), input: I, pos: usize): RuleResult(T);`
