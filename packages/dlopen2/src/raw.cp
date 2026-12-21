// Low-level POSIX `dlopen`/`dlsym`/`dlclose`/`dlerror`/`dladdr` API mirroring `dlopen2::raw`.

const std = @import("std");
import { DlopenError } from "./err.cp";
import { toCStringAlloc } from "./utils.cp";

pub const RTLD_LAZY: c_int = 0x00001;
pub const RTLD_NOW: c_int = 0x00002;
pub const RTLD_LOCAL: c_int = 0x00000;
pub const RTLD_GLOBAL: c_int = 0x00100;
pub const RTLD_NODELETE: c_int = 0x01000;
pub const RTLD_NOLOAD: c_int = 0x00004;
pub const DEFAULT_FLAGS: c_int = RTLD_LOCAL | RTLD_LAZY;

pub extern fn dlopen(filename: ([*:0]const u8)?, flags: c_int): (*anyopaque)?;
pub extern fn dlsym(handle: (*anyopaque)?, symbol: [*:0]const u8): (*anyopaque)?;
pub extern fn dlclose(handle: *anyopaque): c_int;
pub extern fn dlerror(): ([*:0]const u8)?;

/// POSIX `Dl_info` structure populated by `dladdr(3)`.
pub const DlInfo = extern struct {
    dli_fname: ([*:0]const u8)?,
    dli_fbase: (*anyopaque)?,
    dli_sname: ([*:0]const u8)?,
    dli_saddr: (*anyopaque)?,
};

pub extern fn dladdr(addr: *const anyopaque, info: *DlInfo): c_int;

pub const RawHandle = (*anyopaque)?;

/// Return the last dynamic linker error string if present, or `null`.
pub fn lastDlError(): ([]const u8)? {
    const raw = unsafe { dlerror() };
    if (raw != null) {
        return std.mem.span(raw.?);
    }
    return null;
}

/// Clear any stale error from `dlerror()`.
pub fn clearDlError() {
    * = unsafe { dlerror() };
}

/// Open a shared library by path or SONAME with optional POSIX `RTLD_*` flags.
pub fn openLib(allocator: std.mem.Allocator, name: []const u8, flags: c_int?): !*anyopaque {
    const cpath = try toCStringAlloc(allocator, name);
    defer { unsafe { allocator.free(cpath); } }
    clearDlError();
    const fl = flags orelse DEFAULT_FLAGS;
    const h = unsafe { dlopen(cpath.ptr, fl) };
    if (h != null) return h.?;
    return DlopenError.OpeningLibraryError;
}

/// Open the current executable / main program handle (`dlopen(NULL, DEFAULT_FLAGS)`).
pub fn openSelf(): !*anyopaque {
    clearDlError();
    const h = unsafe { dlopen(null, DEFAULT_FLAGS) };
    if (h != null) return h.?;
    return DlopenError.OpeningLibraryError;
}

/// Look up a raw symbol pointer from `handle` (may return `null` if symbol legitimately has NULL value).
pub fn getRawSym(allocator: std.mem.Allocator, handle: *anyopaque, name: []const u8): !((*anyopaque)?) {
    const cname = try toCStringAlloc(allocator, name);
    defer { unsafe { allocator.free(cname); } }
    clearDlError();
    const sym = unsafe { dlsym(handle, cname.ptr) };
    if (sym == null) {
        const err_msg = lastDlError();
        if (err_msg != null) return DlopenError.SymbolGettingError;
    }
    return sym;
}

/// Close an opened library handle.
pub fn closeLib(handle: *anyopaque): bool {
    const rc = unsafe { dlclose(handle) };
    return rc == 0;
}

/// Main low-level interface for opening and querying a dynamic link library (`dlopen2::raw::Library`).
pub struct RawLibrary {
    pub handle: (*anyopaque)?,

