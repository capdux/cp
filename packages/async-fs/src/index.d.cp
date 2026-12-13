// Type definitions for CP

export class FileType {
    mode_bits: u32,
    kind: FileKind,
    fn fromMode(mode_val: u32): FileType;
    fn fromDType(d_type: u8): FileType;
    fn isDir(): bool;
    fn isFile(): bool;
    fn isSymlink(): bool;
    fn isBlockDevice(): bool;
    fn isCharDevice(): bool;
    fn isFifo(): bool;
    fn isSocket(): bool;
    fn eql(other: FileType): bool;
}

export class Permissions {
    perm_mode: u32,
    fn fromMode(m: u32): Permissions;
    fn mode(): u32;
    fn setMode(_: auto, m: u32);
    fn readonly(): bool;
    fn setReadonly(_: auto, ro: bool);
    fn eql(other: Permissions): bool;
}

export class Metadata {
    raw: Stat,
    fn fromStat(st: Stat): Metadata;
    fn fileType(): FileType;
    fn isDir(): bool;
    fn isFile(): bool;
    fn isSymlink(): bool;
    fn len(): u64;
    fn permissions(): Permissions;
    fn modifiedSec(): i64;
    fn accessedSec(): i64;
    fn changedSec(): i64;
    fn dev(): u64;
    fn ino(): u64;
    fn mode(): u32;
    fn nlink(): u32;
    fn uid(): u32;
    fn gid(): u32;
    fn rdev(): u64;
    fn size(): u64;
    fn blksize(): u32;
    fn blocks(): u64;
}

export enum SeekWhence {
    Start,
    End,
    Current
}

export class SeekFrom {
    whence: SeekWhence,
    offset: i64,
    fn start(pos: u64): SeekFrom;
    fn end(off: i64): SeekFrom;
    fn current(off: i64): SeekFrom;
}

export class OpenOptions {
    opt_read: bool,
    opt_write: bool,
    opt_append: bool,
    opt_truncate: bool,
    opt_create: bool,
    opt_create_new: bool,
    opt_mode: u32,
    opt_custom_flags: i32,
    fn new(): OpenOptions;
    fn read(_: auto, val: bool): &mut OpenOptions;
    fn write(_: auto, val: bool): &mut OpenOptions;
    fn append(_: auto, val: bool): &mut OpenOptions;
    fn truncate(_: auto, val: bool): &mut OpenOptions;
    fn create(_: auto, val: bool): &mut OpenOptions;
    fn createNew(_: auto, val: bool): &mut OpenOptions;
    fn mode(_: auto, m: u32): &mut OpenOptions;
    fn customFlags(_: auto, flags: i32): &mut OpenOptions;
    fn creationMode(): u32;
    fn toPosixFlags(): !i32;
}

export class File {
    fd: FD,
    is_open: bool,
    fn fromFd(fd: FD): File;
    fn fromRawFd(raw: i32): File;
    fn open(path: &[]u8): !File;
    fn create(path: &[]u8): !File;
    fn openWithOptions(path: &[]u8, opts: OpenOptions): !File;
    fn asRawFd(): i32;
    fn intoRawFd(_: auto): i32;
    fn isOpen(): bool;
    fn read(buf: []u8): !usize;
    fn readExact(buf: []u8): !void;
    fn readToEnd(alloc: std.mem.Allocator): ![]u8;
    fn readToString(alloc: std.mem.Allocator): ![]u8;
    fn write(data: &[]u8): !usize;
    fn writeAll(data: &[]u8): !void;
    fn readAt(buf: []u8, offset: u64): !usize;
    fn writeAt(data: &[]u8, offset: u64): !usize;
    fn flush(): !void;
    fn seek(pos: SeekFrom): !u64;
    fn streamPosition(): !u64;
    fn rewind(): !void;
    fn syncAll(): !void;
    fn syncData(): !void;
    fn setLen(size: u64): !void;
    fn metadata(): !Metadata;
    fn setPermissions(perm: Permissions): !void;
    fn tryClone(): !File;
    fn close(_: auto);
}

export class DirBuilder {
    opt_recursive: bool,
    opt_mode: u32,
    fn new(): DirBuilder;
    fn recursive(_: auto, rec: bool): &mut DirBuilder;
    fn mode(_: auto, m: u32): &mut DirBuilder;
    fn isRecursive(): bool;
    fn creationMode(): u32;
    fn create(path: &[]u8): !void;
}

