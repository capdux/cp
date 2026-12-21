// Source: crates.io/dlib@0.5.3 (https://github.com/elinorbgr/dlib, MIT) | Upstream LOC: 409 -> CP LOC: 350 (85.6%)
// Optional runtime dynamic library loader (`DynLib`, `SymbolTable`, `DlError`, POSIX `dlopen`/`dlsym`/`dlclose`).

const std = @import("std");

pub const DlError = error{
    CantOpen,
    MissingSymbol,
    InvalidName,
    AlreadyClosed,
    UnsupportedPlatform,
    OutOfMemory,
};

pub const RTLD_LAZY: c_int = 0x00001;
pub const RTLD_NOW: c_int = 0x00002;
pub const RTLD_LOCAL: c_int = 0x00000;
pub const RTLD_GLOBAL: c_int = 0x00100;

pub const OpenFlags = struct {
    pub bits: c_int,

    pub const LAZY: OpenFlags = OpenFlags{ .bits = RTLD_LAZY };
    pub const NOW: OpenFlags = OpenFlags{ .bits = RTLD_NOW };
    pub const GLOBAL_LAZY: OpenFlags = OpenFlags{ .bits = RTLD_LAZY | RTLD_GLOBAL };
    pub const GLOBAL_NOW: OpenFlags = OpenFlags{ .bits = RTLD_NOW | RTLD_GLOBAL };

    pub fn isLazy(): bool {
        return (_.bits & RTLD_LAZY) != 0;
    }

    pub fn isGlobal(): bool {
        return (_.bits & RTLD_GLOBAL) != 0;
    }
};

extern fn dlopen(filename: ([*:0]const u8)?, flags: c_int): (*anyopaque)?;
extern fn dlsym(handle: (*anyopaque)?, symbol: [*:0]const u8): (*anyopaque)?;
extern fn dlclose(handle: *anyopaque): c_int;
extern fn dlerror(): ([*:0]const u8)?;

pub struct ErrorDetail {
    pub kind: []const u8,
    pub target: []const u8,
    pub message: []const u8,

    pub static fn cantOpen(lib_name: []const u8, msg: []const u8): ErrorDetail {
        return ErrorDetail{ .kind = "CantOpen", .target = lib_name, .message = msg };
    }

    pub static fn missingSymbol(sym_name: []const u8): ErrorDetail {
        return ErrorDetail{ .kind = "MissingSymbol", .target = sym_name, .message = "symbol not found in dynamic library" };
    }
}

/// Platform-aware shared library filename builder (`lib<name>.so`, `lib<name>.dylib`, `<name>.dll`).
pub fn libraryFilename(allocator: std.mem.Allocator, base_name: []const u8): ![]u8 {
    if (base_name.len == 0) return DlError.InvalidName;
    if (std.mem.indexOfScalar(u8, base_name, '/') != null or std.mem.indexOfScalar(u8, base_name, '.') != null) {
        return unsafe { allocator.dupe(u8, base_name) };
    }
    const os_tag = @import("builtin").os.tag;
    return switch (os_tag) {
        .macos, .ios => std.fmt.allocPrint(allocator, "lib{s}.dylib", .{base_name}),
        .windows => std.fmt.allocPrint(allocator, "{s}.dll", .{base_name}),
        else => std.fmt.allocPrint(allocator, "lib{s}.so", .{base_name}),
    };
}

/// Return the last `dlerror()` message string, if any.
pub fn lastDlError(): ([]const u8)? {
    if (comptime @import("builtin").os.tag == .windows) return null;
    const raw = unsafe { dlerror() };
    if (raw != null) {
        const cstr = raw.?;
        return std.mem.span(cstr);
    }
    return null;
}

/// Dynamic shared library handle wrapping POSIX `dlopen`/`dlsym`/`dlclose`.
pub struct DynLib {
    pub handle: (*anyopaque)?,
    pub name: []const u8,
    pub owns_handle: bool,

    /// Open a shared library by path or soname with default `RTLD_LAZY` flags.
    pub static fn open(allocator: std.mem.Allocator, lib_name: []const u8): !DynLib {
        return DynLib.openWithFlags(allocator, lib_name, OpenFlags.LAZY);
    }

    /// Open the current process's global symbol table (`dlopen(NULL, RTLD_LAZY)`).
    pub static fn openSelf(): !DynLib {
        if (comptime @import("builtin").os.tag == .windows) {
            return DlError.UnsupportedPlatform;
        }
        const h = unsafe { dlopen(null, RTLD_LAZY) };
        if (h == null) return DlError.CantOpen;
        return DynLib{
            .handle = h,
            .name = "<self>",
            .owns_handle = true,
        };
    }

