# console-control-strings@1.1.0 (Agent Quickref)

> Cross-platform ANSI console control strings in pure CP (1:1 port of iarna/console-control-strings) | License: ISC
> Import: `import { ... } from "console-control-strings";` | Full types: `src/index.d.cp`

## Functions
- `export fn formatCsiOpt(alloc: std.mem.Allocator, num: usize?, suffix: &[]u8): ![]u8;`
- `export fn up(alloc: std.mem.Allocator, num: usize?): ![]u8;`
- `export fn down(alloc: std.mem.Allocator, num: usize?): ![]u8;`
- `export fn forward(alloc: std.mem.Allocator, num: usize?): ![]u8;`
- `export fn back(alloc: std.mem.Allocator, num: usize?): ![]u8;`
- `export fn nextLine(alloc: std.mem.Allocator, num: usize?): ![]u8;`
- `export fn previousLine(alloc: std.mem.Allocator, num: usize?): ![]u8;`
- `export fn horizontalAbsolute(alloc: std.mem.Allocator, num: usize): ![]u8;`
- `export fn eraseData(): &[]u8;`
- `export fn eraseLine(): &[]u8;`
- `export fn goto(alloc: std.mem.Allocator, x: usize, y: usize): ![]u8;`
- `export fn gotoSOL(): &[]u8;`
- `export fn beep(): &[]u8;`
- `export fn hideCursor(): &[]u8;`
- `export fn showCursor(): &[]u8;`
- `export fn colorNameToCode(name: &[]u8): !u8;`
- `export fn color(alloc: std.mem.Allocator, names: &[]&[]u8): ![]u8;`
- `export fn colorSingle(alloc: std.mem.Allocator, name: &[]u8): ![]u8;`
