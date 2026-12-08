// Type definitions for CP

import {  } from "../../core-detect/src/index.cp";
export class TargetTriple {
    arch: HostArch,
    os: HostOs,
    fn host(): TargetTriple;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

export class FlagEntry {
    name: &[]u8,
    value: &[]u8,
}

export class IsaBuilder {
    allocator: std.mem.Allocator,
    triple: TargetTriple,
    flags: std.ArrayListUnmanaged(FlagEntry),
    fn init(allocator: std.mem.Allocator, triple: TargetTriple): IsaBuilder;
    fn deinit(_: auto);
    fn enable(_: auto, flag_name: &[]u8): !void;
    fn set(_: auto, flag_name: &[]u8, value: &[]u8): !void;
    fn get(flag_name: &[]u8): (&[]u8)?;
    fn isEnabled(flag_name: &[]u8): bool;
    fn flagCount(): usize;
    fn finish(): TargetIsa;
}

export class TargetIsa {
    triple: TargetTriple,
    enabled_flag_count: usize,
    fn name(): &[]u8;
    fn pointerBytes(): u8;
}

export fn builder(allocator: std.mem.Allocator): !IsaBuilder;
export fn builderWithOptions(allocator: std.mem.Allocator, infer_flags: bool): !IsaBuilder;
export fn inferNativeFlags(isa_builder: &mut IsaBuilder): !void;
export fn parseRiscvIsaString(isa_str: &[]u8, isa_builder: &mut IsaBuilder): !void;
export fn isKnownRiscvExtension(ext: &[]u8): bool;
export fn isKnownX86Flag(flag_name: &[]u8): bool;