    /// Open a shared library by path or soname with explicit `OpenFlags`.
    pub static fn openWithFlags(allocator: std.mem.Allocator, lib_name: []const u8, flags: OpenFlags): !DynLib {
        if (comptime @import("builtin").os.tag == .windows) {
            return DlError.UnsupportedPlatform;
        }
        if (lib_name.len == 0) return DlError.InvalidName;
        let zbuf = try unsafe { allocator.alloc(u8, lib_name.len + 1) };
        defer { unsafe { allocator.free(zbuf); } }
        @memcpy(zbuf[0..lib_name.len], lib_name);
        zbuf[lib_name.len] = 0;
        const cpath: [*:0]const u8 = unsafe { @ptrCast(zbuf.ptr) };
        const h = unsafe { dlopen(cpath, flags.bits) };
        if (h == null) return DlError.CantOpen;
        return DynLib{
            .handle = h,
            .name = lib_name,
            .owns_handle = true,
        };
    }

    /// Try opening from a prioritized list of candidate library names (e.g. `["libfoo.so.2", "libfoo.so"]`).
    pub static fn openAny(allocator: std.mem.Allocator, candidates: []const []const u8): !DynLib {
        let i: usize = 0;
        while (i < candidates.len) {
            const opened: DynLib? = DynLib.open(allocator, candidates[i]) catch null;
            if (opened != null) return opened.?;
            i += 1;
        }
        return DlError.CantOpen;
    }

    pub fn isOpen(): bool {
        return _.handle != null;
    }

    /// Look up a raw opaque symbol pointer by name.
    pub fn symbolRaw(allocator: std.mem.Allocator, sym_name: []const u8): !(*anyopaque) {
        if (_.handle == null) return DlError.AlreadyClosed;
        if (sym_name.len == 0) return DlError.InvalidName;
        let zbuf = try unsafe { allocator.alloc(u8, sym_name.len + 1) };
        defer { unsafe { allocator.free(zbuf); } }
        @memcpy(zbuf[0..sym_name.len], sym_name);
        zbuf[sym_name.len] = 0;
        const csym: [*:0]const u8 = unsafe { @ptrCast(zbuf.ptr) };
        const sym_raw = unsafe { dlsym(_.handle, csym) };
        if (sym_raw != null) {
            return sym_raw.?;
        }
        return DlError.MissingSymbol;
    }

    /// Look up a typed symbol (e.g. `*const fn (...) callconv(.c) ...`) by name.
    pub fn symbol(comptime T: type, allocator: std.mem.Allocator, sym_name: []const u8): !T {
        const raw = try _.symbolRaw(allocator, sym_name);
        return unsafe { @ptrCast(@alignCast(raw)) };
    }

    /// Check whether a symbol exists in this library without returning it.
    pub fn hasSymbol(allocator: std.mem.Allocator, sym_name: []const u8): bool {
        const res: (*anyopaque)? = _.symbolRaw(allocator, sym_name) catch null;
        return res != null;
    }

    /// Close the library handle (`dlclose`).
    pub fn close(*_) {
        if (_.handle != null) {
            const h = _.handle.?;
            if (_.owns_handle and @import("builtin").os.tag != .windows) {
                * = unsafe { dlclose(h) };
            }
            _.handle = null;
        }
    }
}

pub struct SymbolEntry {
    pub name: []const u8,
    pub ptr: *anyopaque,
}

/// Resolved symbol table holding a batch of dynamically loaded function/data pointers (mirrors `external_library!` struct).
pub struct SymbolTable {
    pub allocator: std.mem.Allocator,
    pub lib: DynLib,
    pub symbols: std.ArrayListUnmanaged(SymbolEntry),

    pub static fn init(allocator: std.mem.Allocator, lib: DynLib): SymbolTable {
        return SymbolTable{
            .allocator = allocator,
            .lib = lib,
            .symbols = std.ArrayListUnmanaged(SymbolEntry).empty,
        };
    }

    pub fn deinit(*_) {
        _.symbols.deinit(_.allocator);
        _.lib.close();
    }

    pub fn loadSymbol(*_, sym_name: []const u8): !(*anyopaque) {
        const p = try _.lib.symbolRaw(_.allocator, sym_name);
        try _.symbols.append(_.allocator, SymbolEntry{ .name = sym_name, .ptr = p });
        return p;
    }

    pub fn loadAll(*_, sym_names: []const []const u8): !void {
        let i: usize = 0;
        while (i < sym_names.len) {
            * = try _.loadSymbol(sym_names[i]);
            i += 1;
        }
    }

    pub fn getRaw(sym_name: []const u8): (*anyopaque)? {
        let i: usize = 0;
        while (i < _.symbols.items.len) {
            if (std.mem.eql(u8, _.symbols.items[i].name, sym_name)) {
                return _.symbols.items[i].ptr;
            }
            i += 1;
        }
        return null;
    }

