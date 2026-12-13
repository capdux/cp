// Type definitions for CP

export class FsConstants {
    f_ok: u32,
    r_ok: u32,
    w_ok: u32,
    x_ok: u32,
    o_rdonly: u32,
    o_wronly: u32,
    o_rdwr: u32,
    o_creat: u32,
    o_excl: u32,
    o_noctty: u32,
    o_trunc: u32,
    o_append: u32,
    o_directory: u32,
    o_noatime: u32,
    o_nofollow: u32,
    o_sync: u32,
    o_symlink: u32,
    o_direct: u32,
    o_nonblock: u32,
    s_ifmt: u32,
    s_ifreg: u32,
    s_ifdir: u32,
    s_ifchr: u32,
    s_ifblk: u32,
    s_ififo: u32,
    s_iflnk: u32,
    s_ifsock: u32,
    s_irwxu: u32,
    s_irusr: u32,
    s_iwusr: u32,
    s_ixusr: u32,
    s_irwxg: u32,
    s_irgrp: u32,
    s_iwgrp: u32,
    s_ixgrp: u32,
    s_irwxo: u32,
    s_iroth: u32,
    s_iwoth: u32,
    s_ixoth: u32,
    copyfile_excl: u32,
    copyfile_ficlone: u32,
    copyfile_ficlone_force: u32,
    uv_fs_symlink_dir: u32,
    uv_fs_symlink_junction: u32,
}

export enum Encoding {
    Utf8,
    Ascii,
    Latin1,
    Hex,
    Base64,
    Base64Url,
    Utf16le,
    Buffer
}

export fn flagsToNumber(flag: &[]u8): u32?;
export fn flagsCanRead(flags: u32): bool;
export fn flagsCanWrite(flags: u32): bool;
export fn flagsHasCreate(flags: u32): bool;
export fn flagsHasExcl(flags: u32): bool;
export fn flagsHasTrunc(flags: u32): bool;
export fn flagsHasAppend(flags: u32): bool;
export fn flagsHasDirectory(flags: u32): bool;
export fn flagsHasNoFollow(flags: u32): bool;
export fn modeFileType(mode: u32): u32;
export fn modePermissions(mode: u32): u32;
export fn modeIsReg(mode: u32): bool;
export fn modeIsDir(mode: u32): bool;
export fn modeIsLnk(mode: u32): bool;
export fn modeIsChr(mode: u32): bool;
export fn modeIsBlk(mode: u32): bool;
export fn modeIsFifo(mode: u32): bool;
export fn modeIsSock(mode: u32): bool;
export enum ErrorCode {
    EPERM,
    ENOENT,
    EIO,
    EBADF,
    EAGAIN,
    EACCES,
    EBUSY,
    EEXIST,
    EXDEV,
    ENOTDIR,
    EISDIR,
    EINVAL,
    ENFILE,
    EMFILE,
    ETXTBSY,
    EFBIG,
    ENOSPC,
    ESPIPE,
    EROFS,
    EMLINK,
    ERANGE,
    ENAMETOOLONG,
    ENOSYS,
    ENOTEMPTY,
    ELOOP,
    EPROTO,
    EOVERFLOW,
    ENOTSUP,
    ERR_INVALID_ARG_TYPE,
    ERR_INVALID_ARG_VALUE,
    ERR_OUT_OF_RANGE,
    ERR_FS_EISDIR,
    ERR_FS_CP_DIR_TO_NON_DIR,
    ERR_FS_CP_NON_DIR_TO_DIR,
    ERR_FS_CP_EINVAL,
    ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY,
    ERR_FS_CP_EEXIST
}

