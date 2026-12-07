// Type definitions for CP

import { isAbsolutePosix, resolvePosix } from "cap:path";
import { isAlpha } from "cap:ascii";
export fn isSeparator(str: &[]u8, idx: usize, is_win: bool): bool;
export fn removeTrailingSeparator(str: &[]u8, is_win: bool): &[]u8;
export fn normalizePath(alloc: std.mem.Allocator, input: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;
export fn unixify(alloc: std.mem.Allocator, filepath: &[]u8, strip_trailing: bool, is_win: bool): ![]u8;
export fn correctPath(alloc: std.mem.Allocator, filepath: &[]u8, is_win: bool): ![]u8;
export fn stripBom(content: &[]u8): &[]u8;
export enum EntryKind {
    file,
    directory,
    symlink
}

export class VolumeEntry {
    path: []u8,
    kind: EntryKind,
    content: []u8,
    target: []u8,
}

export class VirtualVolume {
    alloc: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(VolumeEntry),
    has_promises: bool,
    volume_id: u64,
    fn init(alloc: std.mem.Allocator, volume_id: u64): VirtualVolume;
    fn deinit(_: auto);
    fn findIndex(_: auto, p: &[]u8): usize?;
    fn mkdirSync(_: auto, p: &[]u8): !void;
    fn writeFileSync(_: auto, p: &[]u8, data: &[]u8): !void;
    fn symlinkSync(_: auto, target: &[]u8, link_path: &[]u8): !void;
    fn readFileSync(_: auto, p: &[]u8): !&[]u8;
    fn realpathSync(_: auto, p: &[]u8): !&[]u8;
    fn statKind(_: auto, p: &[]u8): i32;
    fn existsSync(_: auto, p: &[]u8): bool;
}

export class FsBinding {
    name: &[]u8,
    owner_id: u64,
}

export class FsTarget {
    alloc: std.mem.Allocator,
    bindings: std.ArrayListUnmanaged(FsBinding),
    promises_owner: u64,
    fn initDefault(alloc: std.mem.Allocator): !FsTarget;
    fn deinit(_: auto);
    fn ownerOf(_: auto, name: &[]u8): u64?;
    fn setOwner(_: auto, name: &[]u8, owner_id: u64);
}

export class FsPatchGuard {
    alloc: std.mem.Allocator,
    target: &mut FsTarget,
    backups: std.ArrayListUnmanaged(FsBinding),
    promises_backup: u64,
    active: bool,
    fn unpatch(_: auto);
    fn deinit(_: auto);
}

export fn patchFs(alloc: std.mem.Allocator, vol: &mut VirtualVolume, target: &mut FsTarget): !FsPatchGuard;
export class PathCacheEntry {
    key: []u8,
    resolved: []u8,
}

export class ModuleResolver {
    alloc: std.mem.Allocator,
    vol: &mut VirtualVolume,
    unixify_paths: bool,
    is_win: bool,
    preserve_symlinks: bool,
    path_cache: std.ArrayListUnmanaged(PathCacheEntry),
    fn init(alloc: std.mem.Allocator, vol: &mut VirtualVolume, unixify_paths: bool): ModuleResolver;
    fn deinit(_: auto);
    fn resolvePair(_: auto, base: &[]u8, rel: &[]u8): ![]u8;
    fn tryFile(_: auto, req_path: &[]u8, is_main: bool): !([]u8)?;
    fn tryExtensions(_: auto, base: &[]u8, is_main: bool): !([]u8)?;
    fn extractMainField(json_str: &[]u8): (&[]u8)?;
    fn tryPackage(_: auto, req_path: &[]u8, is_main: bool): !([]u8)?;
    fn findPath(_: auto, request: &[]u8, search_paths: &[]&[]u8, is_main: bool): !(&[]u8)?;
    fn loadSource(_: auto, filename: &[]u8): !&[]u8;
}

export fn patchRequire(alloc: std.mem.Allocator, vol: &mut VirtualVolume, unixify_paths: bool): ModuleResolver;