    pub static fn open(allocator: std.mem.Allocator, name: []const u8): !RawLibrary {
        const h = try openLib(allocator, name, null);
        return .{ .handle = h };
    }

    pub static fn openWithFlags(allocator: std.mem.Allocator, name: []const u8, flags: c_int?): !RawLibrary {
        const h = try openLib(allocator, name, flags);
        return .{ .handle = h };
    }

    pub static fn openSelfLib(): !RawLibrary {
        const h = try openSelf();
        return .{ .handle = h };
    }

    pub fn isOpen(): bool {
        return _.handle != null;
    }

    /// Obtain a non-null raw symbol pointer; returns `DlopenError.NullSymbol` if symbol address is null.
    pub fn symbolRaw(allocator: std.mem.Allocator, name: []const u8): !*anyopaque {
        const h = _.handle orelse return DlopenError.LibraryAlreadyClosed;
        const sym = try getRawSym(allocator, h, name);
        return sym orelse DlopenError.NullSymbol;
    }

    /// Obtain a raw symbol pointer that may legally be `null`.
    pub fn symbolRawOrNull(allocator: std.mem.Allocator, name: []const u8): !((*anyopaque)?) {
        const h = _.handle orelse return DlopenError.LibraryAlreadyClosed;
        return getRawSym(allocator, h, name);
    }

    /// Obtain a typed pointer/function-pointer symbol of type `T` (must be pointer-sized).
    pub fn symbol(comptime T: type, allocator: std.mem.Allocator, name: []const u8): !T {
        if (@sizeOf(T) != @sizeOf(*anyopaque)) return DlopenError.InvalidSymbolSize;
        const raw = try _.symbolRaw(allocator, name);
        unsafe {
            return @ptrCast(@alignCast(raw));
        }
    }

    pub fn intoRaw(): (*anyopaque)? {
        return _.handle;
    }

    pub fn deinit(*_) {
        if (h := _.handle) {
            * = closeLib(h);
            _.handle = null;
        }
    }
}

/// Information about a symbol overlapping a given address (`dlopen2::raw::OverlappingSymbol`).
pub struct OverlappingSymbol {
    pub name: []u8,
    pub addr: *const anyopaque,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
    }
}

/// Dynamic library address metadata returned by `AddressInfoObtainer.obtain` (`dlopen2::raw::AddressInfo`).
pub struct AddressInfo {
    pub dll_path: []u8,
    pub dll_base_addr: (*const anyopaque)?,
    pub overlapping_symbol: OverlappingSymbol?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.dll_path); }
        if (_.overlapping_symbol != null) _.overlapping_symbol.?.deinit(allocator);
    }
}

/// Queries OS dynamic linker metadata (`dladdr`) for any symbol address.
pub struct AddressInfoObtainer {
    pub initialized: bool,

    pub static fn init(): AddressInfoObtainer {
        return .{ .initialized = true };
    }

    pub fn obtain(allocator: std.mem.Allocator, addr: *const anyopaque): !AddressInfo {
        let info: DlInfo = .{
            .dli_fname = null,
            .dli_fbase = null,
            .dli_sname = null,
            .dli_saddr = null,
        };
        const rc = unsafe { dladdr(addr, &info) };
        if (rc == 0) return DlopenError.AddrNotMatchingDll;

        const fname = if (p := info.dli_fname) std.mem.span(p) else "";
        const dll_path = try unsafe { allocator.dupe(u8, fname) };
        errdefer { unsafe { allocator.free(dll_path); } }

        let ov: OverlappingSymbol? = null;
        if (info.dli_saddr != null and info.dli_sname != null) {
            const sname = try unsafe { allocator.dupe(u8, std.mem.span(info.dli_sname.?)) };
            ov = .{ .name = sname, .addr = info.dli_saddr.? };
        }

        return .{
            .dll_path = dll_path,
            .dll_base_addr = info.dli_fbase,
            .overlapping_symbol = ov,
        };
    }
}
