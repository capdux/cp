# @cap/icu-locale@2.4.0 (Agent Quickref)

> ICU4X icu_locale native Rust C-ABI bindings (BCP-47 canonicalization, maximize/minimize likely subtags) for CP | License: Unicode-3.0
> Import: `import { ... } from "@cap/icu-locale";` | Full types: `src/index.d.cp`

## Types & Constants
- `export error IcuLocaleError { InvalidLocale, OutOfMemory }`

## Functions
- `export fn version(): &[]u8;`
- `export fn canonicalize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`
- `export fn maximize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`
- `export fn minimize(alloc: std.mem.Allocator, tag: &[]u8): ![]u8;`
