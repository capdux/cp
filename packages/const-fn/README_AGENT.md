# const-fn@0.4.12 (Agent Quickref)

> Conditional const-fn attribute parser and expander supporting compiler version, nightly, cfg(...), and feature gates (migrated from crates.io/const_fn) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "const-fn";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ArgKind`
- `export enum TokenKind`

## Functions
- `export fn parseArg(raw_args: &[]u8): !ConstFnArg;`
- `export fn expand(allocator: std.mem.Allocator, raw_args: &[]u8, func_src: &[]u8, compiler: CompilerVersion): ![]u8;`
- `export fn expandCfgPair(allocator: std.mem.Allocator, cfg_expr: &[]u8, func: ParsedFunc): ![]u8;`
- `export fn formatCompileError(allocator: std.mem.Allocator, msg: &[]u8): ![]u8;`
- `export fn trimWs(s: &[]u8): &[]u8;`
- `export fn skipWs(s: &[]u8, start: usize): usize;`
- `export fn isIdentChar(ch: u8): bool;`
- `export fn startsWithKeyword(s: &[]u8, pos: usize, kw: &[]u8): bool;`
- `export fn containsFnHeader(s: &[]u8): bool;`
- `export fn findMatchingParen(s: &[]u8, open_idx: usize): usize?;`
- `export fn findMatchingBracket(s: &[]u8, open_idx: usize): usize?;`
- `export fn buildCfgAttrs(allocator: std.mem.Allocator, cfg_expr: &[]u8): !CfgAttrPair;`
- `export fn isConstFunction(func_src: &[]u8): bool;`
