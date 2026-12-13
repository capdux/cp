# askama_escape@0.16.1 (Agent Quickref)

> HTML and text escaping extracted from Askama — 1:1 pure CP port of crates.io/askama_escape | License: MIT OR Apache-2.0
> Import: `import { ... } from "askama_escape";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class AsciiChar`
- `export class AsciiStr`
- `export class EscapeTable`
- `export enum EscaperKind`
- `export class Html`
- `export class Text`
- `export class Escaped`

## Functions
- `export fn isAsciiStr(src: &[]u8): bool;`
- `export fn newSized8(src: &[]u8): [8]AsciiChar;`
- `export fn getEscaped(byte: u8): [2]u8?;`
- `export fn writeEscapedStr(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;`
- `export fn writeEscapedChar(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;`
- `export fn escapedHtmlLen(src: &[]u8): usize;`
- `export fn needsHtmlEscape(src: &[]u8): bool;`
- `export fn escape(src: &[]u8, kind: EscaperKind): Escaped;`
- `export fn escapeHtml(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;`
- `export fn escapeHtmlToString(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn escapeHtmlChar(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;`
