# assert-cmd@2.2.2 (Agent Quickref)

> Test CLI Applications — pure CP port of crates.io/assert_cmd | License: MIT OR Apache-2.0
> Import: `import { ... } from "assert-cmd";` | Full types: `src/index.d.cp`

## Functions
- `export fn commandWithArgs(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Command;`
- `export fn runAndAssert(alloc: std.mem.Allocator, program: &[]u8, arg_list: &[]&[]u8): !Assert;`
