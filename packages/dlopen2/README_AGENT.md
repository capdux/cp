# dlopen2@0.9.0 (Agent Quickref)

> Dynamic link library loading with raw, symbor, and wrapper APIs (CP port of crates.io/dlopen2) | License: MIT
> Import: `import { ... } from "dlopen2";` | Full types: `src/index.d.cp`

## Functions
- `export fn openLibrary(allocator: std.mem.Allocator, name: &[]u8): !RawLibrary;`
- `export fn obtainAddressInfo(allocator: std.mem.Allocator, addr: &anyopaque): !AddressInfo;`
- `export fn bindSelfSymbols(allocator: std.mem.Allocator, specs: &[]SymbolSpec): !WrapperContainer;`
