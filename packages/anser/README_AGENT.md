# anser@2.3.6 (Agent Quickref)

> A low level parser for ANSI sequences (HTML, JSON, text, 256-color palette, truecolor, linkify, escapeForHtml). | License: MIT
> Import: `import { ... } from "anser";` | Full types: `src/index.d.cp`

## Functions
- `export fn freeJsonEntries(alloc: std.mem.Allocator, entries: []AnserJsonEntry);`
- `export fn setOptString(alloc: std.mem.Allocator, slot: &mut ([]u8)?, value: (&[]u8)?): !void;`
- `export fn escapeForHtmlImpl(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn isHexDigit(c: u8): bool;`
- `export fn isLinkChar(c: u8): bool;`
- `export fn linkifyImpl(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn matchCsi(text: &[]u8): CsiMatch?;`
- `export fn jsParseInt(s: &[]u8): i32?;`
- `export fn applyReverseDecoration(alloc: std.mem.Allocator, entry: &mut AnserJsonEntry, use_classes: bool): !void;`
- `export fn escapeForHtml(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn linkify(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn ansiToHtml(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]u8;`
- `export fn ansiToJson(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]AnserJsonEntry;`
- `export fn ansiToText(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
