# graphql-tag@2.12.7 (Agent Quickref)

> GraphQL query template tag with document caching, fragment deduplication, and loader query extraction. | License: MIT
> Import: `import { ... } from "graphql-tag";` | Full types: `src/index.d.cp`
> Deps: `graphql`

## Functions
- `export fn isNormSep(c: u8): bool;`
- `export fn normalize(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn extractImports(allocator: std.mem.Allocator, source: &[]u8): ![]&[]u8;`
- `export fn containsStr(list: &[]&[]u8, needle: &[]u8): bool;`
- `export fn parseDefinitions(allocator: std.mem.Allocator, body: &[]u8): ![]DefinitionNode;`