    pub fn getTyped(comptime T: type, sym_name: []const u8): T? {
        const raw = _.getRaw(sym_name);
        if (raw != null) {
            return unsafe { @ptrCast(@alignCast(raw.?)) };
        }
        return null;
    }

    pub fn count(): usize {
        return _.symbols.items.len;
    }
}

/// Convenience helper: open a library and verify all required symbols exist in one call.
pub fn openWithSymbols(allocator: std.mem.Allocator, lib_name: []const u8, required_symbols: []const []const u8): !SymbolTable {
    const lib = try DynLib.open(allocator, lib_name);
    let table = SymbolTable.init(allocator, lib);
    errdefer table.deinit();
    try table.loadAll(required_symbols);
    return table;
}

/// Convenience helper: open the current process symbol table and resolve `required_symbols`.
pub fn openSelfWithSymbols(allocator: std.mem.Allocator, required_symbols: []const []const u8): !SymbolTable {
    const lib = try DynLib.openSelf();
    let table = SymbolTable.init(allocator, lib);
    errdefer table.deinit();
    try table.loadAll(required_symbols);
    return table;
}

/// Check if a library can be opened on the current system without keeping it loaded.
pub fn isLibraryAvailable(allocator: std.mem.Allocator, lib_name: []const u8): bool {
    let opened: DynLib? = DynLib.open(allocator, lib_name) catch null;
    if (opened != null) {
        opened.?.close();
        return true;
    }
    return false;
}

/// Format a list of missing symbols from `candidates` against an open `DynLib`.
pub fn findMissingSymbols(
    allocator: std.mem.Allocator,
    lib: *const DynLib,
    candidates: []const []const u8,
): ![][]const u8 {
    let missing = std.ArrayListUnmanaged([]const u8).empty;
    errdefer missing.deinit(allocator);
    let i: usize = 0;
    while (i < candidates.len) {
        if (!lib.hasSymbol(allocator, candidates[i])) {
            try missing.append(allocator, candidates[i]);
        }
        i += 1;
    }
    return missing.toOwnedSlice(allocator);
}

/// Count how many symbols from `candidates` are present in `lib`.
pub fn countAvailableSymbols(allocator: std.mem.Allocator, lib: *const DynLib, candidates: []const []const u8): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < candidates.len) {
        if (lib.hasSymbol(allocator, candidates[i])) n += 1;
        i += 1;
    }
    return n;
}

/// Validate a C symbol identifier (ASCII letter/underscore followed by alphanumerics/underscores).
pub fn isValidSymbolName(name: []const u8): bool {
    if (name.len == 0) return false;
    const c0 = name[0];
    if (!((c0 >= 'a' and c0 <= 'z') or (c0 >= 'A' and c0 <= 'Z') or c0 == '_')) return false;
    let i: usize = 1;
    while (i < name.len) {
        const c = name[i];
        const ok = (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or (c >= '0' and c <= '9') or c == '_';
        if (!ok) return false;
        i += 1;
    }
    return true;
}

/// Return the default shared library file extension for the host OS (`".so"`, `".dylib"`, or `".dll"`).
pub fn hostLibExtension(): []const u8 {
    return switch (@import("builtin").os.tag) {
        .macos, .ios => ".dylib",
        .windows => ".dll",
        else => ".so",
    };
}

/// Return the default shared library filename prefix for the host OS (`"lib"` on Unix, `""` on Windows).
pub fn hostLibPrefix(): []const u8 {
    return switch (@import("builtin").os.tag) {
        .windows => "",
        else => "lib",
    };
}

/// Return true if `path` ends with a known dynamic library extension (`.so`, `.dylib`, `.dll`, or `.so.<ver>`).
pub fn isDynamicLibraryPath(path: []const u8): bool {
    if (std.mem.endsWith(u8, path, ".so")) return true;
    if (std.mem.endsWith(u8, path, ".dylib")) return true;
    if (std.mem.endsWith(u8, path, ".dll")) return true;
    if (std.mem.indexOf(u8, path, ".so.") != null) return true;
    return false;
}

/// Join a directory path and a library base name into a host-formatted shared library path.
pub fn libraryPathInDir(allocator: std.mem.Allocator, dir: []const u8, base_name: []const u8): ![]u8 {
    const fname = try libraryFilename(allocator, base_name);
    defer { unsafe { allocator.free(fname); } }
    if (dir.len == 0) return unsafe { allocator.dupe(u8, fname) };
    if (dir[dir.len - 1] == '/') {
        return std.fmt.allocPrint(allocator, "{s}{s}", .{ dir, fname });
    }
    return std.fmt.allocPrint(allocator, "{s}/{s}", .{ dir, fname });
}
