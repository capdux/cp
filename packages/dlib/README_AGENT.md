# dlib@0.5.3 (Agent Quickref)

> Dynamic C shared library loader (dlopen/dlsym/dlclose) and symbol resolver in pure CP (1:1 port of crates.io/dlib) | License: MIT
> Import: `import { ... } from "dlib";` | Full types: `src/index.d.cp`

## Functions
- `export fn dlopen(filename: [*:0]&u8!?, flags: c_int): (&mut anyopaque)?;`
- `export fn dlsym(handle: (&mut anyopaque)?, symbol: [*:0]&u8!): (&mut anyopaque)?;`
- `export fn dlclose(handle: &mut anyopaque): c_int;`
- `export fn dlerror(): [*:0]&u8!?;`
- `export fn libraryFilename(allocator: std.mem.Allocator, base_name: &[]u8): ![]u8;`
- `export fn lastDlError(): (&[]u8)?;`
- `export fn openWithSymbols(allocator: std.mem.Allocator, lib_name: &[]u8, required_symbols: &[]&[]u8): !SymbolTable;`
- `export fn openSelfWithSymbols(allocator: std.mem.Allocator, required_symbols: &[]&[]u8): !SymbolTable;`
- `export fn isLibraryAvailable(allocator: std.mem.Allocator, lib_name: &[]u8): bool;`
- `export fn findMissingSymbols(allocator: std.mem.Allocator, lib: &DynLib, candidates: &[]&[]u8): ![]&[]u8;`
- `export fn countAvailableSymbols(allocator: std.mem.Allocator, lib: &DynLib, candidates: &[]&[]u8): usize;`
- `export fn isValidSymbolName(name: &[]u8): bool;`
- `export fn hostLibExtension(): &[]u8;`
- `export fn hostLibPrefix(): &[]u8;`
- `export fn isDynamicLibraryPath(path: &[]u8): bool;`
- `export fn libraryPathInDir(allocator: std.mem.Allocator, dir: &[]u8, base_name: &[]u8): ![]u8;`
