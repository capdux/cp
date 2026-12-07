// Type definitions for CP

import { endsWith, startsWith } from "cap:ascii";
export class BindingsOptions {
    bindings: &[]u8,
    module_root: (&[]u8)?,
    arrow: (&[]u8)?,
    compiled: (&[]u8)?,
    platform: &[]u8,
    arch: &[]u8,
    node_abi: &[]u8,
    node_pre_gyp: (&[]u8)?,
    version: &[]u8,
    path_only: bool,
    tries: (&[]&[]&[]u8)?,
    fn fromName(name: &[]u8): BindingsOptions;
}

export class BindingsResult {
    resolved_path: ([]u8)?,
    tries: [][]u8,
    arrow: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatError(alloc: std.mem.Allocator): []u8 ! BindingsError;
}

export fn getEnv(key: [*:0]&u8!): (&[]u8)?;
export fn pathExists(p: &[]u8): bool;
export fn join2(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): []u8 ! BindingsError;
export fn ensureNodeExtension(alloc: std.mem.Allocator, name: &[]u8): []u8 ! BindingsError;
export fn hexVal(ch: u8): u8?;
export fn decodeFileUri(alloc: std.mem.Allocator, uri: &[]u8): []u8 ! BindingsError;
export fn getFileName(alloc: std.mem.Allocator, stack_frames: &[]&[]u8, current_file: &[]u8, calling_file: (&[]u8)?): []u8 ! BindingsError;
export fn getRoot(alloc: std.mem.Allocator, file: &[]u8): []u8 ! BindingsError;
export fn substituteSegment(seg: &[]u8, module_root: &[]u8, bindings_name: &[]u8, compiled: &[]u8, version: &[]u8, platform: &[]u8, arch: &[]u8, node_pre_gyp: &[]u8): &[]u8;
export fn resolveBindings(alloc: std.mem.Allocator, opts: BindingsOptions): BindingsResult ! BindingsError;
export fn bindings(alloc: std.mem.Allocator, opts: BindingsOptions): []u8 ! BindingsError;
