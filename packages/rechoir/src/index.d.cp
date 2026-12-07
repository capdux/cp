// Type definitions for CP

import { Path } from "cap:path";
export class LoaderConfig {
    module: &[]u8,
    register_fn: RegisterFn?,
    fn fromName(module_name: &[]u8): LoaderConfig;
}

export class ExtensionMap {
    ext: &[]u8,
    loaders: &[]LoaderConfig,
}

export class Attempt {
    module_name: &[]u8,
    resolved_path: (&[]u8)?,
    err_msg: (&[]u8)?,
}

export enum PrepareStatus {
    AlreadyRegistered,
    Loaded,
    NotFound,
    AllFailed
}

export class PrepareResult {
    status: PrepareStatus,
    used_extension: (&[]u8)?,
    attempts: std.ArrayListUnmanaged(Attempt),
    err_msg: (&[]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn getLongExtension(basename: &[]u8): (&[]u8)?;
export fn getPossibleExtensions(allocator: std.mem.Allocator, long_ext: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn extension(allocator: std.mem.Allocator, input: &[]u8): !std.ArrayListUnmanaged([]const u8)?;
export fn normalize(module_name: &[]u8): LoaderConfig;
export fn registerLoader(cwd: &[]u8, module_name: &[]u8, resolver: ResolveFn, reg_fn: RegisterFn?): Attempt;
export fn findLoaders(extensions: &[]ExtensionMap, ext: &[]u8): (&[]LoaderConfig)?;
export fn isRegistered(registered_exts: &[]&[]u8, ext: &[]u8): bool;
export fn prepare(allocator: std.mem.Allocator, extensions: &[]ExtensionMap, registered_exts: &[]&[]u8, filepath: &[]u8, cwd: (&[]u8)?, resolver: ResolveFn, nothrow: bool): !PrepareResult;
