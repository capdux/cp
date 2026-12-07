# inflections@1.1.1 (Agent Quickref)

> String case & inflection transformations (camelCase, PascalCase, snake_case, kebab-case, Train-Case, CONSTANT_CASE, Title Case, sentence case, ordinalize/deordinalize) — 1:1 port of crates.io/inflections | License: MIT
> Import: `import { ... } from "inflections";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum CaseStyle`

## Functions
- `export fn convertCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): ![]u8;`
- `export fn isCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): !bool;`
