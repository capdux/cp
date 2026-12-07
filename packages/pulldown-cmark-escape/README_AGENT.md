# pulldown-cmark-escape@0.11.0 (Agent Quickref)

> An escape library for HTML created in the pulldown-cmark project — 1:1 port of crates.io/pulldown-cmark-escape | License: MIT
> Import: `import { ... } from "pulldown-cmark-escape";` | Full types: `src/index.d.cp`

## Functions
- `export fn createHtmlEscapeTable(body: bool): [256]u8;`
- `export fn escapeHref(w: auto, s: &[]u8): !void;`
- `export fn escapeHtml(w: auto, s: &[]u8): !void;`
- `export fn escapeHtmlBodyText(w: auto, s: &[]u8): !void;`
- `export fn escapeHtmlScalar(w: auto, s: &[]u8, table: &[256]u8): !void;`
- `export fn createSimdLookup(): [16]u8;`
- `export fn computeSpecialMask(bytes: &[]u8, offset: usize): u16;`
- `export fn escapeHtmlSimd(w: auto, s: &[]u8, table: &[256]u8): !void;`
- `export fn escapeHrefToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn escapeHtmlToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn escapeHtmlBodyTextToString(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
