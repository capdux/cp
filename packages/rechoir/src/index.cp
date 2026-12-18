// Source: npm/rechoir@1.0.0 (https://github.com/gulpjs/rechoir, MIT) | Upstream LOC: 139 -> CP LOC: 141 (101.4%)
// Prepare a runtime environment to require files with different extensions.

const std = @import("std");
import { PosixPath } from "cap:path";

pub const RechoirError = error{ NoModuleLoader, UnableToLoad, OutOfMemory };
pub type RegisterFn = fn([]const u8): bool;
pub type ResolveFn = fn([]const u8, []const u8): ([]const u8)?;

pub struct LoaderConfig {
    module: []const u8,
    register_fn: RegisterFn? = null,
    pub static fn fromName(module_name: []const u8): LoaderConfig {
        return LoaderConfig{ module: module_name, register_fn: null };
    }
}

pub struct ExtensionMap { ext: []const u8, loaders: []const LoaderConfig }

pub struct Attempt {
    module_name: []const u8,
    resolved_path: ([]const u8)? = null,
    err_msg: ([]const u8)? = null,
}

pub enum PrepareStatus { AlreadyRegistered, Loaded, NotFound, AllFailed }

pub struct PrepareResult {
    status: PrepareStatus,
    used_extension: ([]const u8)? = null,
    attempts: std.ArrayListUnmanaged(Attempt) = .empty,
    err_msg: ([]const u8)? = null,
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.attempts.deinit(allocator); }
}

pub fn getLongExtension(basename: []const u8): ([]const u8)? {
    if (basename.len == 0 || basename[basename.len - 1] == '.') return null;
    const start_index: usize = if (basename[0] == '.') 1 else 0;
    const dot_rel = std.mem.indexOfScalarPos(u8, basename, start_index, '.') ?? return null;
    if (dot_rel <= start_index) return null;
    return basename[dot_rel..];
}

pub fn getPossibleExtensions(allocator: std.mem.Allocator, long_ext: []const u8): std.ArrayListUnmanaged([]const u8) ! {
    let arr: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer arr.deinit(allocator);
    try arr.append(allocator, long_ext);
    let start_index: usize = 1;
    while (start_index < long_ext.len) {
        const dot_idx = std.mem.indexOfScalarPos(u8, long_ext, start_index, '.') ?? break;
        try arr.append(allocator, long_ext[dot_idx..]);
        start_index = dot_idx + 1;
    }
    return arr;
}

pub fn extension(allocator: std.mem.Allocator, input: []const u8): (std.ArrayListUnmanaged([]const u8))? ! {
    const base = PosixPath.basename(input, null);
    const long_ext = getLongExtension(base) ?? return null;
    return try getPossibleExtensions(allocator, long_ext);
}

pub fn normalize(module_name: []const u8): LoaderConfig {
    return LoaderConfig.fromName(module_name);
}

pub fn registerLoader(cwd: []const u8, module_name: []const u8, resolver: ResolveFn, reg_fn: RegisterFn?): Attempt {
    const resolved = resolver(cwd, module_name) ?? {
        return Attempt{ module_name: module_name, resolved_path: null, err_msg: "Cannot find module" };
    };
    if (f := reg_fn) {
        if (!f(resolved)) {
            return Attempt{ module_name: module_name, resolved_path: null, err_msg: "Register hook failed" };
        }
    }
    return Attempt{ module_name: module_name, resolved_path: resolved, err_msg: null };
}

fn findLoaders(extensions: []const ExtensionMap, ext: []const u8): ([]const LoaderConfig)? {
    for (entry of extensions) {
        if (std.mem.eql(u8, entry.ext, ext)) return entry.loaders;
    }
    return null;
}

fn isRegistered(registered_exts: []const []const u8, ext: []const u8): bool {
    for (r of registered_exts) {
        if (std.mem.eql(u8, r, ext)) return true;
    }
    return false;
}

pub fn prepare(
    allocator: std.mem.Allocator,
    extensions: []const ExtensionMap,
    registered_exts: []const []const u8,
    filepath: []const u8,
    cwd: ([]const u8)?,
    resolver: ResolveFn,
    nothrow: bool,
): PrepareResult ! {
    let used_ext: ([]const u8)? = null;
    let config: ([]const LoaderConfig)? = null;
    if (exts_val := try extension(allocator, filepath)) {
        let exts = exts_val;
        defer exts.deinit(allocator);
        for (ext of exts.items) {
            used_ext = ext;
            if (found := findLoaders(extensions, ext)) { config = found; break; }
        }
    }
    if (uext := used_ext) {
        if (isRegistered(registered_exts, uext)) {
            return PrepareResult{ status: .AlreadyRegistered, used_extension: uext };
        }
    }
    const loaders = config ?? {
        if (nothrow) return PrepareResult{ status: .NotFound, used_extension: used_ext };
        return RechoirError.NoModuleLoader;
    };
    let path_buf: [4096]u8 = undefined;
    const path_parts: [1][]const u8 = [filepath];
    const effective_cwd = cwd ?? PosixPath.dirname(PosixPath.resolve(&path_parts, &path_buf));
    let attempts: std.ArrayListUnmanaged(Attempt) = .empty;
    errdefer attempts.deinit(allocator);
    let only_errors = true;
    for (opt of loaders) {
        const attempt = registerLoader(effective_cwd, opt.module, resolver, opt.register_fn);
        try attempts.append(allocator, attempt);
        if (attempt.err_msg == null) { only_errors = false; break; }
    }
    if (only_errors) {
        if (nothrow) {
            return PrepareResult{ status: .AllFailed, used_extension: used_ext, attempts: attempts, err_msg: "Unable to use specified module loaders" };
        }
        attempts.deinit(allocator);
        return RechoirError.UnableToLoad;
    }
    return PrepareResult{ status: .Loaded, used_extension: used_ext, attempts: attempts };
}
