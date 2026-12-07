# json-parse-better-errors@1.0.2 (Agent Quickref)

> JSON.parse with context information on error | License: MIT
> Import: `import { ... } from "json-parse-better-errors";` | Full types: `src/index.d.cp`

## Functions
- `export fn formatNonStringError(allocator: std.mem.Allocator, is_empty_array: bool, repr: &[]u8): ![]u8;`
- `export fn asciiStartsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;`
- `export fn extractErrorIndex(err_msg: &[]u8, txt_len: usize): usize?;`
- `export fn formatContextMessage(allocator: std.mem.Allocator, base_message: &[]u8, txt: &[]u8, err_idx: usize?, context_opt: usize?): ![]u8;`
- `export fn locateJsonError(allocator: std.mem.Allocator, txt: &[]u8): LocatedError;`
- `export fn parseJson(allocator: std.mem.Allocator, txt: &[]u8, context: usize?): !ParseOutcome;`
