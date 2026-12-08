# structmeta@0.4.0 (Agent Quickref)

> Parse Rust attribute arguments into typed structs (Flag, NameValue, NameArgs, Name, ToTokens delimiter groups) (migrated from crates.io/structmeta) | License: MIT OR Apache-2.0
> Import: `import { ... } from "structmeta";` | Full types: `src/index.d.cp`

## Functions
- `export fn renderToTokens(allocator: std.mem.Allocator, fields: &[]TokenField): ![]u8;`
- `export fn needsSpaceBefore(prev: u8): bool;`
- `export fn needsSpaceBetween(prev: u8, next: u8): bool;`
- `export fn extractAttributeInner(attr_src: &[]u8): !&[]u8;`
- `export fn formatMetaArgs(allocator: std.mem.Allocator, args: MetaArgs): ![]u8;`
- `export fn countFlags(args: MetaArgs): usize;`
- `export fn countNameValues(args: MetaArgs): usize;`
- `export fn countNameArgs(args: MetaArgs): usize;`
- `export fn parseAttribute(allocator: std.mem.Allocator, attr_src: &[]u8): !MetaArgs;`
- `export fn generateToTokensImpl(allocator: std.mem.Allocator, struct_name: &[]u8, field_names: &[]&[]u8): ![]u8;`
- `export fn generateParseSkeleton(allocator: std.mem.Allocator, struct_name: &[]u8): ![]u8;`
- `export fn parseNestedArgs(allocator: std.mem.Allocator, args: MetaArgs, key: &[]u8): !MetaArgs?;`
- `export fn getRequiredPositionalString(args: MetaArgs, index: usize): !&[]u8;`
- `export fn getRequiredPositionalInt(args: MetaArgs, index: usize): !i64;`
- `export fn hasParameter(args: MetaArgs, key: &[]u8): bool;`
- `export fn isEmptyArgs(args: MetaArgs): bool;`
- `export fn formatError(err_code: StructMetaError): &[]u8;`
- `export fn extractAttributeName(attr_src: &[]u8): !&[]u8;`
- `export fn getNameOrValue(args: MetaArgs, key: &[]u8): !Name([]const u8)?;`
- `export fn formatFullAttribute(allocator: std.mem.Allocator, attr_name: &[]u8, args: MetaArgs): ![]u8;`
- `export fn validateTokenFields(fields: &[]TokenField): bool;`
- `export fn collectPositionals(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg);`
- `export fn collectNamed(allocator: std.mem.Allocator, args: MetaArgs): !std.ArrayListUnmanaged(ParsedArg);`
- `export fn isEnabled(args: MetaArgs, key: &[]u8): bool;`
- *(+20 more in `src/index.d.cp`)*