export class SystemErrorInfo {
    code: ErrorCode,
    errno: i32,
    syscall: []u8,
    path: []u8,
    dest: []u8,
    message: []u8,
    fn init(alloc: std.mem.Allocator, code: ErrorCode, syscall: &[]u8, path: &[]u8, dest: &[]u8): !SystemErrorInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn formatErrorMessage(alloc: std.mem.Allocator, code: ErrorCode, syscall: &[]u8, path: &[]u8, dest: &[]u8): ![]u8;
export fn createWatchErrorInfo(alloc: std.mem.Allocator, code: ErrorCode, filename: &[]u8): !SystemErrorInfo;
export fn createStatErrorInfo(alloc: std.mem.Allocator, code: ErrorCode, syscall: &[]u8, path: &[]u8): !SystemErrorInfo;
export fn fsErrorToErrorCode(err: FsError): ErrorCode;
export fn isAbsolute(path: &[]u8): bool;
export fn validatePath(path: &[]u8): !void;
export fn endsWithSep(path: &[]u8): bool;
export fn stripTrailingSlashes(path: &[]u8): &[]u8;
export fn normalizePath(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn resolvePath(alloc: std.mem.Allocator, cwd: &[]u8, target: &[]u8): ![]u8;
export fn joinPaths(alloc: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;
export fn dirname(path: &[]u8): &[]u8;
export fn basename(path: &[]u8): &[]u8;
export fn extname(path: &[]u8): &[]u8;
export fn splitSteps(alloc: std.mem.Allocator, path: &[]u8): !std.ArrayListUnmanaged([]const u8);
export fn splitOwnedSteps(alloc: std.mem.Allocator, path: &[]u8): !std.ArrayListUnmanaged([]u8);
export fn freeOwnedSteps(alloc: std.mem.Allocator, steps: &mut std.ArrayListUnmanaged([]u8));
export fn joinSteps(alloc: std.mem.Allocator, steps: &[]&[]u8): ![]u8;
export fn relativePath(alloc: std.mem.Allocator, from_abs: &[]u8, to_abs: &[]u8): ![]u8;
export fn isSubpath(parent_abs: &[]u8, child_abs: &[]u8): bool;
export fn globMatchSegment(pattern: &[]u8, text: &[]u8): bool;
export fn matchGlobSteps(pat_steps: &[]&[]u8, path_steps: &[]&[]u8): bool;
export fn toUnixTimestampMs(seconds: f64): i64;
export fn fromUnixTimestampMs(ms: i64): f64;
export fn encodeBytes(alloc: std.mem.Allocator, data: &[]u8, enc: Encoding): ![]u8;
export fn decodeBytes(alloc: std.mem.Allocator, text: &[]u8, enc: Encoding): ![]u8;
export class Node {
    ino: u64,
    mode: u32,
    uid: u32,
    gid: u32,
    rdev: u32,
    nlink: u32,
    atime_ms: i64,
    mtime_ms: i64,
    ctime_ms: i64,
    btime_ms: i64,
    buf: std.ArrayListUnmanaged(u8),
    symlink_target: ([]u8)?,
    is_deleted: bool,
    change_seq: u64,
    fn init(ino: u64, mode: u32, uid: u32, gid: u32, now_ms: i64): Node;
    fn initFile(ino: u64, mode_perm: u32, uid: u32, gid: u32, now_ms: i64): Node;
    fn initDirectory(ino: u64, mode_perm: u32, uid: u32, gid: u32, now_ms: i64): Node;
    fn initSymlink(alloc: std.mem.Allocator, ino: u64, target: &[]u8, uid: u32, gid: u32, now_ms: i64): !Node;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isFile(): bool;
    fn isDirectory(): bool;
    fn isSymlink(): bool;
    fn isCharacterDevice(): bool;
    fn isBlockDevice(): bool;
    fn isFIFO(): bool;
    fn isSocket(): bool;
    fn getPerm(): u32;
    fn setPerm(_: auto, perm: u32, now_ms: i64);
    fn chmod(_: auto, perm: u32, now_ms: i64);
    fn chown(_: auto, uid: u32, gid: u32, now_ms: i64);
    fn setTimes(_: auto, atime_ms: i64, mtime_ms: i64, now_ms: i64);
    fn touchAtime(_: auto, now_ms: i64);
    fn touchMtime(_: auto, now_ms: i64);
    fn touchCtime(_: auto, now_ms: i64);
    fn incNlink(_: auto, now_ms: i64);
    fn decNlink(_: auto, now_ms: i64);
    fn canRead(uid: u32, gid: u32): bool;
    fn canWrite(uid: u32, gid: u32): bool;
    fn canExecute(uid: u32, gid: u32): bool;
    fn checkAccess(access_mode: u32, uid: u32, gid: u32): bool;
    fn makeSymlink(_: auto, alloc: std.mem.Allocator, target: &[]u8, now_ms: i64): !void;
    fn getSymlink(): (&[]u8)?;
    fn getSize(): usize;
    fn getBuffer(_: auto, alloc: std.mem.Allocator, now_ms: i64): ![]u8;
    fn viewBytes(): &[]u8;
    fn getString(_: auto, alloc: std.mem.Allocator, enc: Encoding, now_ms: i64): ![]u8;
    fn setBytes(_: auto, alloc: std.mem.Allocator, data: &[]u8, now_ms: i64): !void;
    fn setString(_: auto, alloc: std.mem.Allocator, text: &[]u8, now_ms: i64): !void;
    fn write(_: auto, alloc: std.mem.Allocator, data: &[]u8, pos: usize, now_ms: i64): !usize;
    fn append(_: auto, alloc: std.mem.Allocator, data: &[]u8, now_ms: i64): !usize;
    fn read(_: auto, out: []u8, pos: usize, now_ms: i64): usize;
    fn truncate(_: auto, alloc: std.mem.Allocator, new_len: usize, now_ms: i64): !void;
    fn copyFrom(_: auto, alloc: std.mem.Allocator, src: &Node, preserve_times: bool, now_ms: i64): !void;
}

export class Link {
    id: u64,
    parent_id: u64?,
    name: []u8,
    node_ino: u64,
    is_root: bool,
    children: std.StringHashMapUnmanaged(u64),
    steps: std.ArrayListUnmanaged([]u8),
    fn initRoot(alloc: std.mem.Allocator, id: u64, root_ino: u64): !Link;
    fn initChild(alloc: std.mem.Allocator, id: u64, parent_id: u64, parent_steps: &[][]u8, name: &[]u8, node_ino: u64): !Link;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getChildId(child_name: &[]u8): u64?;
    fn setChild(_: auto, alloc: std.mem.Allocator, child_name: &[]u8, child_id: u64): !void;
    fn removeChild(_: auto, alloc: std.mem.Allocator, child_name: &[]u8): u64?;
    fn hasChild(child_name: &[]u8): bool;
    fn childCount(): usize;
    fn isEmptyDir(): bool;
    fn rebuildSteps(_: auto, alloc: std.mem.Allocator, parent_steps: &[][]u8, new_name: &[]u8): !void;
    fn getPath(alloc: std.mem.Allocator): ![]u8;
    fn getParentPath(alloc: std.mem.Allocator): ![]u8;
    fn getName(): &[]u8;
    fn collectChildNames(alloc: std.mem.Allocator): !std.ArrayListUnmanaged([]u8);
    fn collectChildIds(alloc: std.mem.Allocator): !std.ArrayListUnmanaged(u64);
    fn collectSortedChildNames(alloc: std.mem.Allocator): !std.ArrayListUnmanaged([]u8);
}

export fn sortStringSlices(items: [][]u8);
export class Stats {
    dev: u64,
    mode: u32,
    nlink: u32,
    uid: u32,
    gid: u32,
    rdev: u32,
    blksize: u64,
    ino: u64,
    size: u64,
    blocks: u64,
    atime_ms: i64,
    mtime_ms: i64,
    ctime_ms: i64,
    birthtime_ms: i64,
    atime_ns: i128,
    mtime_ns: i128,
    ctime_ns: i128,
    birthtime_ns: i128,
    is_bigint: bool,
    fn build(node: &Node, bigint: bool): Stats;
    fn zero(): Stats;
    fn checkModeProperty(prop: u32): bool;
    fn isDirectory(): bool;
    fn isFile(): bool;
    fn isBlockDevice(): bool;
    fn isCharacterDevice(): bool;
    fn isSymbolicLink(): bool;
    fn isFIFO(): bool;
    fn isSocket(): bool;
    fn permissions(): u32;
    fn equals(other: &Stats): bool;
    fn hasChanged(other: &Stats): bool;
    fn formatSummary(alloc: std.mem.Allocator): ![]u8;
}

export class StatFs {
    fs_type: u64,
    bsize: u64,
    blocks: u64,
    bfree: u64,
    bavail: u64,
    files: u64,
    ffree: u64,
    is_bigint: bool,
    fn build(total_inodes: usize, bigint: bool): StatFs;
}

export class Dirent {
    name: []u8,
    parent_path: []u8,
    mode: u32,
    ino: u64,
    fn init(alloc: std.mem.Allocator, raw_name: &[]u8, parent_path: &[]u8, mode: u32, ino: u64, enc: Encoding): !Dirent;
    fn clone(alloc: std.mem.Allocator): !Dirent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn checkModeProperty(prop: u32): bool;
    fn isDirectory(): bool;
    fn isFile(): bool;
    fn isBlockDevice(): bool;
    fn isCharacterDevice(): bool;
    fn isSymbolicLink(): bool;
    fn isFIFO(): bool;
    fn isSocket(): bool;
    fn fullPath(alloc: std.mem.Allocator): ![]u8;
}

export fn freeDirentList(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(Dirent));
export class Dir {
    path: []u8,
    entries: std.ArrayListUnmanaged(Dirent),
    cursor: usize,
    closed: bool,
    buffer_size: usize,
    fn init(alloc: std.mem.Allocator, dir_path: &[]u8, entries: std.ArrayListUnmanaged(Dirent), buffer_size: usize): !Dir;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn readSync(_: auto, alloc: std.mem.Allocator): !Dirent?;
    fn peek(_: auto): (&Dirent)?;
    fn closeSync(_: auto): !void;
    fn rewind(_: auto): !void;
    fn remaining(): usize;
    fn totalCount(): usize;
    fn isClosed(): bool;
}

export enum FsEventType {
    Create,
    Modify,
    Delete,
    Rename,
    Metadata
}

export class FsEventRecord {
    seq: u64,
    kind: FsEventType,
    path: []u8,
    filename: []u8,
    ino: u64,
    timestamp_ms: i64,
    fn init(alloc: std.mem.Allocator, seq: u64, kind: FsEventType, full_path: &[]u8, filename: &[]u8, ino: u64, timestamp_ms: i64): !FsEventRecord;
    fn clone(alloc: std.mem.Allocator): !FsEventRecord;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn watchEventName(): string;
}

export class EventBus {
    records: std.ArrayListUnmanaged(FsEventRecord),
    next_seq: u64,
    max_retained: usize,
    enabled: bool,
    fn init(max_retained: usize): EventBus;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn emit(_: auto, alloc: std.mem.Allocator, kind: FsEventType, full_path: &[]u8, filename: &[]u8, ino: u64, timestamp_ms: i64): !void;
    fn latestSeq(): u64;
    fn len(): usize;
}

export class File {
    fd: i32,
    link_id: u64,
    node_ino: u64,
    flags: u32,
    position: usize,
    closed: bool,
    path_snapshot: []u8,
    fn init(alloc: std.mem.Allocator, fd: i32, link_id: u64, node_ino: u64, flags: u32, path_snapshot: &[]u8): !File;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn canRead(): bool;
    fn canWrite(): bool;
    fn isAppend(): bool;
    fn isTrunc(): bool;
    fn isDirectoryFlag(): bool;
    fn isClosed(): bool;
    fn tell(): usize;
    fn seek(_: auto, pos: usize);
    fn advance(_: auto, delta: usize);
    fn markClosed(_: auto);
    fn ensureReadable(): !void;
    fn ensureWritable(): !void;
}

export class SuperblockOptions {
    cwd: &[]u8,
    uid: u32,
    gid: u32,
    umask: u32,
    max_files: usize,
    initial_clock_ms: i64,
}

export class Superblock {
    alloc: std.mem.Allocator,
    cwd: []u8,
    uid: u32,
    gid: u32,
    umask: u32,
    next_ino: u64,
    next_link_id: u64,
    next_fd: i32,
    max_files: usize,
    open_files: usize,
    root_link_id: u64,
    inodes: std.AutoHashMapUnmanaged(u64, Node),
    released_inos: std.ArrayListUnmanaged(u64),
    links: std.AutoHashMapUnmanaged(u64, Link),
    fds: std.AutoHashMapUnmanaged(i32, File),
    released_fds: std.ArrayListUnmanaged(i32),
    events: EventBus,
    last_error: SystemErrorInfo?,
    clock_ms: i64,
    clock_override: i64?,
    fn init(alloc: std.mem.Allocator, opts: SuperblockOptions): !Superblock;
    fn initDefault(alloc: std.mem.Allocator): !Superblock;
    fn initRoot(_: auto): !void;
    fn deinit(_: auto);
    fn clearAllInternal(_: auto);
    fn reset(_: auto): !void;
    fn nowMs(_: auto): i64;
    fn setClockOverride(_: auto, ms: i64?);
    fn advanceClockMs(_: auto, delta_ms: i64);
    fn getCwd(): &[]u8;
    fn setCwd(_: auto, new_cwd: &[]u8): !void;
    fn resolveUserPath(path: &[]u8): ![]u8;
    fn recordError(_: auto, code: ErrorCode, syscall: &[]u8, path: &[]u8, dest: &[]u8): FsError;
    fn getLastError(_: auto): (&SystemErrorInfo)?;
    fn allocIno(_: auto): u64;
    fn createNode(_: auto, mode: u32): !u64;
    fn createSymlinkNode(_: auto, target: &[]u8): !u64;
    fn getNode(ino: u64): (&Node)?;
    fn getNodeMut(_: auto, ino: u64): (&mut Node)?;
    fn hasOpenFdForIno(ino: u64): bool;
    fn tryReclaimNode(_: auto, ino: u64);
    fn getLink(link_id: u64): (&Link)?;
    fn getLinkMut(_: auto, link_id: u64): (&mut Link)?;
    fn createChildLink(_: auto, parent_link_id: u64, name: &[]u8, node_ino: u64): !u64;
    fn detachAndDeleteLink(_: auto, link_id: u64): !void;
    fn syncSubtreeSteps(_: auto, link_id: u64): !void;
    fn resolveLinkId(_: auto, raw_path: &[]u8, follow_last: bool, syscall: &[]u8): !u64;
    fn walkPathSteps(_: auto, abs_path: &[]u8, follow_last: bool, hops: usize, syscall: &[]u8): !u64;
    fn resolveParentAndBase(_: auto, raw_path: &[]u8, syscall: &[]u8): !ParentResolution;
    fn emitEvent(_: auto, kind: FsEventType, link_id: u64);
    fn emitPathEvent(_: auto, kind: FsEventType, full_path: &[]u8, ino: u64);
    fn allocFd(_: auto): !i32;
    fn openFile(_: auto, raw_path: &[]u8, flags: u32, mode: u32): !i32;
    fn closeFile(_: auto, fd: i32): !void;
    fn getFileByFd(fd: i32): !&File;
    fn getFileByFdMut(_: auto, fd: i32, syscall: &[]u8): !&mut File;
    fn inodeCount(): usize;
    fn linkCount(): usize;
    fn openFdCount(): usize;
}

export class ParentResolution {
    parent_link_id: u64,
    base_name: []u8,
    is_root: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StatOptions {
    bigint: bool,
    throw_if_no_entry: bool,
}

export class ReaddirOptions {
    encoding: Encoding,
    with_file_types: bool,
    recursive: bool,
}

export class ReadFileOptions {
    encoding: Encoding,
    flag: &[]u8,
}

export class OpendirOptions {
    encoding: Encoding,
    buffer_size: usize,
}

export class GlobOptions {
    cwd: (&[]u8)?,
    include_dirs: bool,
    include_files: bool,
}

export class MkdirOptions {
    recursive: bool,
    mode: u32,
}

export class RmdirOptions {
    recursive: bool,
}

export class RmOptions {
    recursive: bool,
    force: bool,
}

export class WriteFileOptions {
    encoding: Encoding,
    mode: u32,
    flag: &[]u8,
}

export class CpOptions {
    recursive: bool,
    force: bool,
    error_on_exist: bool,
    dereference: bool,
    preserve_timestamps: bool,
    verbatim_symlinks: bool,
}

export class MountEntry {
    path: &[]u8,
    content: (&[]u8)?,
}

export class JsonFileEntry {
    path: []u8,
    content: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DirectoryJson {
    entries: std.ArrayListUnmanaged(JsonFileEntry),
    fn empty(): DirectoryJson;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn len(): usize;
    fn get(path: &[]u8): (&[]u8)?;
    fn contains(path: &[]u8): bool;
    fn toJsonString(alloc: std.mem.Allocator): ![]u8;
}

export class FlatJsonPair {
    path: &[]u8,
    content: (&[]u8)?,
}

export class ReadStreamOptions {
    flags: &[]u8,
    encoding: Encoding,
    fd: i32?,
    mode: u32,
    auto_close: bool,
    start: usize,
    end: usize?,
    high_water_mark: usize,
}

export class WriteStreamOptions {
    flags: &[]u8,
    encoding: Encoding,
    fd: i32?,
    mode: u32,
    auto_close: bool,
    start: usize?,
    high_water_mark: usize,
}

export class ReadStream {
    sb: &mut Superblock,
    path: []u8,
    fd: i32?,
    flags: []u8,
    encoding: Encoding,
    mode: u32,
    auto_close: bool,
    start: usize,
    end: usize?,
    pos: usize,
    high_water_mark: usize,
    bytes_read: usize,
    paused: bool,
    ended: bool,
    closed: bool,
    destroyed: bool,
    owns_fd: bool,
    fn init(sb: &mut Superblock, path: &[]u8, opts: ReadStreamOptions): !ReadStream;
    fn deinit(_: auto);
    fn close(_: auto);
    fn destroy(_: auto);
    fn pause(_: auto);
    fn resumeStream(_: auto);
    fn isPaused(): bool;
    fn isEnded(): bool;
    fn isClosed(): bool;
    fn isDestroyed(): bool;
    fn readChunk(_: auto): !([]u8)?;
    fn readAll(_: auto): ![]u8;
    fn pipeTo(_: auto, dest: &mut WriteStream, end_dest: bool): !usize;
}

export class WriteStream {
    sb: &mut Superblock,
    path: []u8,
    fd: i32?,
    flags: []u8,
    encoding: Encoding,
    mode: u32,
    auto_close: bool,
    pos: usize?,
    high_water_mark: usize,
    bytes_written: usize,
    corked: u32,
    pending_buf: std.ArrayListUnmanaged(u8),
    ended: bool,
    closed: bool,
    destroyed: bool,
    owns_fd: bool,
    fn init(sb: &mut Superblock, path: &[]u8, opts: WriteStreamOptions): !WriteStream;
    fn deinit(_: auto);
    fn cork(_: auto);
    fn uncork(_: auto): !void;
    fn write(_: auto, chunk: &[]u8): !bool;
    fn writeEncoded(_: auto, text: &[]u8, enc: Encoding): !bool;
    fn writeImmediate(_: auto, data: &[]u8): !void;
    fn flush(_: auto): !void;
    fn end(_: auto, final_chunk: (&[]u8)?): !void;
    fn close(_: auto);
    fn destroy(_: auto);
    fn isEnded(): bool;
    fn isClosed(): bool;
    fn isDestroyed(): bool;
    fn pendingBytes(): usize;
}

export class WatchOptions {
    persistent: bool,
    recursive: bool,
    encoding: Encoding,
}

export class StatWatchOptions {
    bigint: bool,
    persistent: bool,
    interval_ms: u64,
}

export class FSWatcher {
    sb: &mut Superblock,
    target_path: []u8,
    recursive: bool,
    persistent: bool,
    encoding: Encoding,
    last_seq: u64,
    closed: bool,
    refed: bool,
    fn init(sb: &mut Superblock, path: &[]u8, opts: WatchOptions): !FSWatcher;
    fn deinit(_: auto);
    fn close(_: auto);
    fn isClosed(): bool;
    fn ref(_: auto);
    fn unref(_: auto);
    fn matchesPath(event_path: &[]u8): bool;
    fn pollEvents(_: auto, alloc: std.mem.Allocator): !std.ArrayListUnmanaged(FsEventRecord);
    fn pendingCount(): usize;
    fn hasEvents(): bool;
    fn relativeEventName(alloc: std.mem.Allocator, event_path: &[]u8): ![]u8;
}

export fn freeEventList(alloc: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(FsEventRecord));
export class StatChange {
    curr: Stats,
    prev: Stats,
}

export class StatWatcher {
    sb: &mut Superblock,
    path: []u8,
    bigint: bool,
    persistent: bool,
    interval_ms: u64,
    prev_stats: Stats,
    curr_stats: Stats,
    active: bool,
    change_count: u64,
    fn init(sb: &mut Superblock, path: &[]u8, opts: StatWatchOptions): !StatWatcher;
    fn deinit(_: auto);
    fn stop(_: auto);
    fn isActive(): bool;
    fn checkChange(_: auto): StatChange?;
    fn getPrevStats(): Stats;
    fn getCurrStats(): Stats;
}

export class FileHandle {
    sb: &mut Superblock,
    fd: i32,
    closed: bool,
    fn init(sb: &mut Superblock, fd: i32): FileHandle;
    fn getFd(): i32;
    fn isClosed(): bool;
    fn stat(_: auto, bigint: bool): !Stats;
    fn read(_: auto, buffer: []u8, offset: usize, length: usize, position: usize?): !usize;
    fn readv(_: auto, buffers: &[][]u8, position: usize?): !usize;
    fn readFile(_: auto, enc: Encoding): ![]u8;
    fn write(_: auto, buffer: &[]u8, offset: usize, length: usize, position: usize?): !usize;
    fn writev(_: auto, buffers: &[]&[]u8, position: usize?): !usize;
    fn writeFile(_: auto, data: &[]u8): !void;
    fn appendFile(_: auto, data: &[]u8): !void;
    fn truncate(_: auto, new_len: usize): !void;
    fn chmod(_: auto, mode: u32): !void;
    fn chown(_: auto, uid: u32, gid: u32): !void;
    fn utimes(_: auto, atime_ms: i64, mtime_ms: i64): !void;
    fn sync(_: auto): !void;
    fn datasync(_: auto): !void;
    fn createReadStream(_: auto, opts: ReadStreamOptions): !ReadStream;
    fn createWriteStream(_: auto, opts: WriteStreamOptions): !WriteStream;
    fn close(_: auto): !void;
}

export class FsPromises {
    sb: &mut Superblock,
    fn init(sb: &mut Superblock): FsPromises;
    fn access(_: auto, path: &[]u8, mode: u32): !void;
    fn open(_: auto, path: &[]u8, flags: &[]u8, mode: u32): !FileHandle;
    fn readFile(_: auto, path: &[]u8, opts: ReadFileOptions): ![]u8;
    fn readFileUtf8(_: auto, path: &[]u8): ![]u8;
    fn writeFile(_: auto, path: &[]u8, data: &[]u8, opts: WriteFileOptions): !void;
    fn appendFile(_: auto, path: &[]u8, data: &[]u8, mode: u32): !void;
    fn stat(_: auto, path: &[]u8, opts: StatOptions): !Stats?;
    fn lstat(_: auto, path: &[]u8, opts: StatOptions): !Stats?;
    fn statfs(_: auto, path: &[]u8, bigint: bool): !StatFs;
    fn mkdir(_: auto, path: &[]u8, opts: MkdirOptions): !([]u8)?;
    fn rmdir(_: auto, path: &[]u8, opts: RmdirOptions): !void;
    fn rm(_: auto, path: &[]u8, opts: RmOptions): !void;
    fn readdir(_: auto, path: &[]u8, opts: ReaddirOptions): !std.ArrayListUnmanaged([]u8);
    fn readdirWithFileTypes(_: auto, path: &[]u8, opts: ReaddirOptions): !std.ArrayListUnmanaged(Dirent);
    fn opendir(_: auto, path: &[]u8, opts: OpendirOptions): !Dir;
    fn unlink(_: auto, path: &[]u8): !void;
    fn rename(_: auto, old_path: &[]u8, new_path: &[]u8): !void;
    fn copyFile(_: auto, src: &[]u8, dest: &[]u8, flags: u32): !void;
    fn cp(_: auto, src: &[]u8, dest: &[]u8, opts: CpOptions): !void;
    fn link(_: auto, existing_path: &[]u8, new_path: &[]u8): !void;
    fn symlink(_: auto, target: &[]u8, link_path: &[]u8): !void;
    fn readlink(_: auto, path: &[]u8, enc: Encoding): ![]u8;
    fn realpath(_: auto, path: &[]u8, enc: Encoding): ![]u8;
    fn chmod(_: auto, path: &[]u8, mode: u32): !void;
    fn lchmod(_: auto, path: &[]u8, mode: u32): !void;
    fn chown(_: auto, path: &[]u8, uid: u32, gid: u32): !void;
    fn lchown(_: auto, path: &[]u8, uid: u32, gid: u32): !void;
    fn utimes(_: auto, path: &[]u8, atime_ms: i64, mtime_ms: i64): !void;
    fn lutimes(_: auto, path: &[]u8, atime_ms: i64, mtime_ms: i64): !void;
    fn truncate(_: auto, path: &[]u8, new_len: usize): !void;
    fn mkdtemp(_: auto, prefix: &[]u8): ![]u8;
    fn glob(_: auto, pattern: &[]u8, opts: GlobOptions): !std.ArrayListUnmanaged([]u8);
}

export class Volume {
    sb: Superblock,
    fn init(alloc: std.mem.Allocator, opts: SuperblockOptions): !Volume;
    fn initDefault(alloc: std.mem.Allocator): !Volume;
    fn fromJSON(alloc: std.mem.Allocator, entries: &[]FlatJsonPair, cwd: &[]u8): !Volume;
    fn fromNestedJSON(alloc: std.mem.Allocator, json_text: &[]u8, cwd: &[]u8): !Volume;
    fn deinit(_: auto);
    fn reset(_: auto): !void;
    fn populateFromJSON(_: auto, entries: &[]FlatJsonPair, cwd: &[]u8): !void;
    fn fromJsonString(_: auto, json_text: &[]u8, cwd: &[]u8): !void;
    fn toJSON(_: auto, paths: &[]&[]u8, as_relative_to: (&[]u8)?): !DirectoryJson;
    fn toJsonString(_: auto): ![]u8;
    fn mountSync(_: auto, mount_point: &[]u8, entries: &[]MountEntry): !void;
    fn toTreeString(_: auto, root_path: &[]u8): ![]u8;
    fn openSync(_: auto, path: &[]u8, flag: &[]u8, mode: u32): !i32;
    fn openSyncFlags(_: auto, path: &[]u8, flags: u32, mode: u32): !i32;
    fn closeSync(_: auto, fd: i32): !void;
    fn readSync(_: auto, fd: i32, buffer: []u8, offset: usize, length: usize, position: usize?): !usize;
    fn readvSync(_: auto, fd: i32, buffers: &[][]u8, position: usize?): !usize;
    fn writeSync(_: auto, fd: i32, buffer: &[]u8, offset: usize, length: usize, position: usize?): !usize;
    fn writevSync(_: auto, fd: i32, buffers: &[]&[]u8, position: usize?): !usize;
    fn readFileSync(_: auto, path: &[]u8): ![]u8;
    fn readFileSyncWithOptions(_: auto, path: &[]u8, opts: ReadFileOptions): ![]u8;
    fn readFileStringSync(_: auto, path: &[]u8): ![]u8;
    fn readFileFdSync(_: auto, fd: i32, enc: Encoding): ![]u8;
    fn writeFileSync(_: auto, path: &[]u8, data: &[]u8): !void;
    fn writeFileSyncWithOptions(_: auto, path: &[]u8, data: &[]u8, opts: WriteFileOptions): !void;
    fn appendFileSync(_: auto, path: &[]u8, data: &[]u8): !void;
    fn existsSync(_: auto, path: &[]u8): bool;
    fn accessSync(_: auto, path: &[]u8, mode: u32): !void;
    fn statSync(_: auto, path: &[]u8): !Stats;
    fn statSyncWithOptions(_: auto, path: &[]u8, opts: StatOptions): !Stats?;
    fn lstatSync(_: auto, path: &[]u8): !Stats;
    fn lstatSyncWithOptions(_: auto, path: &[]u8, opts: StatOptions): !Stats?;
    fn fstatSync(_: auto, fd: i32): !Stats;
    fn fstatBigIntSync(_: auto, fd: i32): !Stats;
    fn statfsSync(_: auto, path: &[]u8): !StatFs;
    fn mkdirSync(_: auto, path: &[]u8, opts: MkdirOptions): !([]u8)?;
    fn rmdirSync(_: auto, path: &[]u8, opts: RmdirOptions): !void;
    fn rmSync(_: auto, path: &[]u8, opts: RmOptions): !void;
    fn readdirSync(_: auto, path: &[]u8, opts: ReaddirOptions): !std.ArrayListUnmanaged([]u8);
    fn readdirWithFileTypesSync(_: auto, path: &[]u8, opts: ReaddirOptions): !std.ArrayListUnmanaged(Dirent);
    fn opendirSync(_: auto, path: &[]u8, opts: OpendirOptions): !Dir;
    fn mkdtempSync(_: auto, prefix: &[]u8): ![]u8;
    fn unlinkSync(_: auto, path: &[]u8): !void;
    fn renameSync(_: auto, old_path: &[]u8, new_path: &[]u8): !void;
    fn copyFileSync(_: auto, src: &[]u8, dest: &[]u8, flags: u32): !void;
    fn cpSync(_: auto, src: &[]u8, dest: &[]u8, opts: CpOptions): !void;
    fn linkSync(_: auto, existing_path: &[]u8, new_path: &[]u8): !void;
    fn symlinkSync(_: auto, target: &[]u8, link_path: &[]u8): !void;
    fn readlinkSync(_: auto, path: &[]u8): ![]u8;
    fn realpathSync(_: auto, path: &[]u8): ![]u8;
    fn globSync(_: auto, pattern: &[]u8, opts: GlobOptions): !std.ArrayListUnmanaged([]u8);
    fn chmodSync(_: auto, path: &[]u8, mode: u32): !void;
    fn lchmodSync(_: auto, path: &[]u8, mode: u32): !void;
    fn fchmodSync(_: auto, fd: i32, mode: u32): !void;
    fn chownSync(_: auto, path: &[]u8, uid: u32, gid: u32): !void;
    fn lchownSync(_: auto, path: &[]u8, uid: u32, gid: u32): !void;
    fn fchownSync(_: auto, fd: i32, uid: u32, gid: u32): !void;
    fn utimesSync(_: auto, path: &[]u8, atime_ms: i64, mtime_ms: i64): !void;
    fn lutimesSync(_: auto, path: &[]u8, atime_ms: i64, mtime_ms: i64): !void;
    fn futimesSync(_: auto, fd: i32, atime_ms: i64, mtime_ms: i64): !void;
    fn truncateSync(_: auto, path: &[]u8, new_len: usize): !void;
    fn ftruncateSync(_: auto, fd: i32, new_len: usize): !void;
    fn fsyncSync(_: auto, fd: i32): !void;
    fn fdatasyncSync(_: auto, fd: i32): !void;
    fn createReadStream(_: auto, path: &[]u8, opts: ReadStreamOptions): !ReadStream;
    fn createWriteStream(_: auto, path: &[]u8, opts: WriteStreamOptions): !WriteStream;
    fn watch(_: auto, path: &[]u8, opts: WatchOptions): !FSWatcher;
    fn watchFile(_: auto, path: &[]u8, opts: StatWatchOptions): !StatWatcher;
    fn promises(_: auto): FsPromises;
    fn getLastError(_: auto): (&SystemErrorInfo)?;
    fn inodeCount(): usize;
    fn linkCount(): usize;
    fn openFdCount(): usize;
    fn getCwd(): &[]u8;
    fn setCwd(_: auto, new_cwd: &[]u8): !void;
}

export class MemFs {
    vol: &mut Volume,
    constants: FsConstants,
    f_ok: u32,
    r_ok: u32,
    w_ok: u32,
    x_ok: u32,
    fn init(vol: &mut Volume): MemFs;
    fn promises(_: auto): FsPromises;
    fn existsSync(_: auto, path: &[]u8): bool;
    fn accessSync(_: auto, path: &[]u8, mode: u32): !void;
    fn readFileSync(_: auto, path: &[]u8): ![]u8;
    fn readFileStringSync(_: auto, path: &[]u8): ![]u8;
    fn writeFileSync(_: auto, path: &[]u8, data: &[]u8): !void;
    fn appendFileSync(_: auto, path: &[]u8, data: &[]u8): !void;
    fn statSync(_: auto, path: &[]u8): !Stats;
    fn lstatSync(_: auto, path: &[]u8): !Stats;
    fn fstatSync(_: auto, fd: i32): !Stats;
    fn statfsSync(_: auto, path: &[]u8): !StatFs;
    fn mkdirSync(_: auto, path: &[]u8, opts: MkdirOptions): !([]u8)?;
    fn rmdirSync(_: auto, path: &[]u8, opts: RmdirOptions): !void;
    fn rmSync(_: auto, path: &[]u8, opts: RmOptions): !void;
    fn readdirSync(_: auto, path: &[]u8, opts: ReaddirOptions): !std.ArrayListUnmanaged([]u8);
    fn readdirWithFileTypesSync(_: auto, path: &[]u8, opts: ReaddirOptions): !std.ArrayListUnmanaged(Dirent);
    fn opendirSync(_: auto, path: &[]u8, opts: OpendirOptions): !Dir;
    fn openSync(_: auto, path: &[]u8, flag: &[]u8, mode: u32): !i32;
    fn closeSync(_: auto, fd: i32): !void;
    fn readSync(_: auto, fd: i32, buffer: []u8, offset: usize, length: usize, position: usize?): !usize;
    fn writeSync(_: auto, fd: i32, buffer: &[]u8, offset: usize, length: usize, position: usize?): !usize;
    fn unlinkSync(_: auto, path: &[]u8): !void;
    fn renameSync(_: auto, old_path: &[]u8, new_path: &[]u8): !void;
    fn copyFileSync(_: auto, src: &[]u8, dest: &[]u8, flags: u32): !void;
    fn cpSync(_: auto, src: &[]u8, dest: &[]u8, opts: CpOptions): !void;
    fn linkSync(_: auto, existing_path: &[]u8, new_path: &[]u8): !void;
    fn symlinkSync(_: auto, target: &[]u8, link_path: &[]u8): !void;
    fn readlinkSync(_: auto, path: &[]u8): ![]u8;
    fn realpathSync(_: auto, path: &[]u8): ![]u8;
    fn chmodSync(_: auto, path: &[]u8, mode: u32): !void;
    fn chownSync(_: auto, path: &[]u8, uid: u32, gid: u32): !void;
    fn utimesSync(_: auto, path: &[]u8, atime_ms: i64, mtime_ms: i64): !void;
    fn truncateSync(_: auto, path: &[]u8, new_len: usize): !void;
    fn mkdtempSync(_: auto, prefix: &[]u8): ![]u8;
    fn globSync(_: auto, pattern: &[]u8, opts: GlobOptions): !std.ArrayListUnmanaged([]u8);
    fn createReadStream(_: auto, path: &[]u8, opts: ReadStreamOptions): !ReadStream;
    fn createWriteStream(_: auto, path: &[]u8, opts: WriteStreamOptions): !WriteStream;
    fn watch(_: auto, path: &[]u8, opts: WatchOptions): !FSWatcher;
    fn watchFile(_: auto, path: &[]u8, opts: StatWatchOptions): !StatWatcher;
}

export fn createFsFromVolume(vol: &mut Volume): MemFs;
export class MemFsInstance {
    alloc: std.mem.Allocator,
    vol: &mut Volume,
    fs: MemFs,
    fn deinit(_: auto);
}

export fn memfs(alloc: std.mem.Allocator, entries: &[]FlatJsonPair, cwd: &[]u8): !MemFsInstance;
export fn memfsFromJsonString(alloc: std.mem.Allocator, json_text: &[]u8, cwd: &[]u8): !MemFsInstance;
