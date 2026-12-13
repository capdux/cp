// Type definitions for CP

export { AmbientAuthority, ambientAuthority, ambientAuthorityKnownAtCompileTime, CapabilityRights, CapIoError, CapError, CapErrorKind, Duration, SystemTime, Instant, SystemTimeSpec, SystemClock, MonotonicClock, Ipv4Addr, Ipv6Addr, IpAddr, Ipv4Net, Ipv6Net, IpNet, SocketAddr, FileType, Permissions, Metadata, OpenOptions, DirOptions, DirBuilder, FollowSymlinks, SeekFrom, CapTempDir, CapTempFile, CopyOptions, NetProtocol } from "cap-primitives";
import { AmbientAuthority, CapFileHandle, CapIoError, Metadata, OpenOptions, Permissions, SeekFrom, mapZigFsError, openAmbient as primOpenAmbient } from "cap-primitives";
export class File {
    handle: CapFileHandle,
    fn fromHandle(handle: CapFileHandle): File;
    fn fromStdFile(file: std.fs.File): File;
    fn openAmbient(allocator: std.mem.Allocator, path: &[]u8, auth: AmbientAuthority): !File;
    fn createAmbient(allocator: std.mem.Allocator, path: &[]u8, auth: AmbientAuthority): !File;
    fn openAmbientWith(allocator: std.mem.Allocator, path: &[]u8, options: OpenOptions, auth: AmbientAuthority): !File;
    fn close(_: auto);
    fn rawFd(): std.posix.fd_t;
    fn innerHandle(): CapFileHandle;
    fn read(_: auto, buf: []u8): !usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn readToEnd(_: auto, allocator: std.mem.Allocator, max_bytes: usize): ![]u8;
    fn readToString(_: auto, allocator: std.mem.Allocator, max_bytes: usize): ![]u8;
    fn write(_: auto, data: &[]u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn readAt(buf: []u8, offset: u64): !usize;
    fn writeAt(data: &[]u8, offset: u64): !usize;
    fn seek(_: auto, pos: SeekFrom): !u64;
    fn streamPosition(): !u64;
    fn rewind(_: auto): !void;
    fn syncAll(_: auto): !void;
    fn syncData(_: auto): !void;
    fn setLen(_: auto, size: u64): !void;
    fn metadata(): !Metadata;
    fn tryClone(): !File;
    fn setPermissions(_: auto, perms: Permissions): !void;
    fn isReadWrite(): !struct { read: bool, write: bool };
    fn isSameFile(other: File): !bool;
}

import { CapDirHandle, DirEntry, FileType, Metadata, OpenOptions, ReadDir, metadata as primMetadata, open as primOpen, openDir as primOpenDir, readDir as primReadDir, symlinkMetadata as primSymlinkMetadata } from "cap-primitives";
import { File } from "./fs_file.cp";
export class CapDirEntry {
    allocator: std.mem.Allocator,
    parent_dir: CapDirHandle,
    parent_rel: &[]u8,
    inner: DirEntry,
    fn fileName(): &[]u8;
    fn fileType(): FileType;
    fn fullRelAlloc(allocator: std.mem.Allocator): ![]u8;
    fn open(): !File;
    fn openWith(options: OpenOptions): !File;
    fn openDirHandle(): !CapDirHandle;
    fn metadata(): !Metadata;
    fn followMetadata(): !Metadata;
}

export class CapReadDir {
    allocator: std.mem.Allocator,
    parent_dir: CapDirHandle,
    parent_rel: []u8,
    inner: ReadDir,
    fn init(allocator: std.mem.Allocator, parent_dir: CapDirHandle, rel_path: &[]u8): !CapReadDir;
    fn deinit(_: auto);
    fn next(_: auto): CapDirEntry?;
    fn len(): usize;
    fn remaining(): usize;
    fn reset(_: auto);
}

import { AmbientAuthority, CapDirHandle, CapIoError, CapabilityRights, DirBuilder, DirOptions, FollowSymlinks, Metadata, OpenOptions, Permissions, canonicalize as primCanonicalize, copy as primCopy, createDir as primCreateDir, createDirAll as primCreateDirAll, createDirWithBuilder as primCreateDirWithBuilder, exists as primExists, hardLink as primHardLink, isDir as primIsDir, isFile as primIsFile, isSymlink as primIsSymlink, metadata as primMetadata, open as primOpen, openAmbientDir as primOpenAmbientDir, openDir as primOpenDir, readLink as primReadLink, readLinkContents as primReadLinkContents, readToEnd as primReadToEnd, removeDir as primRemoveDir, removeDirAll as primRemoveDirAll, removeFile as primRemoveFile, rename as primRename, setPermissions as primSetPermissions, stat as primStat, symlink as primSymlink, symlinkContents as primSymlinkContents, symlinkMetadata as primSymlinkMetadata, tryExists as primTryExists, writeAll as primWriteAll } from "cap-primitives";
import { File } from "./fs_file.cp";
import { CapReadDir } from "./fs_dir_entry.cp";
export class Dir {
    allocator: std.mem.Allocator,
    handle: CapDirHandle,
    fn openAmbientDir(allocator: std.mem.Allocator, path: &[]u8, auth: AmbientAuthority): !Dir;
    fn fromHandle(allocator: std.mem.Allocator, handle: CapDirHandle): Dir;
    fn close(_: auto);
    fn rawFd(): std.posix.fd_t;
    fn innerHandle(): CapDirHandle;
    fn tryClone(): !Dir;
    fn tryCloneWithRights(allowed: CapabilityRights): !Dir;
    fn open(path: &[]u8): !File;
    fn openWith(path: &[]u8, options: OpenOptions): !File;
    fn create(path: &[]u8): !File;
    fn openDir(path: &[]u8): !Dir;
    fn createDir(path: &[]u8): !void;
    fn createDirAll(path: &[]u8): !void;
    fn createDirWith(path: &[]u8, builder: DirBuilder): !void;
    fn removeDir(path: &[]u8): !void;
    fn removeDirAll(path: &[]u8): !void;
    fn removeFile(path: &[]u8): !void;
    fn rename(old_path: &[]u8, to_dir: Dir, new_path: &[]u8): !void;
    fn hardLink(old_path: &[]u8, to_dir: Dir, new_path: &[]u8): !void;
    fn symlink(original: &[]u8, link_path: &[]u8): !void;
    fn symlinkContents(original: &[]u8, link_path: &[]u8): !void;
    fn readLink(path: &[]u8): ![]u8;
    fn readLinkContents(path: &[]u8): ![]u8;
    fn canonicalize(path: &[]u8): ![]u8;
    fn copy(src_path: &[]u8, to_dir: Dir, to_path: &[]u8): !u64;
    fn metadata(path: &[]u8): !Metadata;
    fn symlinkMetadata(path: &[]u8): !Metadata;
    fn dirMetadata(): !Metadata;
    fn setPermissions(path: &[]u8, perms: Permissions): !void;
    fn readDir(path: &[]u8): !CapReadDir;
    fn entries(): !CapReadDir;
    fn exists(path: &[]u8): bool;
    fn tryExists(path: &[]u8): !bool;
    fn isFile(path: &[]u8): bool;
    fn isDir(path: &[]u8): bool;
    fn isSymlink(path: &[]u8): bool;
    fn read(path: &[]u8): ![]u8;
    fn readToString(path: &[]u8): ![]u8;
    fn write(path: &[]u8, contents: &[]u8): !void;
    fn isRootDir(): !bool;
    fn isSameDir(other: Dir): !bool;
}

import { AtomicFileWriter, CapIoError, CapTempDir, CapTempFile, CopyOptions, CopyStats, DirSnapshot, FileType, OpenOptions, WalkEntry, collectTree, copyWithOptions, fnv1a64, freeWalkEntries, globMatch, hasExtensionIgnoreCase } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";
export class DiskUsageReport {
    total_bytes: u64,
    file_count: u64,
    dir_count: u64,
    symlink_count: u64,
    max_file_bytes: u64,
    max_depth: usize,
    fn totalEntries(): u64;
}

export class TreeCopyReport {
    dirs_created: u64,
    files_copied: u64,
    bytes_copied: u64,
    symlinks_skipped: u64,
}

export fn dirDiskUsage(allocator: std.mem.Allocator, dir: Dir, rel_root: &[]u8): !DiskUsageReport;
export fn copyDirTree(allocator: std.mem.Allocator, src_dir: Dir, src_root: &[]u8, dst_dir: Dir, dst_root: &[]u8, opts: CopyOptions): !TreeCopyReport;
export fn stripLeadingPrefix(full: &[]u8, prefix: &[]u8): &[]u8;
export fn joinRel(allocator: std.mem.Allocator, base: &[]u8, sub: &[]u8): ![]u8;
export fn findFilesByGlob(allocator: std.mem.Allocator, dir: Dir, rel_root: &[]u8, glob_pattern: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn findFilesByExt(allocator: std.mem.Allocator, dir: Dir, rel_root: &[]u8, ext: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn freeStringList(allocator: std.mem.Allocator, list: &mut std.ArrayListUnmanaged([]u8));
export fn atomicWriteFile(allocator: std.mem.Allocator, dir: Dir, target_path: &[]u8, contents: &[]u8): !void;
export fn readLinesAlloc(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn writeLines(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8, lines: &[]&[]u8): !void;
export fn createTempSubdir(allocator: std.mem.Allocator, dir: Dir, prefix: &[]u8): !CapTempDir;
export fn createTempFile(allocator: std.mem.Allocator, dir: Dir, prefix: &[]u8, suffix: &[]u8): !CapTempFile;
export fn fileDigest64(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8): !u64;
export fn ensureDir(dir: Dir, rel_path: &[]u8): !void;
export fn clearDirContents(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8): !usize;
export fn snapshotDir(allocator: std.mem.Allocator, dir: Dir, rel_root: &[]u8, hash_files: bool): !DirSnapshot;
import { CapIoError, SeekFrom, crc32Ieee, fnv1a64 } from "cap-primitives";
import { File } from "./fs_file.cp";
export class CapFileBufReader {
    allocator: std.mem.Allocator,
    file: File,
    buf: []u8,
    pos: usize,
    filled: usize,
    eof: bool,
    total_read: u64,
    fn init(allocator: std.mem.Allocator, file: File, capacity: usize): !CapFileBufReader;
    fn deinit(_: auto);
    fn bytesReadTotal(): u64;
    fn fillBuf(_: auto): !&[]u8;
    fn consume(_: auto, n: usize);
    fn read(_: auto, dst: []u8): !usize;
    fn readUntilAlloc(_: auto, allocator: std.mem.Allocator, delim: u8, max_len: usize): !([]u8)?;
    fn readLineAlloc(_: auto, allocator: std.mem.Allocator, max_len: usize): !([]u8)?;
}

export class CapFileBufWriter {
    allocator: std.mem.Allocator,
    file: File,
    buf: []u8,
    len: usize,
    total_written: u64,
    fn init(allocator: std.mem.Allocator, file: File, capacity: usize): !CapFileBufWriter;
    fn deinit(_: auto);
    fn bytesWrittenTotal(): u64;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn writeLine(_: auto, line: &[]u8): !void;
    fn flush(_: auto): !void;
}

export class BoundedFileReader {
    file: &mut File,
    remaining: u64,
    fn init(file: &mut File, limit: u64): BoundedFileReader;
    fn read(_: auto, buf: []u8): !usize;
    fn bytesRemaining(): u64;
}

export class FileChecksums {
    bytes: u64,
    fnv1a: u64,
    crc32: u32,
}

export fn computeFileChecksums(allocator: std.mem.Allocator, file: &mut File, max_bytes: usize): !FileChecksums;
export fn readFileRangeAlloc(allocator: std.mem.Allocator, file: File, offset: u64, length: usize): ![]u8;
export fn copyFileStream(allocator: std.mem.Allocator, src: &mut File, dst: &mut File, chunk_size: usize): !u64;
import { AmbientAuthority, CapIoError, CapabilityRights, DirBuilder, FileType, Metadata, OpenOptions, Permissions, validateUtf8Path } from "cap-primitives";
import { File } from "./fs_file.cp";
import { Dir } from "./fs_dir.cp";
import { CapDirEntry, CapReadDir } from "./fs_dir_entry.cp";
export class Utf8File {
    inner: File,
    fn fromFile(file: File): Utf8File;
    fn openAmbient(allocator: std.mem.Allocator, path: &[]u8, auth: AmbientAuthority): !Utf8File;
    fn createAmbient(allocator: std.mem.Allocator, path: &[]u8, auth: AmbientAuthority): !Utf8File;
    fn openAmbientWith(allocator: std.mem.Allocator, path: &[]u8, options: OpenOptions, auth: AmbientAuthority): !Utf8File;
    fn close(_: auto);
    fn intoStdCapFile(): File;
    fn read(_: auto, buf: []u8): !usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn readToEnd(_: auto, allocator: std.mem.Allocator, max_bytes: usize): ![]u8;
    fn readToString(_: auto, allocator: std.mem.Allocator, max_bytes: usize): ![]u8;
    fn write(_: auto, data: &[]u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn syncAll(_: auto): !void;
    fn syncData(_: auto): !void;
    fn setLen(_: auto, size: u64): !void;
    fn metadata(): !Metadata;
    fn setPermissions(_: auto, perms: Permissions): !void;
    fn tryClone(): !Utf8File;
}

export class Utf8DirEntry {
    inner: CapDirEntry,
    fn fileName(): !&[]u8;
    fn fileType(): FileType;
    fn open(): !Utf8File;
    fn openWith(options: OpenOptions): !Utf8File;
    fn metadata(): !Metadata;
}

export class Utf8ReadDir {
    inner: CapReadDir,
    fn deinit(_: auto);
    fn next(_: auto): Utf8DirEntry?;
    fn len(): usize;
    fn remaining(): usize;
}

export class Utf8Dir {
    inner: Dir,
    fn openAmbientDir(allocator: std.mem.Allocator, path: &[]u8, auth: AmbientAuthority): !Utf8Dir;
    fn fromDir(dir: Dir): Utf8Dir;
    fn close(_: auto);
    fn tryClone(): !Utf8Dir;
    fn tryCloneWithRights(allowed: CapabilityRights): !Utf8Dir;
    fn open(path: &[]u8): !Utf8File;
    fn openWith(path: &[]u8, options: OpenOptions): !Utf8File;
    fn create(path: &[]u8): !Utf8File;
    fn openDir(path: &[]u8): !Utf8Dir;
    fn createDir(path: &[]u8): !void;
    fn createDirAll(path: &[]u8): !void;
    fn createDirWith(path: &[]u8, builder: DirBuilder): !void;
    fn removeDir(path: &[]u8): !void;
    fn removeDirAll(path: &[]u8): !void;
    fn removeFile(path: &[]u8): !void;
    fn rename(old_path: &[]u8, to_dir: Utf8Dir, new_path: &[]u8): !void;
    fn hardLink(old_path: &[]u8, to_dir: Utf8Dir, new_path: &[]u8): !void;
    fn symlink(original: &[]u8, link_path: &[]u8): !void;
    fn readLink(path: &[]u8): ![]u8;
    fn canonicalize(path: &[]u8): ![]u8;
    fn copy(src_path: &[]u8, to_dir: Utf8Dir, to_path: &[]u8): !u64;
    fn metadata(path: &[]u8): !Metadata;
    fn symlinkMetadata(path: &[]u8): !Metadata;
    fn dirMetadata(): !Metadata;
    fn setPermissions(path: &[]u8, perms: Permissions): !void;
    fn readDir(path: &[]u8): !Utf8ReadDir;
    fn entries(): !Utf8ReadDir;
    fn exists(path: &[]u8): bool;
    fn tryExists(path: &[]u8): !bool;
    fn isFile(path: &[]u8): bool;
    fn isDir(path: &[]u8): bool;
    fn read(path: &[]u8): ![]u8;
    fn readToString(path: &[]u8): ![]u8;
    fn write(path: &[]u8, contents: &[]u8): !void;
}

import { AtomicFileWriter, CapIoError, CapTempDir, CapTempFile, CopyOptions, DirSnapshot, validateUtf8Path } from "cap-primitives";
import { Utf8Dir } from "./fs_utf8.cp";
import { DiskUsageReport, TreeCopyReport, atomicWriteFile, clearDirContents, copyDirTree, dirDiskUsage, ensureDir, fileDigest64, findFilesByExt, findFilesByGlob, readLinesAlloc, snapshotDir, writeLines } from "./fs_dir_ext.cp";
export fn utf8DirDiskUsage(allocator: std.mem.Allocator, dir: Utf8Dir, rel_root: &[]u8): !DiskUsageReport;
export fn utf8CopyDirTree(allocator: std.mem.Allocator, src_dir: Utf8Dir, src_root: &[]u8, dst_dir: Utf8Dir, dst_root: &[]u8, opts: CopyOptions): !TreeCopyReport;
export fn utf8FindFilesByGlob(allocator: std.mem.Allocator, dir: Utf8Dir, rel_root: &[]u8, pattern: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn utf8FindFilesByExt(allocator: std.mem.Allocator, dir: Utf8Dir, rel_root: &[]u8, ext: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn utf8AtomicWrite(allocator: std.mem.Allocator, dir: Utf8Dir, target_path: &[]u8, contents: &[]u8): !void;
export fn utf8ReadLines(allocator: std.mem.Allocator, dir: Utf8Dir, rel_path: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn utf8WriteLines(allocator: std.mem.Allocator, dir: Utf8Dir, rel_path: &[]u8, lines: &[]&[]u8): !void;
export fn utf8FileDigest64(allocator: std.mem.Allocator, dir: Utf8Dir, rel_path: &[]u8): !u64;
export fn utf8EnsureDir(dir: Utf8Dir, rel_path: &[]u8): !void;
export fn utf8ClearDirContents(allocator: std.mem.Allocator, dir: Utf8Dir, rel_path: &[]u8): !usize;
export fn utf8SnapshotDir(allocator: std.mem.Allocator, dir: Utf8Dir, rel_root: &[]u8, hash_files: bool): !DirSnapshot;
export fn utf8CreateTempDir(allocator: std.mem.Allocator, dir: Utf8Dir, prefix: &[]u8): !CapTempDir;
export fn utf8CreateTempFile(allocator: std.mem.Allocator, dir: Utf8Dir, prefix: &[]u8, suffix: &[]u8): !CapTempFile;
import { CapIoError, CopyOptions, DirDiff, DirDiffKind, DirSnapshot, computeDirDiff, copyWithOptions } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
export class SyncAction {
    rel_path: []u8,
    kind: SyncActionKind,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn relPath(): &[]u8;
}

export class SyncOptions {
    delete_extraneous: bool,
    preserve_permissions: bool,
    dry_run: bool,
    fn mirror(): SyncOptions;
    fn additive(): SyncOptions;
}

export class SyncPlan {
    allocator: std.mem.Allocator,
    actions: std.ArrayListUnmanaged(SyncAction),
    fn init(allocator: std.mem.Allocator): SyncPlan;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn countByKind(kind: SyncActionKind): usize;
}

export class SyncReport {
    dirs_created: u64,
    files_copied: u64,
    files_updated: u64,
    entries_deleted: u64,
    bytes_transferred: u64,
}

export fn planDirSync(allocator: std.mem.Allocator, src_dir: Dir, dst_dir: Dir, opts: SyncOptions): !SyncPlan;
export fn executeDirSync(allocator: std.mem.Allocator, src_dir: Dir, dst_dir: Dir, plan: &SyncPlan, opts: SyncOptions): !SyncReport;
import { CapIoError, fnv1a64 } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { atomicWriteFile, freeStringList } from "./fs_dir_ext.cp";
export fn validateKvKey(key: &[]u8): !void;
export class KvStoreStats {
    puts: u64,
    gets: u64,
    deletes: u64,
    misses: u64,
}

export class DirKvStore {
    allocator: std.mem.Allocator,
    dir: Dir,
    suffix: &[]u8,
    stats: KvStoreStats,
    fn init(allocator: std.mem.Allocator, dir: Dir): DirKvStore;
    fn keyToFileNameAlloc(key: &[]u8): ![]u8;
    fn put(_: auto, key: &[]u8, value: &[]u8): !void;
    fn getAlloc(_: auto, allocator: std.mem.Allocator, key: &[]u8): !([]u8)?;
    fn contains(key: &[]u8): bool;
    fn delete(_: auto, key: &[]u8): !bool;
    fn listKeysAlloc(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]u8);
    fn keyDigest64(_: auto, key: &[]u8): !u64?;
    fn getStats(): KvStoreStats;
}

import { CapIoError, OpenOptions } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";
export class RollingLogConfig {
    base_name: &[]u8,
    max_file_bytes: u64,
    max_backups: u32,
    fn init(base_name: &[]u8, max_file_bytes: u64, max_backups: u32): RollingLogConfig;
}

export class RollingLogWriter {
    allocator: std.mem.Allocator,
    dir: Dir,
    config: RollingLogConfig,
    current_size: u64,
    rotations: u64,
    lines_written: u64,
    fn init(allocator: std.mem.Allocator, dir: Dir, config: RollingLogConfig): !RollingLogWriter;
    fn currentBytes(): u64;
    fn rotationCount(): u64;
    fn lineCount(): u64;
    fn rotate(_: auto): !void;
    fn appendBytes(_: auto, data: &[]u8): !void;
    fn writeLine(_: auto, line: &[]u8): !void;
}

import { CapIoError, DirSnapshot, crc32Ieee, fnv1a64 } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
export class ManifestEntry {
    rel_path: []u8,
    size: u64,
    fnv1a: u64,
    crc32: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ManifestVerifyReport {
    verified_ok: u64,
    missing_files: u64,
    size_mismatches: u64,
    hash_mismatches: u64,
    fn isClean(): bool;
}

export class DirManifest {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ManifestEntry),
    fn init(allocator: std.mem.Allocator): DirManifest;
    fn deinit(_: auto);
    fn len(): usize;
    fn buildFromDir(allocator: std.mem.Allocator, dir: Dir, rel_root: &[]u8): !DirManifest;
    fn serializeAlloc(allocator: std.mem.Allocator): ![]u8;
    fn parse(allocator: std.mem.Allocator, text: &[]u8): !DirManifest;
    fn verifyAgainst(allocator: std.mem.Allocator, dir: Dir): !ManifestVerifyReport;
}

import { CapIoError, OpenOptions, SystemTime } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";
export class LockOwnerInfo {
    owner_tag: []u8,
    acquired_at_secs: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DirLockFile {
    allocator: std.mem.Allocator,
    dir: Dir,
    rel_path: []u8,
    held: bool,
    fn tryAcquire(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8, owner_tag: &[]u8, now: SystemTime): !DirLockFile;
    fn inspectOwner(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8): !LockOwnerInfo;
    fn isStale(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8, now: SystemTime, max_age_secs: i64): !bool;
    fn isHeld(): bool;
    fn path(): &[]u8;
    fn release(_: auto): !void;
    fn deinit(_: auto);
}

export class DirLeaseRegistry {
    allocator: std.mem.Allocator,
    active_paths: std.ArrayListUnmanaged([]u8),
    fn init(allocator: std.mem.Allocator): DirLeaseRegistry;
    fn deinit(_: auto);
    fn register(_: auto, rel_path: &[]u8): !void;
    fn contains(rel_path: &[]u8): bool;
    fn unregister(_: auto, rel_path: &[]u8): bool;
    fn activeCount(): usize;
}

import { CapIoError } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { atomicWriteFile } from "./fs_dir_ext.cp";
export class ConfigEntry {
    section: []u8,
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class CapConfigDoc {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ConfigEntry),
    fn init(allocator: std.mem.Allocator): CapConfigDoc;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn parse(allocator: std.mem.Allocator, text: &[]u8): !CapConfigDoc;
    fn loadFromDir(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8): !CapConfigDoc;
    fn set(_: auto, section: &[]u8, key: &[]u8, value: &[]u8): !void;
    fn get(section: &[]u8, key: &[]u8): (&[]u8)?;
    fn getInt(section: &[]u8, key: &[]u8): i64?;
    fn getBool(section: &[]u8, key: &[]u8): bool?;
    fn remove(_: auto, section: &[]u8, key: &[]u8): bool;
    fn serializeAlloc(allocator: std.mem.Allocator): ![]u8;
    fn saveToDir(allocator: std.mem.Allocator, dir: Dir, rel_path: &[]u8): !void;
    fn countInSection(section: &[]u8): usize;
    fn hasKey(section: &[]u8, key: &[]u8): bool;
    fn mergeFrom(_: auto, other: &CapConfigDoc): !void;
    fn clear(_: auto);
    fn getOrDefault(section: &[]u8, key: &[]u8, default_val: &[]u8): &[]u8;
    fn getIntOrDefault(section: &[]u8, key: &[]u8, default_val: i64): i64;
    fn getBoolOrDefault(section: &[]u8, key: &[]u8, default_val: bool): bool;
}

import { CapIoError, Duration, IpAddr, Ipv4Addr, Ipv6Addr, SocketAddr, mapZigFsError } from "cap-primitives";
export fn toZigNetAddr(addr: SocketAddr): std.net.Address;
export fn fromZigNetAddr(addr: std.net.Address): SocketAddr;
export class TcpStream {
    fd: std.posix.socket_t,
    owned: bool,
    nodelay_cached: bool,
    nonblocking_cached: bool,
    fn fromSocketFd(fd: std.posix.socket_t): TcpStream;
    fn connectAuthorized(addr: SocketAddr): !TcpStream;
    fn close(_: auto);
    fn rawFd(): std.posix.socket_t;
    fn read(_: auto, buf: []u8): !usize;
    fn readExact(_: auto, buf: []u8): !void;
    fn write(_: auto, data: &[]u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn peek(buf: []u8): !usize;
    fn shutdown(_: auto, how: Shutdown): !void;
    fn localAddr(): !SocketAddr;
    fn peerAddr(): !SocketAddr;
    fn setNodelay(_: auto, enable: bool): !void;
    fn nodelay(): bool;
    fn setNonblocking(_: auto, nonblocking: bool): !void;
    fn tryClone(): !TcpStream;
}

export class AcceptedTcp {
    stream: TcpStream,
    peer: SocketAddr,
}

export class TcpListener {
    fd: std.posix.socket_t,
    owned: bool,
    nonblocking_cached: bool,
    fn bindAuthorized(addr: SocketAddr, backlog: u31): !TcpListener;
    fn close(_: auto);
    fn rawFd(): std.posix.socket_t;
    fn localAddr(): !SocketAddr;
    fn accept(_: auto): !AcceptedTcp;
    fn incoming(_: auto): Incoming;
    fn setNonblocking(_: auto, nonblocking: bool): !void;
    fn tryClone(): !TcpListener;
}

export class Incoming {
    listener: &mut TcpListener,
    fn next(_: auto): !AcceptedTcp;
}

import { CapIoError, SocketAddr, mapZigFsError } from "cap-primitives";
import { fromZigNetAddr, toZigNetAddr } from "./net_tcp.cp";
export class UdpRecvResult {
    bytes_read: usize,
    peer: SocketAddr,
}

export class UdpSocket {
    fd: std.posix.socket_t,
    owned: bool,
    connected: bool,
    nonblocking_cached: bool,
    broadcast_cached: bool,
    fn bindAuthorized(addr: SocketAddr): !UdpSocket;
    fn connectAuthorized(addr: SocketAddr): !UdpSocket;
    fn close(_: auto);
    fn rawFd(): std.posix.socket_t;
    fn localAddr(): !SocketAddr;
    fn peerAddr(): !SocketAddr;
    fn send(_: auto, data: &[]u8): !usize;
    fn sendToAuthorized(_: auto, data: &[]u8, dest: SocketAddr): !usize;
    fn recv(_: auto, buf: []u8): !usize;
    fn recvFrom(_: auto, buf: []u8): !UdpRecvResult;
    fn peek(buf: []u8): !usize;
    fn peekFrom(buf: []u8): !UdpRecvResult;
    fn setBroadcast(_: auto, enable: bool): !void;
    fn broadcast(): bool;
    fn setNonblocking(_: auto, nonblocking: bool): !void;
    fn tryClone(): !UdpSocket;
}

import { AmbientAuthority, CapIoError, IpNet, Ipv4Addr, Ipv4Net, Pool, SocketAddr, parseSocketAddrV4 } from "cap-primitives";
import { TcpListener, TcpStream } from "./net_tcp.cp";
import { UdpSocket } from "./net_udp.cp";
export class CapPool {
    inner: Pool,
    fn init(allocator: std.mem.Allocator): CapPool;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !CapPool;
    fn grantCount(): usize;
    fn isEmpty(): bool;
    fn insertSocketAddr(_: auto, addr: SocketAddr, auth: AmbientAuthority): !void;
    fn insertSocketV4(_: auto, text: &[]u8, auth: AmbientAuthority): !void;
    fn insertIpNet(_: auto, net: IpNet, port: u16, auth: AmbientAuthority): !void;
    fn insertIpNetPortAny(_: auto, net: IpNet, auth: AmbientAuthority): !void;
    fn insertIpNetPortRange(_: auto, net: IpNet, start_port: u16, end_port: u16?, auth: AmbientAuthority): !void;
    fn allows(addr: SocketAddr): bool;
    fn checkAddr(addr: SocketAddr): !void;
    fn bindTcpListener(addr: SocketAddr): !TcpListener;
    fn connectTcpStream(addr: SocketAddr): !TcpStream;
    fn bindUdpSocket(addr: SocketAddr): !UdpSocket;
    fn connectUdpSocket(addr: SocketAddr): !UdpSocket;
    fn sendToUdpSocket(sock: &mut UdpSocket, data: &[]u8, dest: SocketAddr): !usize;
}

import { CapIoError, Duration, Ipv4Addr, SocketAddr } from "cap-primitives";
import { CapPool } from "./net_pool.cp";
import { TcpListener, TcpStream } from "./net_tcp.cp";
import { UdpSocket } from "./net_udp.cp";
export class SocketConfig {
    nodelay: bool,
    nonblocking: bool,
    reuse_addr: bool,
    backlog: u31,
    ttl: u32,
    read_timeout: Duration?,
    write_timeout: Duration?,
    fn defaultConfig(): SocketConfig;
    fn lowLatency(): SocketConfig;
}

export class TcpBinder {
    addr: SocketAddr,
    backlog: u31,
    fn fromPool(pool: &CapPool, addr: SocketAddr, backlog: u31): !TcpBinder;
    fn targetAddr(): SocketAddr;
    fn bind(): !TcpListener;
}

export class TcpConnecter {
    addr: SocketAddr,
    nodelay: bool,
    fn fromPool(pool: &CapPool, addr: SocketAddr): !TcpConnecter;
    fn setNodelay(_: auto, v: bool);
    fn targetAddr(): SocketAddr;
    fn connect(): !TcpStream;
}

export class UdpBinder {
    addr: SocketAddr,
    broadcast: bool,
    fn fromPool(pool: &CapPool, addr: SocketAddr): !UdpBinder;
    fn setBroadcast(_: auto, v: bool);
    fn bind(): !UdpSocket;
}

export class UdpConnecter {
    addr: SocketAddr,
    fn fromPool(pool: &CapPool, addr: SocketAddr): !UdpConnecter;
    fn connect(): !UdpSocket;
}

export class FramedTcpChannel {
    stream: TcpStream,
    max_frame_size: usize,
    frames_sent: u64,
    frames_received: u64,
    fn init(stream: TcpStream, max_frame_size: usize): FramedTcpChannel;
    fn close(_: auto);
    fn sendFrame(_: auto, payload: &[]u8): !void;
    fn recvFrameAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

export class MulticastV4Group {
    multiaddr: Ipv4Addr,
    iface_addr: Ipv4Addr,
    fn init(multiaddr: Ipv4Addr, iface_addr: Ipv4Addr): !MulticastV4Group;
    fn isLocalInterface(): bool;
}

import { CapIoError, SocketAddr } from "cap-primitives";
import { TcpStream } from "./net_tcp.cp";
import { UdpRecvResult, UdpSocket } from "./net_udp.cp";
export class NetMetrics {
    bytes_sent: u64,
    bytes_received: u64,
    packets_sent: u64,
    packets_received: u64,
    errors: u64,
    fn recordSend(_: auto, bytes: usize);
    fn recordRecv(_: auto, bytes: usize);
    fn recordError(_: auto);
    fn reset(_: auto);
}

export class TcpLineReader {
    allocator: std.mem.Allocator,
    stream: &mut TcpStream,
    buf: []u8,
    pos: usize,
    filled: usize,
    eof: bool,
    metrics: NetMetrics,
    fn init(allocator: std.mem.Allocator, stream: &mut TcpStream, capacity: usize): !TcpLineReader;
    fn deinit(_: auto);
    fn fillBuf(_: auto): !&[]u8;
    fn consume(_: auto, n: usize);
    fn readLineAlloc(_: auto, allocator: std.mem.Allocator, max_len: usize): !([]u8)?;
}

export class TcpBufWriter {
    allocator: std.mem.Allocator,
    stream: &mut TcpStream,
    buf: []u8,
    len: usize,
    metrics: NetMetrics,
    fn init(allocator: std.mem.Allocator, stream: &mut TcpStream, capacity: usize): !TcpBufWriter;
    fn deinit(_: auto);
    fn writeAll(_: auto, data: &[]u8): !void;
    fn writeLine(_: auto, line: &[]u8): !void;
    fn flush(_: auto): !void;
}

export class UdpPacket {
    payload: []u8,
    peer: SocketAddr,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn recvUdpPacketAlloc(allocator: std.mem.Allocator, sock: &mut UdpSocket, max_size: usize): !UdpPacket;
import { AmbientAuthority, CapIoError, IpNet, Ipv4Net, NetProtocol, SocketAddr } from "cap-primitives";
import { CapPool } from "./net_pool.cp";
export class NetPolicyRule {
    priority: u16,
    action: PolicyAction,
    net: IpNet,
    port_start: u16,
    port_end: u16,
    protocol: NetProtocol,
    fn matches(addr: SocketAddr, proto: NetProtocol): bool;
}

export class PolicyDecision {
    allowed: bool,
    matched_rule_index: usize?,
    matched_priority: u16,
}

export class NetPolicyRouter {
    allocator: std.mem.Allocator,
    rules: std.ArrayListUnmanaged(NetPolicyRule),
    default_action: PolicyAction,
    fn init(allocator: std.mem.Allocator): NetPolicyRouter;
    fn deinit(_: auto);
    fn ruleCount(): usize;
    fn addRule(_: auto, rule: NetPolicyRule): !void;
    fn allowCidrV4(_: auto, priority: u16, cidr: &[]u8, port_start: u16, port_end: u16, proto: NetProtocol): !void;
    fn denyCidrV4(_: auto, priority: u16, cidr: &[]u8, port_start: u16, port_end: u16, proto: NetProtocol): !void;
    fn evaluate(addr: SocketAddr, proto: NetProtocol): PolicyDecision;
    fn check(addr: SocketAddr, proto: NetProtocol): !void;
    fn toCapPool(allocator: std.mem.Allocator, auth: AmbientAuthority): !CapPool;
}

import { CapIoError, mapZigFsError, resolvePathBeneathDir } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { Shutdown } from "./net_tcp.cp";
export class UnixSocketAddr {
    allocator: std.mem.Allocator,
    path: ([]u8)?,
    fn unnamed(allocator: std.mem.Allocator): UnixSocketAddr;
    fn fromPath(allocator: std.mem.Allocator, p: &[]u8): !UnixSocketAddr;
    fn deinit(_: auto);
    fn isUnnamed(): bool;
    fn asPathname(): (&[]u8)?;
}

export class UnixStreamPair {
    a: UnixStream,
    b: UnixStream,
}

export class UnixDatagramPair {
    a: UnixDatagram,
    b: UnixDatagram,
}

export class UnixStream {
    fd: std.posix.socket_t,
    owned: bool,
    fn fromSocketFd(fd: std.posix.socket_t): UnixStream;
    fn pair(): !UnixStreamPair;
    fn close(_: auto);
    fn rawFd(): std.posix.socket_t;
    fn read(_: auto, buf: []u8): !usize;
    fn write(_: auto, data: &[]u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn shutdown(_: auto, how: Shutdown): !void;
    fn tryClone(): !UnixStream;
}

export class UnixDatagram {
    fd: std.posix.socket_t,
    owned: bool,
    fn unbound(): !UnixDatagram;
    fn pair(): !UnixDatagramPair;
    fn close(_: auto);
    fn rawFd(): std.posix.socket_t;
    fn send(_: auto, data: &[]u8): !usize;
    fn recv(_: auto, buf: []u8): !usize;
    fn shutdown(_: auto, how: Shutdown): !void;
    fn tryClone(): !UnixDatagram;
}

export class UnixListener {
    fd: std.posix.socket_t,
    owned: bool,
    fn bindInDir(allocator: std.mem.Allocator, dir: Dir, dir_abs_path: &[]u8, rel_socket_path: &[]u8): !UnixListener;
    fn connectInDir(allocator: std.mem.Allocator, dir: Dir, dir_abs_path: &[]u8, rel_socket_path: &[]u8): !UnixStream;
    fn close(_: auto);
    fn accept(_: auto): !UnixStream;
}

import { CapIoError } from "cap-primitives";
import { UnixListener, UnixStream } from "./os_unix_net.cp";
export class UnixIncoming {
    listener: &mut UnixListener,
    fn init(listener: &mut UnixListener): UnixIncoming;
    fn next(_: auto): !UnixStream;
}

export class UnixPeerCred {
    pid: i32,
    uid: u32,
    gid: u32,
    fn init(pid: i32, uid: u32, gid: u32): UnixPeerCred;
    fn isRoot(): bool;
    fn eql(other: UnixPeerCred): bool;
}

export class UnixFramedChannel {
    stream: UnixStream,
    max_frame_size: usize,
    frames_sent: u64,
    frames_received: u64,
    fn init(stream: UnixStream, max_frame_size: usize): UnixFramedChannel;
    fn close(_: auto);
    fn sendFrame(_: auto, payload: &[]u8): !void;
    fn readExact(_: auto, buf: []u8): !void;
    fn recvFrameAlloc(_: auto, allocator: std.mem.Allocator): ![]u8;
}

import { AmbientAuthority, CapIoError, CapabilityRights, MonotonicClock, SandboxQuota, SystemClock, validateUtf8Path } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";
import { CapPool } from "./net_pool.cp";
export class PreopenMount {
    guest_path: []u8,
    dir: Dir,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SandboxEnvVar {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class ResolvedMount {
    dir: Dir,
    rel_path: &[]u8,
}

export class SandboxEnv {
    allocator: std.mem.Allocator,
    mounts: std.ArrayListUnmanaged(PreopenMount),
    env_vars: std.ArrayListUnmanaged(SandboxEnvVar),
    net_pool: CapPool,
    sys_clock: SystemClock?,
    mono_clock: MonotonicClock?,
    quota: SandboxQuota,
    fn init(allocator: std.mem.Allocator): SandboxEnv;
    fn deinit(_: auto);
    fn addPreopenDir(_: auto, guest_path: &[]u8, dir: Dir): !void;
    fn mountAmbientDir(_: auto, guest_path: &[]u8, host_path: &[]u8, rights: CapabilityRights, auth: AmbientAuthority): !void;
    fn mountCount(): usize;
    fn resolveGuestPath(guest_path: &[]u8): !ResolvedMount;
    fn openFile(guest_path: &[]u8): !File;
    fn writeFile(guest_path: &[]u8, data: &[]u8): !void;
    fn readFile(guest_path: &[]u8): ![]u8;
    fn setEnv(_: auto, key: &[]u8, value: &[]u8): !void;
    fn getEnv(key: &[]u8): (&[]u8)?;
    fn removeEnv(_: auto, key: &[]u8): bool;
    fn grantClocks(_: auto, auth: AmbientAuthority);
    fn systemClock(): !SystemClock;
    fn monotonicClock(): !MonotonicClock;
    fn netPoolMut(_: auto): &mut CapPool;
    fn setQuota(_: auto, quota: SandboxQuota);
}

import { AmbientAuthority, Duration, Instant, MonotonicClock, SystemClock, SystemTime, SystemTimeSpec } from "cap-primitives";
export class Stopwatch {
    clock: MonotonicClock,
    started_at: Instant,
    fn start(clock: MonotonicClock): Stopwatch;
    fn elapsed(): Duration;
    fn reset(_: auto): Duration;
}

export fn newSystemClock(auth: AmbientAuthority): SystemClock;
export fn newMonotonicClock(auth: AmbientAuthority): MonotonicClock;
