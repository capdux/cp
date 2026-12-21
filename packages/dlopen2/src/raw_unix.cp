// dlopen2::raw::unix — POSIX dlopen/dlsym/dlclose/dladdr bindings and flag utilities
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { DlopenError, ErrorDetail, ErrorKind } from "./err.cp";
import { RTLD_LAZY, RTLD_NOW, RTLD_LOCAL, RTLD_GLOBAL, RTLD_NODELETE, RTLD_NOLOAD, DlInfo, dlopen, dlsym, dlclose, dlerror, dladdr, clearDlError } from "./raw.cp";

/// Additional POSIX `dlopen` mode flags (`<dlfcn.h>`).
pub const RTLD_BINDING_MASK: c_int = 0x00003;
pub const RTLD_DEEPBIND: c_int = 0x00008;

/// Special pseudo-handles for POSIX `dlsym`.
pub const RTLD_NEXT_SENTINEL: isize = -1;
pub const RTLD_DEFAULT_SENTINEL: isize = 0;

/// Structured POSIX `dlopen` open flags.
pub struct UnixOpenFlags {
    pub lazy: bool = true,
    pub global: bool = false,
    pub local: bool = true,
    pub no_delete: bool = false,
    pub no_load: bool = false,
    pub deep_bind: bool = false,

    pub static fn defaultFlags(): UnixOpenFlags {
        return .{
            .lazy = true,
            .global = false,
            .local = true,
            .no_delete = false,
            .no_load = false,
            .deep_bind = false,
        };
    }

    pub static fn eagerLocal(): UnixOpenFlags {
        return .{
            .lazy = false,
            .global = false,
            .local = true,
            .no_delete = false,
            .no_load = false,
            .deep_bind = false,
        };
    }

    pub static fn eagerGlobal(): UnixOpenFlags {
        return .{
            .lazy = false,
            .global = true,
            .local = false,
            .no_delete = false,
            .no_load = false,
            .deep_bind = false,
        };
    }

    pub fn toBitmask(): c_int {
        let mask: c_int = if (_.lazy) RTLD_LAZY else RTLD_NOW;
        if (_.global) {
            mask |= RTLD_GLOBAL;
        } else {
            mask |= RTLD_LOCAL;
        }
        if (_.no_delete) mask |= RTLD_NODELETE;
        if (_.no_load) mask |= RTLD_NOLOAD;
        if (_.deep_bind) mask |= RTLD_DEEPBIND;
        return mask;
    }

    pub static fn fromBitmask(mask: c_int): UnixOpenFlags {
        const is_now = (mask & RTLD_NOW) != 0;
        const is_global = (mask & RTLD_GLOBAL) != 0;
        return .{
            .lazy = !is_now,
            .global = is_global,
            .local = !is_global,
            .no_delete = (mask & RTLD_NODELETE) != 0,
            .no_load = (mask & RTLD_NOLOAD) != 0,
            .deep_bind = (mask & RTLD_DEEPBIND) != 0,
        };
    }

    pub fn describe(allocator: std.mem.Allocator): ![]u8 {
        let parts = OwnedBytes.init(allocator);
        try parts.appendSlice(if (_.lazy) "RTLD_LAZY" else "RTLD_NOW");
        try parts.appendSlice(if (_.global) "|RTLD_GLOBAL" else "|RTLD_LOCAL");
        if (_.no_delete) try parts.appendSlice("|RTLD_NODELETE");
        if (_.no_load) try parts.appendSlice("|RTLD_NOLOAD");
        if (_.deep_bind) try parts.appendSlice("|RTLD_DEEPBIND");
        return try parts.toOwnedSlice();
    }
}

/// Read and duplicate the last `dlerror()` string if present.
pub fn lastDlErrorAlloc(allocator: std.mem.Allocator): !(([]u8)?) {
    const raw = unsafe { dlerror() };
    if (ptr := raw) {
        const span = std.mem.span(ptr);
        const dup = try unsafe { allocator.dupe(u8, span) };
        return dup;
    }
    return null;
}

/// Validate a POSIX symbol or library name does not contain embedded NUL bytes.
pub fn validateCString(name: []const u8): !void {
    if (std.mem.indexOfScalar(u8, name, 0) != null) {
        return DlopenError.NullCharacter;
    }
}

/// Low-level POSIX dynamic library handle wrapper (`dlopen2::raw::unix`).
pub struct UnixLibraryHandle {
    pub handle: (*anyopaque)?,
    pub flags: UnixOpenFlags,
    pub path_hint: ([]u8)?,

    pub static fn openWithFlags(allocator: std.mem.Allocator, path: []const u8, flags: UnixOpenFlags): !UnixLibraryHandle {
        try validateCString(path);
        const c_path = try unsafe { allocator.allocSentinel(u8, path.len, 0) };
        @memcpy(c_path[0..path.len], path);
        defer { unsafe { allocator.free(c_path); } }
        clearDlError();
        const h = unsafe { dlopen(c_path.ptr, flags.toBitmask()) };
        if (h == null) {
            return DlopenError.OpeningLibraryError;
        }
        const hint = try unsafe { allocator.dupe(u8, path) };
        return .{
            .handle = h,
            .flags = flags,
            .path_hint = hint,
        };
    }

    pub static fn openSelf(flags: UnixOpenFlags): !UnixLibraryHandle {
        clearDlError();
        const h = unsafe { dlopen(null, flags.toBitmask()) };
        if (h == null) {
            return DlopenError.OpeningLibraryError;
        }
        return .{
            .handle = h,
            .flags = flags,
            .path_hint = null,
        };
    }

