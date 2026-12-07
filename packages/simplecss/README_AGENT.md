# simplecss@0.2.2 (Agent Quickref)

> A simple CSS 2 parser and selector (pure CP 1:1 port of crates.io/simplecss). | License: Apache-2.0 OR MIT
> Import: `import { ... } from "simplecss";` | Full types: `src/index.d.cp`

## Functions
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