export class DirEntry {
    full_path: []u8,
    name_offset: usize,
    ino_val: u64,
    entry_type: FileType,
    fn path(): &[]u8;
    fn fileName(): &[]u8;
    fn ino(): u64;
    fn fileType(): FileType;
    fn metadata(): !Metadata;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ReadDir {
    fd: FD,
    is_open: bool,
    dir_path: []u8,
    buf: [8192]u8,
    buf_pos: usize,
    buf_len: usize,
    fn open(alloc: std.mem.Allocator, dir_path: &[]u8): !ReadDir;
    fn next(_: auto, alloc: std.mem.Allocator): !DirEntry?;
    fn collectAll(_: auto, alloc: std.mem.Allocator): ![]DirEntry;
    fn close(_: auto, alloc: std.mem.Allocator);
}

export fn readDir(alloc: std.mem.Allocator, path: &[]u8): !ReadDir;
export fn canonicalize(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn copy(src: &[]u8, dst: &[]u8): !u64;
export fn createDir(path: &[]u8): !void;
export fn createDirAll(path: &[]u8): !void;
export fn hardLink(src: &[]u8, dst: &[]u8): !void;
export fn metadata(path: &[]u8): !Metadata;
export fn symlinkMetadata(path: &[]u8): !Metadata;
export fn read(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn readToString(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn readLink(alloc: std.mem.Allocator, path: &[]u8): ![]u8;
export fn removeDir(path: &[]u8): !void;
export fn removeDirAll(path: &[]u8): !void;
export fn removeFile(path: &[]u8): !void;
export fn rename(src: &[]u8, dst: &[]u8): !void;
export fn setPermissions(path: &[]u8, perm: Permissions): !void;
export fn write(path: &[]u8, contents: &[]u8): !void;
export fn unixSymlink(src: &[]u8, dst: &[]u8): !void;
export fn exists(path: &[]u8): bool;
export fn copyDirAll(alloc: std.mem.Allocator, src_dir: &[]u8, dst_dir: &[]u8): !usize;
export fn walkDir(alloc: std.mem.Allocator, root_dir: &[]u8): ![][]u8;
export class BufReader {
    file: File,
    buf: []u8,
    pos: usize,
    filled: usize,
    fn init(alloc: std.mem.Allocator, file: File): !BufReader;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize, file: File): !BufReader;
    fn capacity(): usize;
    fn buffered(): &[]u8;
    fn fillBuf(_: auto): !&[]u8;
    fn consume(_: auto, amt: usize);
    fn read(_: auto, dst: []u8): !usize;
    fn readUntil(_: auto, alloc: std.mem.Allocator, delim: u8, out: &mut std.ArrayListUnmanaged(u8)): !usize;
    fn readLineAlloc(_: auto, alloc: std.mem.Allocator): !([]u8)?;
    fn seek(_: auto, pos: SeekFrom): !u64;
    fn intoInner(_: auto, alloc: std.mem.Allocator): File;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BufWriter {
    file: File,
    buf: []u8,
    len: usize,
    fn init(alloc: std.mem.Allocator, file: File): !BufWriter;
    fn withCapacity(alloc: std.mem.Allocator, cap: usize, file: File): !BufWriter;
    fn capacity(): usize;
    fn bufferedLen(): usize;
    fn flush(_: auto): !void;
    fn write(_: auto, data: &[]u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn intoInner(_: auto, alloc: std.mem.Allocator): !File;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn symlink(src: &[]u8, dst: &[]u8): !void;
export fn chown(path: &[]u8, uid: u32, gid: u32): !void;
export fn fchown(file: File, uid: u32, gid: u32): !void;
export fn lockShared(file: File): !void;
export fn lockExclusive(file: File): !void;
export fn tryLockExclusive(file: File): !void;
export fn unlockFile(file: File): !void;
export class DirBuilderExt {
    fn setMode(b: &mut DirBuilder, m: u32): &mut DirBuilder;
    fn getMode(b: DirBuilder): u32;
}

export class DirEntryExt {
    fn ino(entry: DirEntry): u64;
}

export class OpenOptionsExt {
    fn mode(opts: &mut OpenOptions, m: u32): &mut OpenOptions;
    fn customFlags(opts: &mut OpenOptions, flags: i32): &mut OpenOptions;
}

export class PermissionsExt {
    fn fromMode(m: u32): Permissions;
    fn mode(p: Permissions): u32;
    fn setMode(p: &mut Permissions, m: u32);
}

export class FileTypeExt {
    fn isBlockDevice(ft: FileType): bool;
    fn isCharDevice(ft: FileType): bool;
    fn isFifo(ft: FileType): bool;
    fn isSocket(ft: FileType): bool;
}

export class MetadataExt {
    fn dev(m: Metadata): u64;
    fn ino(m: Metadata): u64;
    fn mode(m: Metadata): u32;
    fn nlink(m: Metadata): u32;
    fn uid(m: Metadata): u32;
    fn gid(m: Metadata): u32;
    fn rdev(m: Metadata): u64;
    fn size(m: Metadata): u64;
    fn blksize(m: Metadata): u32;
    fn blocks(m: Metadata): u64;
}

export fn writeAtomic(alloc: std.mem.Allocator, dst_path: &[]u8, contents: &[]u8): !void;
export class TempDir {
    dir_path: []u8,
    cleaned: bool,
    fn create(alloc: std.mem.Allocator, prefix: &[]u8): !TempDir;
    fn createIn(alloc: std.mem.Allocator, base_dir: &[]u8, prefix: &[]u8): !TempDir;
    fn path(): &[]u8;
    fn childPath(alloc: std.mem.Allocator, rel: &[]u8): ![]u8;
    fn cleanup(_: auto, alloc: std.mem.Allocator);
}

export class TempFile {
    file_path: []u8,
    file: File,
    persisted: bool,
    fn create(alloc: std.mem.Allocator, prefix: &[]u8): !TempFile;
    fn createIn(alloc: std.mem.Allocator, base_dir: &[]u8, prefix: &[]u8): !TempFile;
    fn path(): &[]u8;
    fn persist(_: auto, dst_path: &[]u8): !void;
    fn cleanup(_: auto, alloc: std.mem.Allocator);
}

