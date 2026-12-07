# simple-plist@1.3.1 (Agent Quickref)

> Apple XML and binary (.plist) reader and writer in pure CP (npm/simple-plist 1:1 port) | License: MIT
> Import: `import { ... } from "simple-plist";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PlistFormat`

## Functions
- `export fn detectFormat(data: &[]u8): PlistFormat?;`
- `export fn skipWs(src: &[]u8, start: usize): usize;`
- `export fn unescapeXml(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;`
- `export fn appendEscapedXml(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;`
- `export fn parseXml(allocator: std.mem.Allocator, xml: &[]u8): !PlistValue;`
- `export fn parse(allocator: std.mem.Allocator, data: &[]u8): !PlistValue;`
- `export fn writeXmlValue(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: PlistValue, depth: usize): !void;`
- `export fn stringify(allocator: std.mem.Allocator, value: PlistValue): ![]u8;`
- `export fn appendBplistLen(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), marker: u8, n: usize): !void;`
- `export fn encodeBplistObj(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), offsets: &mut std.ArrayList(u32), val: PlistValue): !u16;`
- `export fn createBinary(allocator: std.mem.Allocator, value: PlistValue): ![]u8;`
- `export fn readFileSync(allocator: std.mem.Allocator, file_path: &[]u8): !PlistValue;`
- `export fn writeFileSync(allocator: std.mem.Allocator, file_path: &[]u8, value: PlistValue): !void;`
- `export fn writeBinaryFileSync(allocator: std.mem.Allocator, file_path: &[]u8, value: PlistValue): !void;`
