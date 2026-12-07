# kuler@2.0.0 (Agent Quickref)

> Color your terminal using CSS/hex color codes — 1:1 port of npm/kuler | License: MIT
> Import: `import { ... } from "kuler";` | Full types: `src/index.d.cp`

## Functions
- `export fn hexDigit(ch: u8): u8;`
- `export fn parseHexByte(hi: u8, lo: u8): u8;`
- `export fn parseHex(color: &[]u8): [3]u8;`
- `export fn ansiCode(r: f64, g: f64, b: f64): u8;`
- `export fn rgbToAnsi(r: u8, g: u8, b: u8): u8;`
- `export fn kuler(text: &[]u8): Kuler;`
- `export fn kulerStyle(allocator: std.mem.Allocator, text: &[]u8, color: &[]u8): ![]u8;`
