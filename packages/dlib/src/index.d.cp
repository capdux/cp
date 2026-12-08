// Type definitions for CP

export fn dlopen(filename: [*:0]&u8!?, flags: c_int): (&mut anyopaque)?;
export fn dlsym(handle: (&mut anyopaque)?, symbol: [*:0]&u8!): (&mut anyopaque)?;
export fn dlclose(handle: &mut anyopaque): c_int;
export fn dlerror(): [*:0]&u8!?;
export class ErrorDetail {
    kind: &[]u8,
    target: &[]u8,
    message: &[]u8,
    fn cantOpen(lib_name: &[]u8, msg: &[]u8): ErrorDetail;
    fn missingSymbol(sym_name: &[]u8): ErrorDetail;
}

export fn libraryFilename(allocator: std.mem.Allocator, base_name: &[]u8): ![]u8;
export fn lastDlError(): (&[]u8)?;
export class DynLib {
    handle: (&mut anyopaque)?,
    name: &[]u8,
    owns_handle: bool,
    fn open(allocator: std.mem.Allocator, lib_name: &[]u8): !DynLib;
    fn openSelf(): !DynLib;
    fn openWithFlags(allocator: std.mem.Allocator, lib_name: &[]u8, flags: OpenFlags): !DynLib;
    fn openAny(allocator: std.mem.Allocator, candidates: &[]&[]u8): !DynLib;
    fn isOpen(): bool;
    fn symbolRaw(allocator: std.mem.Allocator, sym_name: &[]u8): !&mut anyopaque;
    fn symbol(comptime T: type, allocator: std.mem.Allocator, sym_name: &[]u8): !T;
    fn hasSymbol(allocator: std.mem.Allocator, sym_name: &[]u8): bool;
    fn close(_: auto);
}

export class SymbolEntry {
    name: &[]u8,
    ptr: &mut anyopaque,
}

export class SymbolTable {
    allocator: std.mem.Allocator,
    lib: DynLib,
    symbols: std.ArrayListUnmanaged(SymbolEntry),
    fn init(allocator: std.mem.Allocator, lib: DynLib): SymbolTable;
    fn deinit(_: auto);
    fn loadSymbol(_: auto, sym_name: &[]u8): !&mut anyopaque;
    fn loadAll(_: auto, sym_names: &[]&[]u8): !void;
    fn getRaw(sym_name: &[]u8): (&mut anyopaque)?;
    fn getTyped(comptime T: type, sym_name: &[]u8): T?;
    fn count(): usize;
}

export fn openWithSymbols(allocator: std.mem.Allocator, lib_name: &[]u8, required_symbols: &[]&[]u8): !SymbolTable;
export fn openSelfWithSymbols(allocator: std.mem.Allocator, required_symbols: &[]&[]u8): !SymbolTable;
export fn isLibraryAvailable(allocator: std.mem.Allocator, lib_name: &[]u8): bool;
export fn findMissingSymbols(allocator: std.mem.Allocator, lib: &DynLib, candidates: &[]&[]u8): ![]&[]u8;
export fn countAvailableSymbols(allocator: std.mem.Allocator, lib: &DynLib, candidates: &[]&[]u8): usize;
export fn isValidSymbolName(name: &[]u8): bool;
export fn hostLibExtension(): &[]u8;
export fn hostLibPrefix(): &[]u8;
export fn isDynamicLibraryPath(path: &[]u8): bool;
export fn libraryPathInDir(allocator: std.mem.Allocator, dir: &[]u8, base_name: &[]u8): ![]u8;
