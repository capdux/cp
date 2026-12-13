# test-case-core@3.4.1 (Agent Quickref)

> Core parser, complex expectation DSL, test-matrix Cartesian product, and Rust test renderer for test-case (CP port of crates.io/test-case-core) | License: MIT
> Import: `import { ... } from "test-case-core";` | Full types: `src/index.d.cp`

## Functions
- `export fn renderSingleTestCase(allocator: std.mem.Allocator, raw_attr_args: &[]u8, fn_info: TestFnInfo, test_number: usize): ![]u8;`
- `export fn renderTestMatrix(allocator: std.mem.Allocator, raw_matrix_args: &[]u8, fn_info: TestFnInfo): ![]u8;`
