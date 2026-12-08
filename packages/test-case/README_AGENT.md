# test-case@3.4.1 (Agent Quickref)

> Parametrized test case and Cartesian test matrix runner & generator (migrated from crates.io/test-case) | License: MIT
> Import: `import { ... } from "test-case";` | Full types: `src/index.d.cp`

## Functions
- `export fn TestCase(comptime Input: type, comptime Expected: type): type;`
- `export fn runCases(comptime Input: type, comptime Expected: type, cases: &[]TestCase(Input, Expected), func: &(Input) => Expected, eq: &(Expected, Expected) => bool): CaseRunReport;`
- `export fn runMatrix2(comptime A: type, comptime B: type, xs: &[]A, ys: &[]B, check: &(A, B) => bool): CaseRunReport;`
- `export fn formatCaseIdentifier(allocator: std.mem.Allocator, index: usize, desc: &[]u8): ![]u8;`