    pub fn lookupRaw(allocator: std.mem.Allocator, symbol_name: []const u8): !((*anyopaque)?) {
        const h = _.handle orelse return DlopenError.LibraryAlreadyClosed;
        try validateCString(symbol_name);
        const c_sym = try unsafe { allocator.allocSentinel(u8, symbol_name.len, 0) };
        @memcpy(c_sym[0..symbol_name.len], symbol_name);
        defer { unsafe { allocator.free(c_sym); } }
        clearDlError();
        const sym = unsafe { dlsym(h, c_sym.ptr) };
        if (sym == null) {
            const err_ptr = unsafe { dlerror() };
            if (err_ptr != null) {
                return DlopenError.SymbolGettingError;
            }
        }
        return sym;
    }

    pub fn lookupNonNull(allocator: std.mem.Allocator, symbol_name: []const u8): !*anyopaque {
        const sym = try _.lookupRaw(allocator, symbol_name);
        return sym orelse DlopenError.NullSymbol;
    }

    pub fn isLoaded(): bool {
        return _.handle != null;
    }

    pub fn close(*_, allocator: std.mem.Allocator): !void {
        if (h := _.handle) {
            const rc = unsafe { dlclose(h) };
            _.handle = null;
            if (hint := _.path_hint) {
                unsafe { allocator.free(hint); }
                _.path_hint = null;
            }
            if (rc != 0) {
                return DlopenError.OpeningLibraryError;
            }
        } else {
            if (hint := _.path_hint) {
                unsafe { allocator.free(hint); }
                _.path_hint = null;
            }
        }
    }
}

/// Decoded POSIX `dladdr` address metadata.
pub struct UnixAddressInfo {
    pub object_path: []u8,
    pub base_addr: (*const anyopaque)?,
    pub symbol_name: ([]u8)?,
    pub symbol_addr: (*const anyopaque)?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.object_path); }
        if (sn := _.symbol_name) unsafe { allocator.free(sn); }
    }

    pub fn offsetFromBase(): usize {
        const base = _.base_addr orelse return 0;
        const sym = _.symbol_addr orelse return 0;
        const b_int = unsafe { @intFromPtr(base) };
        const s_int = unsafe { @intFromPtr(sym) };
        return if (s_int >= b_int) s_int - b_int else 0;
    }
}

/// Query POSIX `dladdr` for the shared object and nearest symbol containing `addr`.
pub fn obtainUnixAddressInfo(allocator: std.mem.Allocator, addr: *const anyopaque): !UnixAddressInfo {
    let info = DlInfo{
        .dli_fname = null,
        .dli_fbase = null,
        .dli_sname = null,
        .dli_saddr = null,
    };
    const rc = unsafe { dladdr(addr, &info) };
    if (rc == 0) {
        return DlopenError.AddrNotMatchingDll;
    }
    const fname_slice: []const u8 = if (f := info.dli_fname) std.mem.span(f) else "";
    const object_path = try unsafe { allocator.dupe(u8, fname_slice) };
    errdefer { unsafe { allocator.free(object_path); } }

    let sym_name_opt: ([]u8)? = null;
    if (sn := info.dli_sname) {
        sym_name_opt = try unsafe { allocator.dupe(u8, std.mem.span(sn)) };
    }

    return .{
        .object_path = object_path,
        .base_addr = info.dli_fbase,
        .symbol_name = sym_name_opt,
        .symbol_addr = info.dli_saddr,
    };
}

/// Build a diagnostic `ErrorDetail` for a POSIX loader failure.
pub fn makeUnixErrorDetail(allocator: std.mem.Allocator, kind: ErrorKind, fallback: []const u8): !ErrorDetail {
    const dl_msg = try lastDlErrorAlloc(allocator);
    if (msg := dl_msg) {
        defer { unsafe { allocator.free(msg); } }
        return ErrorDetail.init(allocator, kind, msg);
    }
    return ErrorDetail.init(allocator, kind, fallback);
}

/// Check whether a library path is an explicit filesystem path (contains '/').
pub fn isExplicitUnixPath(path: []const u8): bool {
    return std.mem.indexOfScalar(u8, path, '/') != null;
}

/// Build candidate soname variants for POSIX library search (e.g. `foo` -> `libfoo.so`, `libfoo.so.0`).
pub fn buildUnixCandidateNames(allocator: std.mem.Allocator, base_name: []const u8, major_version: u32?): ![][]u8 {
    let list: std.ArrayList([]u8) = .empty;
    errdefer {
        for (it of list.items) unsafe { allocator.free(it); }
        list.deinit(allocator);
    }

    if (isExplicitUnixPath(base_name)) {
        try list.append(allocator, try unsafe { allocator.dupe(u8, base_name) });
        return try list.toOwnedSlice(allocator);
    }

    const has_prefix = std.mem.startsWith(u8, base_name, "lib");
    const prefix: []const u8 = if (has_prefix) "" else "lib";

    if (ver := major_version) {
        const versioned = try std.fmt.allocPrint(allocator, "{s}{s}.so.{d}", .{ prefix, base_name, ver });
        try list.append(allocator, versioned);
    }
    const plain = try std.fmt.allocPrint(allocator, "{s}{s}.so", .{ prefix, base_name });
    try list.append(allocator, plain);
    if (!has_prefix) {
        try list.append(allocator, try unsafe { allocator.dupe(u8, base_name) });
    }
    return try list.toOwnedSlice(allocator);
}
