# lower-case@3.0.0 (Agent Quickref)

> Transform into a lower cased string with Unicode SpecialCasing locale support (npm lower-case 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "lower-case";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum SupportedLocale`

## Functions
- `export fn eqlIgnoreCaseAscii(a: &[]u8, b: &[]u8): bool;`
- `export fn resolveLocale(locale: &[]u8): SupportedLocale?;`
- `export fn isSupportedLocale(locale: &[]u8): bool;`
- `export fn toLowerCodepoint(cp: u21): u21;`
- `export fn appendCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), cp: u21): !void;`
- `export fn lowerCase(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn lowerCaseBuf(str: &[]u8, out: []u8): usize;`
- `export fn localeLowerCase(allocator: std.mem.Allocator, str: &[]u8, locale: &[]u8): ![]u8;`
