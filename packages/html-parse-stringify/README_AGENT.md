# html-parse-stringify@4.0.1 (Agent Quickref)

> Parses well-formed HTML (meaning all tags closed) into an AST and back. quickly. | License: MIT
> Import: `import { ... } from "html-parse-stringify";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum NodeType`

## Functions
- `export fn isVoidElement(name: &[]u8): bool;`
- `export fn isWhitespace(c: u8): bool;`
- `export fn isWhitespaceOnly(s: &[]u8): bool;`
- `export fn isTagStartChar(c: u8): bool;`
- `export fn isRawTextTag(name: &[]u8): bool;`
- `export fn sliceContainsName(list: &[]&[]u8, name: &[]u8): bool;`
- `export fn extractTagName(tag: &[]u8): (&[]u8)?;`
- `export fn isUnquotedAttrChar(c: u8): bool;`
- `export fn parseTag(allocator: std.mem.Allocator, tag: &[]u8): !&mut ASTNode;`
- `export fn findNextTagMatch(html: &[]u8, start_pos: usize): TagMatch?;`
- `export fn replaceSentinelInPlace(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn restoreSentinels(allocator: std.mem.Allocator, nodes: &[]&mut ASTNode): !bool;`
- `export fn countChar(s: &[]u8, ch: u8): usize;`
- `export fn isTagAllowed(name: &[]u8, options: ParseOptions): bool;`
- `export fn parse(allocator: std.mem.Allocator, html_input: &[]u8, options: ParseOptions): !Document;`
- `export fn appendAttrString(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), attrs: &[]Attr): !bool;`
- `export fn appendStringifyNode(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), node: &ASTNode): !bool;`
- `export fn stringify(allocator: std.mem.Allocator, nodes: &[]&mut ASTNode): ![]u8;`
