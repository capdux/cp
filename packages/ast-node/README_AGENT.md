# ast-node@8.0.0 (Agent Quickref)

> SWC AST node derive and attribute macro expanders (Spanned, DeserializeEnum, Encode, Decode, ast_node, ast_serde) (CP port of crates.io/ast_node) | License: Apache-2.0
> Import: `import { ... } from "ast-node";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class AstNodeArgs`
- `export class EnumAstNodeOptions`

## Functions
- `export fn expandAstNodeStructImpl(allocator: std.mem.Allocator, args: AstNodeArgs, input: DeriveInput): ![]u8;`
- `export fn expandAstSerde(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;`
- `export fn expandAstNode(allocator: std.mem.Allocator, raw_args: &[]u8, input: DeriveInput, item_source: &[]u8): ![]u8;`
