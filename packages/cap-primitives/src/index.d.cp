// Type definitions for CP

export class AmbientAuthority {
    _private: u8,
    fn acquire(): AmbientAuthority;
    fn isKnownAtCompileTime(): bool;
    fn eql(other: AmbientAuthority): bool;
}

export fn ambientAuthority(): AmbientAuthority;
export fn ambientAuthorityKnownAtCompileTime(): bool;
export class CapabilityRights {
    bits: u32,
    fn empty(): CapabilityRights;
    fn readOnly(): CapabilityRights;
    fn full(): CapabilityRights;
    fn fromBits(bits: u32): CapabilityRights;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn hasRead(): bool;
    fn hasWrite(): bool;
    fn hasCreate(): bool;
    fn hasRemove(): bool;
    fn hasRename(): bool;
    fn hasStat(): bool;
    fn hasReadDir(): bool;
    fn hasSymlink(): bool;
    fn hasHardLink(): bool;
    fn hasSetPermissions(): bool;
    fn hasSetTimes(): bool;
    fn with(mask: u32): CapabilityRights;
    fn without(mask: u32): CapabilityRights;
    fn attenuate(allowed: CapabilityRights): CapabilityRights;
    fn isSubsetOf(other: CapabilityRights): bool;
    fn eql(other: CapabilityRights): bool;
}

export class SandboxPolicy {
    max_symlink_depth: u32,
    allow_symlinks: bool,
    allow_absolute_paths: bool,
    allow_windows_reserved_names: bool,
    strict_beneath_enforcement: bool,
    audit_violations: bool,
    fn defaultPolicy(): SandboxPolicy;
    fn strict(): SandboxPolicy;
    fn permissive(): SandboxPolicy;
    fn withMaxSymlinkDepth(depth: u32): SandboxPolicy;
    fn withAllowSymlinks(allow: bool): SandboxPolicy;
    fn withAuditViolations(audit: bool): SandboxPolicy;
}

export class AuditEvent {
    kind: ViolationKind,
    detail: []u8,
    timestamp_ns: i64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class SandboxAuditLog {
    allocator: std.mem.Allocator,
    events: std.ArrayListUnmanaged(AuditEvent),
    max_entries: usize,
    fn init(allocator: std.mem.Allocator, max_entries: usize): SandboxAuditLog;
    fn deinit(_: auto);
    fn record(_: auto, kind: ViolationKind, detail: &[]u8, timestamp_ns: i64): !void;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): AuditEvent?;
    fn clear(_: auto);
}

export fn errnoToKind(code: i32): CapErrorKind;
export fn kindToIoError(kind: CapErrorKind): CapIoError;
export class CapError {
    kind: CapErrorKind,
    os_errno: i32?,
    message: &[]u8,
    fn init(kind: CapErrorKind, message: &[]u8): CapError;
    fn fromOsError(code: i32): CapError;
    fn escapeAttempt(): CapError;
    fn tooManySymlinks(): CapError;
    fn invalidFlags(): CapError;
    fn notFound(): CapError;
    fn notADirectory(): CapError;
    fn isADirectory(): CapError;
    fn absolutePath(): CapError;
    fn networkDenied(): CapError;
    fn rawOsError(): i32?;
    fn errorKind(): CapErrorKind;
    fn detail(): &[]u8;
    fn toIoError(): CapIoError;
    fn formatAlloc(allocator: std.mem.Allocator): ![]u8;
}

import { AmbientAuthority } from "./ambient_authority.cp";
export class Duration {
    secs: u64,
    nanos: u32,
    fn zero(): Duration;
    fn fromSecs(secs: u64): Duration;
    fn fromMillis(millis: u64): Duration;
    fn fromMicros(micros: u64): Duration;
    fn fromNanos(nanos: u64): Duration;
    fn init(secs: u64, nanos: u32): Duration;
    fn asSecs(): u64;
    fn subsecNanos(): u32;
    fn subsecMillis(): u32;
    fn subsecMicros(): u32;
    fn asNanos(): u128;
    fn asMillis(): u128;
    fn asSecsF64(): f64;
    fn isZero(): bool;
    fn checkedAdd(other: Duration): Duration?;
    fn checkedSub(other: Duration): Duration?;
    fn saturatingAdd(other: Duration): Duration;
    fn saturatingSub(other: Duration): Duration;
    fn cmp(other: Duration): std.math.Order;
    fn eql(other: Duration): bool;
}

export class Timespec {
    tv_sec: i64,
    tv_nsec: i64,
    fn init(sec: i64, nsec: i64): Timespec;
    fn fromNanos(ns: i128): Timespec;
    fn toNanos(): i128;
    fn eql(other: Timespec): bool;
}

export class SystemTime {
    secs_since_epoch: i64,
    nanos: u32,
    fn unixEpoch(): SystemTime;
    fn fromTimespec(ts: Timespec): SystemTime;
    fn fromUnixNanos(ns: i128): SystemTime;
    fn toTimespec(): Timespec;
    fn toUnixNanos(): i128;
    fn durationSince(earlier: SystemTime): Duration?;
    fn durationSinceEpoch(): Duration?;
    fn checkedAdd(dur: Duration): SystemTime?;
    fn checkedSub(dur: Duration): SystemTime?;
    fn cmp(other: SystemTime): std.math.Order;
    fn eql(other: SystemTime): bool;
}

export class Instant {
    nanos: i128,
    fn fromNanos(ns: i128): Instant;
    fn asNanos(): i128;
    fn durationSince(earlier: Instant): Duration;
    fn checkedDurationSince(earlier: Instant): Duration?;
    fn checkedAdd(dur: Duration): Instant?;
    fn checkedSub(dur: Duration): Instant?;
    fn cmp(other: Instant): std.math.Order;
    fn eql(other: Instant): bool;
}

export class SystemClock {
    _authority_checked: bool,
    fn init(_auth: AmbientAuthority): SystemClock;
    fn now(): SystemTime;
    fn resolution(): Duration;
    fn elapsed(since: SystemTime): Duration?;
}

export class MonotonicClock {
    _authority_checked: bool,
    fn init(_auth: AmbientAuthority): MonotonicClock;
    fn now(): Instant;
    fn resolution(): Duration;
    fn elapsed(since: Instant): Duration;
}

import { CapIoError } from "./errors.cp";
import { Duration, Instant, NANOS_PER_SEC, SystemTime, SystemTimeSpec, Timespec } from "./time.cp";
export class UtimensPair {
    atime: Timespec,
    mtime: Timespec,
    fn fromSpecs(atime_spec: SystemTimeSpec?, mtime_spec: SystemTimeSpec?): UtimensPair;
    fn isBothOmit(): bool;
    fn isAtimeNow(): bool;
    fn isMtimeNow(): bool;
}

export fn encodeTimeSpec(spec: SystemTimeSpec?): Timespec;
export class UtcDateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    nanos: u32,
    fn fromSystemTime(t: SystemTime): UtcDateTime;
    fn formatIso8601Alloc(allocator: std.mem.Allocator): ![]u8;
}

export class MockClock {
    wall_ns: i128,
    mono_ns: i128,
    resolution_ns: u64,
    fn init(wall_secs: i64, mono_ns: i128): MockClock;
    fn advance(_: auto, dur: Duration);
    fn setWallTime(_: auto, t: SystemTime);
    fn systemNow(): SystemTime;
    fn monotonicNow(): Instant;
    fn resolution(): Duration;
}

export class Deadline {
    target: Instant,
    fn after(now: Instant, timeout: Duration): Deadline;
    fn isExpired(now: Instant): bool;
    fn remaining(now: Instant): Duration;
}

import { AmbientAuthority } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
export class Ipv4Addr {
    octets: [4]u8,
    fn init(a: u8, b: u8, c: u8, d: u8): Ipv4Addr;
    fn localhost(): Ipv4Addr;
    fn unspecified(): Ipv4Addr;
    fn broadcast(): Ipv4Addr;
    fn fromBits(bits: u32): Ipv4Addr;
    fn toBits(): u32;
    fn isLoopback(): bool;
    fn isPrivate(): bool;
    fn isUnspecified(): bool;
    fn isMulticast(): bool;
    fn eql(other: Ipv4Addr): bool;
    fn parse(text: &[]u8): !Ipv4Addr;
}

export class Ipv6Addr {
    octets: [16]u8,
    fn fromSegments(a: u16, b: u16, c: u16, d: u16, e: u16, f: u16, g: u16, h: u16): Ipv6Addr;
    fn localhost(): Ipv6Addr;
    fn unspecified(): Ipv6Addr;
    fn toBits(): u128;
    fn fromBits(bits: u128): Ipv6Addr;
    fn isLoopback(): bool;
    fn isUnspecified(): bool;
    fn isMulticast(): bool;
    fn eql(other: Ipv6Addr): bool;
}

export class Ipv4Net {
    addr: Ipv4Addr,
    prefix_len: u8,
    fn init(addr: Ipv4Addr, prefix_len: u8): !Ipv4Net;
    fn host(addr: Ipv4Addr): Ipv4Net;
    fn netmask(): u32;
    fn network(): Ipv4Addr;
    fn broadcast(): Ipv4Addr;
    fn contains(ip: Ipv4Addr): bool;
    fn parse(text: &[]u8): !Ipv4Net;
}

export class Ipv6Net {
    addr: Ipv6Addr,
    prefix_len: u8,
    fn init(addr: Ipv6Addr, prefix_len: u8): !Ipv6Net;
    fn host(addr: Ipv6Addr): Ipv6Net;
    fn netmask(): u128;
    fn contains(ip: Ipv6Addr): bool;
}

export class SocketAddr {
    ip: IpAddr,
    port: u16,
    fn init(ip: IpAddr, port: u16): SocketAddr;
    fn initV4(a: u8, b: u8, c: u8, d: u8, port: u16): SocketAddr;
    fn initV6(addr: Ipv6Addr, port: u16): SocketAddr;
    fn ipAddr(): IpAddr;
    fn portNum(): u16;
    fn eql(other: SocketAddr): bool;
}

export class IpGrant {
    net: IpNet,
    ports_start: u16,
    ports_end: u16?,
    fn contains(addr: SocketAddr): bool;
}

export class Pool {
    allocator: std.mem.Allocator,
    grants: std.ArrayListUnmanaged(IpGrant),
    fn init(allocator: std.mem.Allocator): Pool;
    fn deinit(_: auto);
    fn clone(allocator: std.mem.Allocator): !Pool;
    fn grantCount(): usize;
    fn isEmpty(): bool;
    fn insertSocketAddr(_: auto, addr: SocketAddr, _auth: AmbientAuthority): !void;
    fn insertIpNet(_: auto, ip_net: IpNet, port: u16, _auth: AmbientAuthority): !void;
    fn insertIpNetPortAny(_: auto, ip_net: IpNet, _auth: AmbientAuthority): !void;
    fn insertIpNetPortRange(_: auto, ip_net: IpNet, ports_start: u16, ports_end: u16?, _auth: AmbientAuthority): !void;
    fn checkAddr(addr: SocketAddr): !void;
    fn allows(addr: SocketAddr): bool;
    fn clear(_: auto);
}

import { AmbientAuthority } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import { IpAddr, IpNet, Ipv4Addr, Ipv4Net, Ipv6Addr, Ipv6Net, Pool, SocketAddr } from "./net.cp";
export fn ipv4NetContainsSubnet(a: Ipv4Net, b: Ipv4Net): bool;
export fn ipv4NetOverlaps(a: Ipv4Net, b: Ipv4Net): bool;
export fn ipv4Supernet(net: Ipv4Net): Ipv4Net?;
export class Ipv4SubnetPair {
    lower: Ipv4Net,
    upper: Ipv4Net,
}

export fn ipv4SplitSubnets(net: Ipv4Net): Ipv4SubnetPair?;
export fn ipv4HostCapacity(net: Ipv4Net): u64;
export fn formatIpv4Alloc(allocator: std.mem.Allocator, addr: Ipv4Addr): ![]u8;
export fn formatIpv4NetAlloc(allocator: std.mem.Allocator, net: Ipv4Net): ![]u8;
export fn formatSocketAddrAlloc(allocator: std.mem.Allocator, addr: SocketAddr): ![]u8;
export fn parseSocketAddrV4(text: &[]u8): !SocketAddr;
export class PoolConnecter {
    pool: Pool,
    protocol: NetProtocol,
    fn fromPool(allocator: std.mem.Allocator, pool: &Pool, protocol: NetProtocol): !PoolConnecter;
    fn deinit(_: auto);
    fn checkConnect(addr: SocketAddr, proto: NetProtocol): !void;
    fn canConnect(addr: SocketAddr, proto: NetProtocol): bool;
}

export class PoolBinder {
    pool: Pool,
    protocol: NetProtocol,
    allow_ephemeral_port: bool,
    fn fromPool(allocator: std.mem.Allocator, pool: &Pool, protocol: NetProtocol): !PoolBinder;
    fn deinit(_: auto);
    fn setAllowEphemeralPort(_: auto, allow: bool);
    fn checkBind(addr: SocketAddr, proto: NetProtocol): !void;
}

export class PoolBuilder {
    pool: Pool,
    auth: AmbientAuthority,
    fn init(allocator: std.mem.Allocator, auth: AmbientAuthority): PoolBuilder;
    fn allowLoopbackAnyPort(_: auto): !void;
    fn allowSocketV4(_: auto, text: &[]u8): !void;
    fn allowCidrV4PortRange(_: auto, cidr: &[]u8, start_port: u16, end_port: u16?): !void;
    fn build(_: auto): Pool;
}

import { CapIoError } from "./errors.cp";
export class PathComponentIter {
    path: &[]u8,
    pos: usize,
    emitted_root: bool,
    fn init(path: &[]u8): PathComponentIter;
    fn next(_: auto): PathComponent?;
}

export fn containsNullByte(path: &[]u8): bool;
export fn isAbsolutePath(path: &[]u8): bool;
export fn hasTrailingSlash(path: &[]u8): bool;
export fn validateComponent(seg: &[]u8): !void;
export class ResolvedRelPath {
    allocator: std.mem.Allocator,
    normalized: []u8,
    trailing_slash: bool,
    depth: usize,
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
    fn isRoot(): bool;
    fn requiresDir(): bool;
}

export fn resolveBeneathLexical(allocator: std.mem.Allocator, rel_path: &[]u8): !ResolvedRelPath;
export class ParentSplit {
    parent: &[]u8,
    basename: &[]u8,
}

export fn splitParent(norm_rel: &[]u8): !ParentSplit;
export fn joinRootAndRel(allocator: std.mem.Allocator, root_path: &[]u8, rel_path: &[]u8): ![]u8;
export fn resolveSymlinkTargetBeneath(allocator: std.mem.Allocator, current_dir_rel: &[]u8, link_target: &[]u8): !ResolvedRelPath;
export fn isPathBeneathRoot(root_abs: &[]u8, candidate_abs: &[]u8): bool;
export fn stripRootPrefix(allocator: std.mem.Allocator, root_abs: &[]u8, candidate_abs: &[]u8): ![]u8;
export fn pathExtension(path: &[]u8): (&[]u8)?;
export fn pathFileName(path: &[]u8): (&[]u8)?;
import { SystemTime, SystemTimeSpec } from "./time.cp";
export class FileType {
    kind: FileTypeKind,
    fn file(): FileType;
    fn dir(): FileType;
    fn symlink(): FileType;
    fn fromPosixMode(mode: u32): FileType;
    fn isFile(): bool;
    fn isDir(): bool;
    fn isSymlink(): bool;
    fn isBlockDevice(): bool;
    fn isCharDevice(): bool;
    fn isFifo(): bool;
    fn isSocket(): bool;
    fn eql(other: FileType): bool;
}

export class Permissions {
    mode: u32,
    fn fromMode(mode: u32): Permissions;
    fn defaultFile(): Permissions;
    fn defaultDir(): Permissions;
    fn readonly(): bool;
    fn setReadonly(_: auto, readonly_flag: bool);
    fn unixMode(): u32;
    fn setMode(_: auto, mode: u32);
    fn eql(other: Permissions): bool;
}

export class Metadata {
    file_type: FileType,
    len: u64,
    permissions: Permissions,
    modified: SystemTime?,
    accessed: SystemTime?,
    created: SystemTime?,
    dev: u64,
    ino: u64,
    mode: u32,
    nlink: u64,
    uid: u32,
    gid: u32,
    rdev: u64,
    blksize: u64,
    blocks: u64,
    fn fileType(): FileType;
    fn isDir(): bool;
    fn isFile(): bool;
    fn isSymlink(): bool;
    fn size(): u64;
    fn perms(): Permissions;
    fn modifiedTime(): SystemTime?;
    fn accessedTime(): SystemTime?;
    fn createdTime(): SystemTime?;
    fn isSameFile(other: Metadata): bool;
}

export class OpenOptions {
    read: bool,
    write: bool,
    append: bool,
    truncate: bool,
    create: bool,
    create_new: bool,
    follow: FollowSymlinks,
    dir_required: bool,
    sync_flag: bool,
    dsync_flag: bool,
    nonblock_flag: bool,
    mode: u32,
    custom_flags: u32,
    fn init(): OpenOptions;
    fn readOnly(): OpenOptions;
    fn writeCreate(): OpenOptions;
    fn readWriteCreate(): OpenOptions;
    fn setRead(_: auto, v: bool): &mut OpenOptions;
    fn setWrite(_: auto, v: bool): &mut OpenOptions;
    fn setAppend(_: auto, v: bool): &mut OpenOptions;
    fn setTruncate(_: auto, v: bool): &mut OpenOptions;
    fn setCreate(_: auto, v: bool): &mut OpenOptions;
    fn setCreateNew(_: auto, v: bool): &mut OpenOptions;
    fn setFollow(_: auto, policy: FollowSymlinks): &mut OpenOptions;
    fn setDirRequired(_: auto, v: bool): &mut OpenOptions;
    fn setMode(_: auto, mode: u32): &mut OpenOptions;
    fn setSync(_: auto, v: bool): &mut OpenOptions;
    fn setDsync(_: auto, v: bool): &mut OpenOptions;
    fn setNonblock(_: auto, v: bool): &mut OpenOptions;
    fn setCustomFlags(_: auto, flags: u32): &mut OpenOptions;
    fn validate(): bool;
}

export class DirOptions {
    mode: u32,
    fn init(): DirOptions;
    fn setMode(_: auto, mode: u32): &mut DirOptions;
    fn unixMode(): u32;
}

export class DirBuilder {
    recursive: bool,
    options: DirOptions,
    fn init(): DirBuilder;
    fn setRecursive(_: auto, v: bool): &mut DirBuilder;
    fn setMode(_: auto, mode: u32): &mut DirBuilder;
    fn isRecursive(): bool;
    fn unixMode(): u32;
}

export class AccessMode {
    read: bool,
    write: bool,
    execute: bool,
    fn existsOnly(): AccessMode;
    fn readOnly(): AccessMode;
    fn readWrite(): AccessMode;
    fn toPosixMask(): u32;
}

export class FileTimes {
    atime: SystemTimeSpec?,
    mtime: SystemTimeSpec?,
    fn init(): FileTimes;
    fn setAccessed(_: auto, spec: SystemTimeSpec): &mut FileTimes;
    fn setModified(_: auto, spec: SystemTimeSpec): &mut FileTimes;
}

export class DirEntry {
    name: []u8,
    file_type: FileType,
    ino: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn fileName(): &[]u8;
    fn fileType(): FileType;
    fn inode(): u64;
}

export class ReadDir {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(DirEntry),
    index: usize,
    fn init(allocator: std.mem.Allocator): ReadDir;
    fn deinit(_: auto);
    fn append(_: auto, name: &[]u8, file_type: FileType, ino: u64): !void;
    fn next(_: auto): DirEntry?;
    fn len(): usize;
    fn remaining(): usize;
    fn reset(_: auto);
}

import { CapIoError } from "./errors.cp";
import { FileType, Metadata, OpenOptions, Permissions } from "./fs_types.cp";
import { SystemTime, Timespec } from "./time.cp";
export class OFlags {
    bits: u32,
    fn empty(): OFlags;
    fn fromBits(bits: u32): OFlags;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): OFlags;
    fn without(mask: u32): OFlags;
    fn isReadOnly(): bool;
    fn isWriteOnly(): bool;
    fn isReadWrite(): bool;
    fn isCreate(): bool;
    fn isExcl(): bool;
    fn isTrunc(): bool;
    fn isAppend(): bool;
    fn isDirectory(): bool;
    fn isNoFollow(): bool;
    fn isCloexec(): bool;
    fn isPathOnly(): bool;
    fn eql(other: OFlags): bool;
}

export class AtFlags {
    bits: u32,
    fn empty(): AtFlags;
    fn fromBits(bits: u32): AtFlags;
    fn rawBits(): u32;
    fn contains(mask: u32): bool;
    fn with(mask: u32): AtFlags;
}

export class ResolveFlags {
    bits: u64,
    fn empty(): ResolveFlags;
    fn beneathDefault(): ResolveFlags;
    fn strictBeneath(): ResolveFlags;
    fn fromBits(bits: u64): ResolveFlags;
    fn rawBits(): u64;
    fn contains(mask: u64): bool;
    fn with(mask: u64): ResolveFlags;
    fn isBeneath(): bool;
    fn blocksMagicLinks(): bool;
    fn blocksSymlinks(): bool;
}

export class OpenHow {
    flags: u64,
    mode: u64,
    resolve: u64,
    fn init(oflags: OFlags, mode: u32, resolve: ResolveFlags): OpenHow;
    fn isValid(): bool;
}

export class ModeBits {
    bits: u32,
    fn fromBits(bits: u32): ModeBits;
    fn rawBits(): u32;
    fn isOwnerReadable(): bool;
    fn isOwnerWritable(): bool;
    fn isOwnerExecutable(): bool;
    fn isSetUid(): bool;
    fn isSetGid(): bool;
    fn isSticky(): bool;
    fn toPermissions(): Permissions;
}

export fn computeOFlags(opts: OpenOptions): !OFlags;
export class PosixStatRaw {
    dev: u64,
    ino: u64,
    mode: u32,
    nlink: u64,
    uid: u32,
    gid: u32,
    rdev: u64,
    size: i64,
    blksize: i64,
    blocks: i64,
    atime: Timespec,
    mtime: Timespec,
    ctime: Timespec,
    fn toMetadata(): Metadata;
    fn fromZigStat(st: std.posix.Stat): PosixStatRaw;
}

export fn metadataFromZigFileStat(st: std.fs.File.Stat): Metadata;
import { CapIoError } from "./errors.cp";
import { FollowSymlinks, OpenOptions } from "./fs_types.cp";
import { MAX_SYMLINK_EXPANSIONS, PathComponentIter, containsNullByte, hasTrailingSlash, isAbsolutePath, validateComponent } from "./path_sandbox.cp";
export class TraversalFrame {
    allocator: std.mem.Allocator,
    segments: std.ArrayListUnmanaged([]u8),
    trailing_slash: bool,
    fn init(allocator: std.mem.Allocator): TraversalFrame;
    fn deinit(_: auto);
    fn pushSegment(_: auto, seg: &[]u8): !void;
    fn popSegment(_: auto): ([]u8)?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn toRelPath(allocator: std.mem.Allocator): ![]u8;
}

export class ManualResolver {
    allocator: std.mem.Allocator,
    resolved: TraversalFrame,
    pending: std.ArrayListUnmanaged([]u8),
    symlink_count: u32,
    max_symlinks: u32,
    must_be_dir: bool,
    follow_final: FollowSymlinks,
    fn init(allocator: std.mem.Allocator, rel_path: &[]u8, follow_final: FollowSymlinks, max_symlinks: u32): !ManualResolver;
    fn deinit(_: auto);
    fn enqueuePath(_: auto, sub_path: &[]u8): !void;
    fn expandSymlink(_: auto, target: &[]u8): !void;
    fn nextStep(_: auto): !StepResult;
    fn acceptComponent(_: auto, name: []u8): !void;
    fn currentRelPath(allocator: std.mem.Allocator): ![]u8;
    fn depth(): usize;
    fn symlinkExpansions(): u32;
    fn requiresDirectory(): bool;
}

export class ParentOpTarget {
    allocator: std.mem.Allocator,
    parent_rel: []u8,
    basename: []u8,
    trailing_slash: bool,
    fn deinit(_: auto);
    fn parentRel(): &[]u8;
    fn baseName(): &[]u8;
}

export fn prepareParentOp(allocator: std.mem.Allocator, rel_path: &[]u8): !ParentOpTarget;
export fn effectiveDirRequired(opts: OpenOptions, trailing_slash: bool): bool;
import { AmbientAuthority, CapabilityRights } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import { AccessMode, DirOptions, FileTimes, FileType, FollowSymlinks, Metadata, OpenOptions, Permissions, ReadDir } from "./fs_types.cp";
import { ManualResolver, prepareParentOp } from "./manually_open.cp";
import { MAX_SYMLINK_EXPANSIONS, isAbsolutePath, isPathBeneathRoot, stripRootPrefix } from "./path_sandbox.cp";
import { PosixStatRaw, computeOFlags, metadataFromZigFileStat } from "./posix_flags.cp";
import { SystemTime } from "./time.cp";
export class CapDirHandle {
    dir: std.fs.Dir,
    rights: CapabilityRights,
    owned: bool,
    fn openAmbient(path: &[]u8, _auth: AmbientAuthority): !CapDirHandle;
    fn fromStdDir(dir: std.fs.Dir, rights: CapabilityRights): CapDirHandle;
    fn close(_: auto);
    fn fd(): std.posix.fd_t;
    fn rightsMask(): CapabilityRights;
    fn tryCloneWithRights(allowed: CapabilityRights): !CapDirHandle;
    fn tryClone(): !CapDirHandle;
    fn dirMetadata(): !Metadata;
    fn isRootDir(): !bool;
    fn isSameDir(other: CapDirHandle): !bool;
}

export class CapFileHandle {
    file: std.fs.File,
    owned: bool,
    fn fromStdFile(file: std.fs.File): CapFileHandle;
    fn close(_: auto);
    fn fd(): std.posix.fd_t;
    fn read(_: auto, buf: []u8): !usize;
    fn readAll(_: auto, allocator: std.mem.Allocator, max_bytes: usize): ![]u8;
    fn write(_: auto, data: &[]u8): !usize;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn seekTo(_: auto, pos: u64): !void;
    fn syncAll(_: auto): !void;
    fn setLen(_: auto, size: u64): !void;
    fn metadata(): !Metadata;
    fn setPermissions(_: auto, perms: Permissions): !void;
    fn tryClone(): !CapFileHandle;
    fn isReadWrite(): !struct { read: bool, write: bool };
    fn isSameFile(other: CapFileHandle): !bool;
}

export fn mapZigFsError(err: anyerror): CapIoError;
export fn resolvePathBeneathDir(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8, follow_final: FollowSymlinks): ![]u8;
export fn openBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8, opts: OpenOptions): !CapFileHandle;
export fn openDirBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8): !CapDirHandle;
export fn createDirBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8, opts: DirOptions): !void;
export fn removeDirBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8): !void;
export fn removeFileBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8): !void;
export fn renameBeneath(allocator: std.mem.Allocator, old_dir: CapDirHandle, old_path: &[]u8, new_dir: CapDirHandle, new_path: &[]u8): !void;
export fn symlinkBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, original: &[]u8, link_path: &[]u8): !void;
export fn readLinkBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8, allow_escape_target: bool): ![]u8;
export fn hardLinkBeneath(allocator: std.mem.Allocator, old_dir: CapDirHandle, old_path: &[]u8, new_dir: CapDirHandle, new_path: &[]u8): !void;
export fn statBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8, follow: FollowSymlinks): !Metadata;
export fn setPermissionsBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8, perms: Permissions): !void;
export fn readDirBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8): !ReadDir;
export fn canonicalizeBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8): ![]u8;
export fn copyBeneath(allocator: std.mem.Allocator, src_dir: CapDirHandle, src_path: &[]u8, dst_dir: CapDirHandle, dst_path: &[]u8): !u64;
export fn removeDirAllBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8): !void;
export fn createDirAllBeneath(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_path: &[]u8, opts: DirOptions): !void;
import { AmbientAuthority, CapabilityRights, SandboxPolicy } from "./ambient_authority.cp";
import { CapError, CapErrorKind, CapIoError } from "./errors.cp";
import { AccessMode, Advice, DirBuilder, DirEntry, DirOptions, FileTimes, FileType, FollowSymlinks, Metadata, OpenOptions, Permissions, ReadDir } from "./fs_types.cp";
import { CapDirHandle, CapFileHandle, canonicalizeBeneath, copyBeneath, createDirAllBeneath, createDirBeneath, hardLinkBeneath, openBeneath, openDirBeneath, readDirBeneath, readLinkBeneath, removeDirAllBeneath, removeDirBeneath, removeFileBeneath, renameBeneath, resolvePathBeneathDir, setPermissionsBeneath, statBeneath, symlinkBeneath } from "./posix_backend.cp";
import { isAbsolutePath, pathExtension, pathFileName } from "./path_sandbox.cp";
import { SystemTimeSpec } from "./time.cp";
export fn open(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, options: OpenOptions): !CapFileHandle;
export fn openAmbient(allocator: std.mem.Allocator, path: &[]u8, options: OpenOptions, auth: AmbientAuthority): !CapFileHandle;
export fn openDir(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !CapDirHandle;
export fn openAmbientDir(path: &[]u8, auth: AmbientAuthority): !CapDirHandle;
export fn openDirNoFollow(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !CapDirHandle;
export fn createDir(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, options: DirOptions): !void;
export fn createDirAll(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, options: DirOptions): !void;
export fn createDirWithBuilder(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, builder: DirBuilder): !void;
export fn removeDir(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !void;
export fn removeDirAll(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !void;
export fn removeFile(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !void;
export fn rename(allocator: std.mem.Allocator, old_start: CapDirHandle, old_path: &[]u8, new_start: CapDirHandle, new_path: &[]u8): !void;
export fn hardLink(allocator: std.mem.Allocator, old_start: CapDirHandle, old_path: &[]u8, new_start: CapDirHandle, new_path: &[]u8): !void;
export fn symlink(allocator: std.mem.Allocator, original: &[]u8, start_dir: CapDirHandle, link_path: &[]u8): !void;
export fn symlinkContents(allocator: std.mem.Allocator, original: &[]u8, start_dir: CapDirHandle, link_path: &[]u8): !void;
export fn readLink(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): ![]u8;
export fn readLinkContents(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): ![]u8;
export fn canonicalize(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): ![]u8;
export fn copy(allocator: std.mem.Allocator, src_start: CapDirHandle, src_path: &[]u8, dst_start: CapDirHandle, dst_path: &[]u8): !u64;
export fn stat(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, follow: FollowSymlinks): !Metadata;
export fn metadata(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !Metadata;
export fn symlinkMetadata(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !Metadata;
export fn setPermissions(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, perms: Permissions): !void;
export fn readDir(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !ReadDir;
export fn access(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, mode: AccessMode, follow: FollowSymlinks): !void;
export fn exists(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): bool;
export fn tryExists(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): !bool;
export fn isDir(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): bool;
export fn isFile(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): bool;
export fn isSymlink(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8): bool;
export fn readToEnd(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, max_bytes: usize): ![]u8;
export fn writeAll(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, contents: &[]u8): !void;
export fn appendAll(allocator: std.mem.Allocator, start_dir: CapDirHandle, path: &[]u8, contents: &[]u8): !void;
export fn assertSameFile(a: CapFileHandle, b: CapFileHandle): !void;
export class WalkEntry {
    rel_path: []u8,
    file_type: FileType,
    depth: usize,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn relPath(): &[]u8;
    fn fileName(): (&[]u8)?;
    fn extension(): (&[]u8)?;
}

export fn collectTree(allocator: std.mem.Allocator, start_dir: CapDirHandle, rel_root: &[]u8, max_depth: usize): !std.ArrayListUnmanaged(WalkEntry);
export fn freeWalkEntries(allocator: std.mem.Allocator, list: &mut std.ArrayListUnmanaged(WalkEntry));
import { CapIoError } from "./errors.cp";
import { FileType, FollowSymlinks, Metadata, OpenOptions, Permissions } from "./fs_types.cp";
import { CapDirHandle, CapFileHandle, copyBeneath, openBeneath, readDirBeneath, removeFileBeneath, renameBeneath, setPermissionsBeneath, statBeneath } from "./posix_backend.cp";
export class BufferedCapReader {
    allocator: std.mem.Allocator,
    file: CapFileHandle,
    buf: []u8,
    pos: usize,
    filled: usize,
    eof: bool,
    fn init(allocator: std.mem.Allocator, file: CapFileHandle, capacity: usize): !BufferedCapReader;
    fn deinit(_: auto);
    fn fillBuf(_: auto): !&[]u8;
    fn consume(_: auto, amt: usize);
    fn readByte(_: auto): !u8?;
    fn readLineAlloc(_: auto, allocator: std.mem.Allocator, max_line: usize): !([]u8)?;
}

export class BufferedCapWriter {
    allocator: std.mem.Allocator,
    file: CapFileHandle,
    buf: []u8,
    len: usize,
    fn init(allocator: std.mem.Allocator, file: CapFileHandle, capacity: usize): !BufferedCapWriter;
    fn deinit(_: auto);
    fn writeAll(_: auto, data: &[]u8): !void;
    fn writeLine(_: auto, line: &[]u8): !void;
    fn flush(_: auto): !void;
    fn bufferedLen(): usize;
}

export class CopyOptions {
    overwrite: bool,
    preserve_permissions: bool,
    chunk_size: usize,
    max_bytes: u64,
    fn defaultOptions(): CopyOptions;
    fn noOverwrite(): CopyOptions;
}

export class CopyStats {
    bytes_copied: u64,
    chunks: u64,
    preserved_mode: u32?,
}

export fn copyWithOptions(allocator: std.mem.Allocator, src_dir: CapDirHandle, src_path: &[]u8, dst_dir: CapDirHandle, dst_path: &[]u8, opts: CopyOptions): !CopyStats;
export class AtomicFileWriter {
    allocator: std.mem.Allocator,
    dir: CapDirHandle,
    target_path: []u8,
    temp_path: []u8,
    file: CapFileHandle?,
    committed: bool,
    fn begin(allocator: std.mem.Allocator, dir: CapDirHandle, target_path: &[]u8, suffix: &[]u8): !AtomicFileWriter;
    fn writeAll(_: auto, data: &[]u8): !void;
    fn commit(_: auto): !void;
    fn abort(_: auto);
    fn deinit(_: auto);
}

export fn globMatch(pattern: &[]u8, text: &[]u8): bool;
export fn listMatchingEntries(allocator: std.mem.Allocator, dir: CapDirHandle, rel_path: &[]u8, pattern: &[]u8): !std.ArrayListUnmanaged([]u8);
import { CapIoError } from "./errors.cp";
import { containsNullByte, isAbsolutePath, pathExtension, pathFileName } from "./path_sandbox.cp";
export fn validateUtf8Path(raw: &[]u8): !void;
export class Utf8PathBuf {
    allocator: std.mem.Allocator,
    buf: std.ArrayListUnmanaged(u8),
    fn init(allocator: std.mem.Allocator): Utf8PathBuf;
    fn fromSlice(allocator: std.mem.Allocator, text: &[]u8): !Utf8PathBuf;
    fn deinit(_: auto);
    fn asStr(): &[]u8;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isAbsolute(): bool;
    fn isRelative(): bool;
    fn fileName(): (&[]u8)?;
    fn extension(): (&[]u8)?;
    fn fileStem(): (&[]u8)?;
    fn parent(): (&[]u8)?;
    fn push(_: auto, segment: &[]u8): !void;
    fn pop(_: auto): bool;
    fn setFileName(_: auto, new_name: &[]u8): !void;
    fn setExtension(_: auto, ext: &[]u8): !bool;
    fn clone(allocator: std.mem.Allocator): !Utf8PathBuf;
    fn eqlSlice(other: &[]u8): bool;
}

export fn normalizeLexicalAlloc(allocator: std.mem.Allocator, raw: &[]u8): ![]u8;
export fn diffPathsAlloc(allocator: std.mem.Allocator, base: &[]u8, target: &[]u8): ![]u8;
export fn splitSegments(allocator: std.mem.Allocator, path: &[]u8, out: &mut std.ArrayListUnmanaged([]const u8)): !void;
export fn componentDepth(path: &[]u8): usize;
export fn hasExtensionIgnoreCase(path: &[]u8, ext: &[]u8): bool;
import { CapIoError } from "./errors.cp";
export class ByteRangeLock {
    inode: u64,
    owner_id: u64,
    kind: FileLockKind,
    start: u64,
    len: u64,
    fn endOffset(): u64;
    fn overlaps(other: ByteRangeLock): bool;
    fn conflictsWith(other: ByteRangeLock): bool;
}

export class FileLockTable {
    allocator: std.mem.Allocator,
    locks: std.ArrayListUnmanaged(ByteRangeLock),
    fn init(allocator: std.mem.Allocator): FileLockTable;
    fn deinit(_: auto);
    fn count(): usize;
    fn findConflict(candidate: ByteRangeLock): ByteRangeLock?;
    fn tryLock(_: auto, lock: ByteRangeLock): !void;
    fn unlock(_: auto, inode: u64, owner_id: u64, start: u64, len: u64): usize;
    fn releaseAllForOwner(_: auto, owner_id: u64): usize;
}

export class SandboxQuota {
    max_total_bytes: u64,
    max_file_bytes: u64,
    max_entries: u64,
    max_path_depth: u32,
    max_open_fds: u32,
    fn unlimited(): SandboxQuota;
    fn strict(max_total_bytes: u64, max_entries: u64): SandboxQuota;
}

export class QuotaTracker {
    quota: SandboxQuota,
    used_bytes: u64,
    entry_count: u64,
    open_fds: u32,
    fn init(quota: SandboxQuota): QuotaTracker;
    fn checkPathDepth(depth: usize): !void;
    fn checkAndReserveBytes(_: auto, delta_bytes: u64, resulting_file_size: u64): !void;
    fn releaseBytes(_: auto, freed: u64);
    fn checkAndReserveEntry(_: auto): !void;
    fn releaseEntry(_: auto);
    fn checkAndReserveFd(_: auto): !void;
    fn releaseFd(_: auto);
    fn remainingBytes(): u64?;
}

import { CapIoError } from "./errors.cp";
import { FileType, OpenOptions } from "./fs_types.cp";
import { CapDirHandle, openBeneath, readDirBeneath, statBeneath } from "./posix_backend.cp";
export fn fnv1a64(data: &[]u8): u64;
export fn crc32Ieee(data: &[]u8): u32;
export class SnapshotEntry {
    rel_path: []u8,
    file_type: FileType,
    size: u64,
    content_hash: u64,
    mode: u32,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DirSnapshot {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(SnapshotEntry),
    fn init(allocator: std.mem.Allocator): DirSnapshot;
    fn deinit(_: auto);
    fn len(): usize;
    fn find(rel_path: &[]u8): SnapshotEntry?;
    fn capture(allocator: std.mem.Allocator, dir: CapDirHandle, rel_root: &[]u8, hash_files: bool): !DirSnapshot;
}

export class DirDiffItem {
    rel_path: []u8,
    kind: DirDiffKind,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DirDiff {
    allocator: std.mem.Allocator,
    items: std.ArrayListUnmanaged(DirDiffItem),
    fn init(allocator: std.mem.Allocator): DirDiff;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
}

export fn computeDirDiff(allocator: std.mem.Allocator, before: &DirSnapshot, after: &DirSnapshot): !DirDiff;
import { CapIoError } from "./errors.cp";
export class XattrPolicy {
    allow_user: bool,
    allow_trusted: bool,
    allow_security: bool,
    allow_system: bool,
    max_name_len: usize,
    max_value_len: usize,
    max_attrs_per_inode: usize,
    fn unprivilegedDefault(): XattrPolicy;
    fn privileged(): XattrPolicy;
    fn allowsNamespace(ns: XattrNamespace): bool;
    fn validateName(name: &[]u8): !void;
}

export class XattrEntry {
    inode: u64,
    name: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class XattrStore {
    allocator: std.mem.Allocator,
    policy: XattrPolicy,
    entries: std.ArrayListUnmanaged(XattrEntry),
    fn init(allocator: std.mem.Allocator, policy: XattrPolicy): XattrStore;
    fn deinit(_: auto);
    fn findIndex(inode: u64, name: &[]u8): usize?;
    fn countForInode(inode: u64): usize;
    fn set(_: auto, inode: u64, name: &[]u8, value: &[]u8, flags: XattrSetFlags): !void;
    fn get(inode: u64, name: &[]u8): !&[]u8;
    fn remove(_: auto, inode: u64, name: &[]u8): !void;
    fn listNamesAlloc(allocator: std.mem.Allocator, inode: u64): !std.ArrayListUnmanaged([]u8);
    fn purgeInode(_: auto, inode: u64): usize;
}

import { CapIoError } from "./errors.cp";
import { DirDiff, DirDiffKind, DirSnapshot, computeDirDiff } from "./fs_integrity.cp";
import { CapDirHandle } from "./posix_backend.cp";
export class WatchMask {
    bits: u32,
    fn all(): WatchMask;
    fn contentOnly(): WatchMask;
    fn matches(kind: WatchEventKind): bool;
}

export class WatchEvent {
    rel_path: []u8,
    kind: WatchEventKind,
    sequence: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn relPath(): &[]u8;
}

export class CapDirWatcher {
    allocator: std.mem.Allocator,
    dir: CapDirHandle,
    rel_root: []u8,
    mask: WatchMask,
    hash_files: bool,
    baseline: DirSnapshot,
    queue: std.ArrayListUnmanaged(WatchEvent),
    head: usize,
    next_seq: u64,
    fn init(allocator: std.mem.Allocator, dir: CapDirHandle, rel_root: &[]u8, mask: WatchMask, hash_files: bool): !CapDirWatcher;
    fn deinit(_: auto);
    fn pollChanges(_: auto): !usize;
    fn nextEvent(_: auto): WatchEvent?;
    fn pendingCount(): usize;
}

import { CapIoError } from "./errors.cp";
import { DirOptions, OpenOptions } from "./fs_types.cp";
import { CapDirHandle, CapFileHandle, createDirBeneath, openBeneath, openDirBeneath, removeDirAllBeneath, removeFileBeneath } from "./posix_backend.cp";
export class TempNameGenerator {
    state: u64,
    fn init(seed: u64): TempNameGenerator;
    fn fromClock(): TempNameGenerator;
    fn nextU64(_: auto): u64;
    fn nextNameAlloc(_: auto, allocator: std.mem.Allocator, prefix: &[]u8, suffix: &[]u8): ![]u8;
}

export class CapTempFile {
    allocator: std.mem.Allocator,
    parent: CapDirHandle,
    rel_name: []u8,
    file: CapFileHandle,
    persist: bool,
    fn createIn(allocator: std.mem.Allocator, parent: CapDirHandle, prefix: &[]u8, suffix: &[]u8): !CapTempFile;
    fn name(): &[]u8;
    fn fileMut(_: auto): &mut CapFileHandle;
    fn keep(_: auto);
    fn deinit(_: auto);
}

export class CapTempDir {
    allocator: std.mem.Allocator,
    parent: CapDirHandle,
    rel_name: []u8,
    dir: CapDirHandle,
    persist: bool,
    fn createIn(allocator: std.mem.Allocator, parent: CapDirHandle, prefix: &[]u8): !CapTempDir;
    fn name(): &[]u8;
    fn handle(): CapDirHandle;
    fn keep(_: auto);
    fn deinit(_: auto);
}

import { CapIoError } from "./errors.cp";
import { AccessMode, FileType, Metadata, Permissions } from "./fs_types.cp";
export fn formatModeString(file_type: FileType, perms: Permissions): [10]u8;
export fn applyUmask(requested_mode: u32, umask: u32): u32;
export fn applySymbolicMode(current: Permissions, spec: &[]u8): !Permissions;
export class CallerIdentity {
    uid: u32,
    gid: u32,
    supplementary_gids: &[]u32,
    fn root(): CallerIdentity;
    fn user(uid: u32, gid: u32): CallerIdentity;
    fn inGroup(target_gid: u32): bool;
    fn checkAccess(meta: Metadata, req: AccessMode): bool;
}

import { CapIoError } from "./errors.cp";
export class IoSlice {
    ptr: &[]u8,
    fn init(buf: &[]u8): IoSlice;
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn advance(_: auto, n: usize);
}

export class IoSliceMut {
    ptr: []u8,
    fn init(buf: []u8): IoSliceMut;
    fn len(): usize;
    fn asSlice(): []u8;
    fn advance(_: auto, n: usize);
}

export fn totalIoSliceLen(slices: &[]IoSlice): usize;
export fn scatterCopy(src: &[]u8, dsts: []IoSliceMut): usize;
export fn gatherCopy(srcs: &[]IoSlice, dst: []u8): usize;
export class MemoryCursor {
    allocator: std.mem.Allocator,
    data: std.ArrayListUnmanaged(u8),
    pos: u64,
    fn init(allocator: std.mem.Allocator): MemoryCursor;
    fn deinit(_: auto);
    fn len(): u64;
    fn position(): u64;
    fn asSlice(): &[]u8;
    fn seek(_: auto, from_pos: SeekFrom): !u64;
    fn pread(buf: []u8, offset: u64): usize;
    fn read(_: auto, buf: []u8): usize;
    fn pwrite(_: auto, bytes: &[]u8, offset: u64): !usize;
    fn write(_: auto, bytes: &[]u8): !usize;
    fn setLen(_: auto, new_len: u64): !void;
}

export class SparseRegion {
    offset: u64,
    len: u64,
    kind: SparseRegionKind,
}

export fn scanSparseRegions(allocator: std.mem.Allocator, bytes: &[]u8, min_hole_len: usize): !std.ArrayListUnmanaged(SparseRegion);
import { CapIoError } from "./errors.cp";
import { MAX_SYMLINK_EXPANSIONS, containsNullByte, isAbsolutePath } from "./path_sandbox.cp";
import { diffPathsAlloc, normalizeLexicalAlloc } from "./fs_utf8.cp";
export fn classifyPosixSymlinkTarget(target: &[]u8, link_dir_depth: usize): SymlinkSafety;
export fn makeRelativeSymlinkTargetAlloc(allocator: std.mem.Allocator, link_rel_path: &[]u8, dest_rel_path: &[]u8): ![]u8;
export class SymlinkCycleDetector {
    allocator: std.mem.Allocator,
    visited_inodes: std.ArrayListUnmanaged(u64),
    max_hops: u32,
    fn init(allocator: std.mem.Allocator, max_hops: u32): SymlinkCycleDetector;
    fn deinit(_: auto);
    fn visit(_: auto, inode: u64): !void;
    fn hopCount(): usize;
    fn reset(_: auto);
}

import { CapabilityRights } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import { Advice, FileType, OpenOptions } from "./fs_types.cp";
import { OFlags, computeOFlags } from "./posix_flags.cp";
export class FdFlags {
    append: bool,
    dsync: bool,
    nonblock: bool,
    rsync: bool,
    sync: bool,
    fn empty(): FdFlags;
    fn fromOpenOptions(opts: OpenOptions): FdFlags;
    fn toBits(): u16;
    fn fromBits(b: u16): FdFlags;
    fn eql(other: FdFlags): bool;
}

export class FdStat {
    file_type: FileType,
    flags: FdFlags,
    rights_base: CapabilityRights,
    rights_inheriting: CapabilityRights,
    fn canRead(): bool;
    fn canWrite(): bool;
    fn attenuate(_: auto, new_base: CapabilityRights, new_inheriting: CapabilityRights): !void;
}

export class FdTableEntry {
    fd: CapFd,
    stat: FdStat,
    oflags: OFlags,
    preopen_path: ([]u8)?,
    inode_id: u64,
    offset: u64,
    advice: Advice,
    open: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isPreopen(): bool;
    fn isReadable(): bool;
    fn isWritable(): bool;
}

export class CapFdTable {
    allocator: std.mem.Allocator,
    entries: std.AutoHashMapUnmanaged(CapFd, FdTableEntry),
    next_fd: CapFd,
    max_fds: usize,
    total_opened: u64,
    total_closed: u64,
    fn init(allocator: std.mem.Allocator, max_fds: usize): CapFdTable;
    fn deinit(_: auto);
    fn openCount(): usize;
    fn activeLeaks(): u64;
    fn allocFd(_: auto): !CapFd;
    fn addPreopenDir(_: auto, guest_path: &[]u8, inode_id: u64, rights_base: CapabilityRights, rights_inheriting: CapabilityRights): !CapFd;
    fn insertDerived(_: auto, parent_fd: CapFd, inode_id: u64, file_type: FileType, opts: OpenOptions): !CapFd;
    fn reopen(_: auto, fd: CapFd, opts: OpenOptions): !CapFd;
    fn dupWithRights(_: auto, fd: CapFd, allowed: CapabilityRights): !CapFd;
    fn get(fd: CapFd): FdTableEntry?;
    fn getStat(fd: CapFd): !FdStat;
    fn setFlags(_: auto, fd: CapFd, flags: FdFlags): !void;
    fn setAdvice(_: auto, fd: CapFd, advice: Advice): !void;
    fn attenuateRights(_: auto, fd: CapFd, base: CapabilityRights, inheriting: CapabilityRights): !void;
    fn close(_: auto, fd: CapFd): !void;
    fn findPreopen(guest_path: &[]u8): CapFd?;
}

import { CapIoError } from "./errors.cp";
import { FollowSymlinks, OpenOptions } from "./fs_types.cp";
import { MAX_SYMLINK_EXPANSIONS, PathComponentIter, containsNullByte, isAbsolutePath } from "./path_sandbox.cp";
import { OFlags, OpenHow, ResolveFlags, computeOFlags } from "./posix_flags.cp";
export class MountEntry {
    mount_point: []u8,
    fs_type: []u8,
    dev_id: u64,
    read_only: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isProcfs(): bool;
    fn isSysfs(): bool;
}

export class MountTable {
    allocator: std.mem.Allocator,
    mounts: std.ArrayListUnmanaged(MountEntry),
    fn init(allocator: std.mem.Allocator): MountTable;
    fn deinit(_: auto);
    fn addMount(_: auto, mount_point: &[]u8, fs_type: &[]u8, dev_id: u64, read_only: bool): !void;
    fn findMount(abs_path: &[]u8): MountEntry?;
    fn count(): usize;
}

export fn isProcMagicLink(abs_path: &[]u8): bool;
export class ResolutionTraceStep {
    kind: ResolutionStepKind,
    component: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class OpenAt2Evaluation {
    allocator: std.mem.Allocator,
    resolved_rel: []u8,
    effective_how: OpenHow,
    steps: std.ArrayListUnmanaged(ResolutionTraceStep),
    fn deinit(_: auto);
    fn resolvedPath(): &[]u8;
    fn stepCount(): usize;
}

export fn evaluateOpenAt2(allocator: std.mem.Allocator, root_abs: &[]u8, rel_path: &[]u8, opts: OpenOptions, resolve_flags: ResolveFlags, mounts: (&MountTable)?): !OpenAt2Evaluation;
export fn joinStackRel(allocator: std.mem.Allocator, items: &[]&[]u8): ![]u8;
export fn joinStackWithRoot(allocator: std.mem.Allocator, root_abs: &[]u8, items: &[]&[]u8): ![]u8;
import { CapErrorKind, CapIoError } from "./errors.cp";
import { OpenOptions } from "./fs_types.cp";
export class WinPathPrefix {
    kind: WinPrefixKind,
    drive_letter: u8,
    prefix_len: usize,
    fn isAbsolutePrefix(): bool;
    fn isVerbatim(): bool;
}

export fn parseWinPrefix(path: &[]u8): WinPathPrefix;
export fn isWinReservedDeviceName(name: &[]u8): bool;
export fn validateWinComponent(name: &[]u8): !void;
export fn validateWinRelativePath(path: &[]u8): !void;
export class WinOpenParams {
    access_mask: u32,
    share_mode: u32,
    creation_disposition: WinCreationDisposition,
    flags_and_attributes: u32,
    fn fromOpenOptions(opts: OpenOptions): !WinOpenParams;
}

export fn winErrorToCapKind(code: u32): CapErrorKind;
import { CapIoError } from "./errors.cp";
import { FileType, Metadata, OpenOptions, Permissions } from "./fs_types.cp";
import { SystemTime, SystemTimeSpec } from "./time.cp";
import { WinAccessMask, WinCreationDisposition, WinFileAttributes, WinOpenParams, WinShareMode, parseWinPrefix, validateWinRelativePath } from "./win_compat.cp";
export class WinFileTime {
    low_date_time: u32,
    high_date_time: u32,
    fn fromTicks(ticks: u64): WinFileTime;
    fn toTicks(): u64;
    fn fromSystemTime(st: SystemTime): WinFileTime;
    fn toSystemTime(): SystemTime;
    fn eql(other: WinFileTime): bool;
}

export class WinFileTypeExt {
    attributes: u32,
    reparse_tag: u32,
    fn init(attributes: u32, reparse_tag: u32): WinFileTypeExt;
    fn isSymlinkDir(): bool;
    fn isSymlinkFile(): bool;
    fn isMountPoint(): bool;
    fn toFileType(): FileType;
}

export class WinMetadataExt {
    file_attributes: u32,
    creation_time: WinFileTime,
    last_access_time: WinFileTime,
    last_write_time: WinFileTime,
    file_size: u64,
    volume_serial_number: u32?,
    number_of_links: u32?,
    file_index: u64?,
    reparse_tag: u32,
    fn fileAttributes(): u32;
    fn creationTimeTicks(): u64;
    fn lastAccessTimeTicks(): u64;
    fn lastWriteTimeTicks(): u64;
    fn isSameFile(other: WinMetadataExt): bool;
    fn toMetadata(): Metadata;
}

export class WinOpenOptionsExt {
    base: OpenOptions,
    access_mode_override: u32?,
    share_mode: u32,
    custom_flags: u32,
    attributes: u32,
    security_qos_flags: u32,
    fn init(base: OpenOptions): WinOpenOptionsExt;
    fn setAccessMode(_: auto, mode: u32): &mut WinOpenOptionsExt;
    fn setShareMode(_: auto, mode: u32): &mut WinOpenOptionsExt;
    fn setCustomFlags(_: auto, flags: u32): &mut WinOpenOptionsExt;
    fn setAttributes(_: auto, attrs: u32): &mut WinOpenOptionsExt;
    fn setSecurityQosFlags(_: auto, qos: u32): &mut WinOpenOptionsExt;
    fn buildParams(): !WinOpenParams;
}

export class WinCreateFileAtRequest {
    rel_path: &[]u8,
    params: WinOpenParams,
    allow_reparse: bool,
    fn prepare(rel_path: &[]u8, ext: WinOpenOptionsExt): !WinCreateFileAtRequest;
    fn requiresBackupSemantics(): bool;
    fn opensReparsePoint(): bool;
}

export fn winFileTimeFromSpec(spec: SystemTimeSpec, current_now: SystemTime): WinFileTime;
export fn stripWinVerbatimPrefix(path: &[]u8): &[]u8;
import { CapErrorKind, CapIoError } from "./errors.cp";
import { FileType } from "./fs_types.cp";
import { WinFileAttributes, WinPrefixKind, isWinReservedDeviceName, parseWinPrefix, validateWinComponent } from "./win_compat.cp";
import { WinFileTime, WinFileTypeExt, WinReparseTag } from "./win_fs_ext.cp";
export fn ntStatusToCapKind(status: u32): CapErrorKind;
export fn classifyWinSymlinkTarget(target: &[]u8, dir_depth: usize): WinSymlinkTargetKind;
export fn normalizeWinRelPathAlloc(allocator: std.mem.Allocator, raw_path: &[]u8): ![]u8;
export class WinFindData {
    file_attributes: u32,
    creation_time: WinFileTime,
    last_access_time: WinFileTime,
    last_write_time: WinFileTime,
    file_size: u64,
    reparse_tag: u32,
    file_name: []u8,
    fn init(allocator: std.mem.Allocator, name: &[]u8, attrs: u32, reparse_tag: u32, file_size: u64): !WinFindData;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn fileType(): FileType;
    fn isDotOrDotDot(): bool;
    fn isHidden(): bool;
    fn isSystem(): bool;
}

import { CapabilityRights, SandboxPolicy } from "./ambient_authority.cp";
import { CapIoError } from "./errors.cp";
import { DirOptions, FileType, FollowSymlinks, Metadata, OpenOptions, Permissions, ReadDir } from "./fs_types.cp";
import { ManualResolver, prepareParentOp } from "./manually_open.cp";
import { MAX_SYMLINK_EXPANSIONS, isAbsolutePath } from "./path_sandbox.cp";
import { SystemTime } from "./time.cp";
export class VfsDirChild {
    name: []u8,
    inode: VfsInodeId,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class VfsInode {
    id: VfsInodeId,
    kind: VfsNodeKind,
    mode: u32,
    nlink: u64,
    uid: u32,
    gid: u32,
    created: SystemTime,
    modified: SystemTime,
    accessed: SystemTime,
    data: std.ArrayListUnmanaged(u8),
    children: std.ArrayListUnmanaged(VfsDirChild),
    symlink_target: ([]u8)?,
    fn initFile(id: VfsInodeId, mode: u32, now: SystemTime): VfsInode;
    fn initDir(id: VfsInodeId, mode: u32, now: SystemTime): VfsInode;
    fn initSymlink(allocator: std.mem.Allocator, id: VfsInodeId, target: &[]u8, now: SystemTime): !VfsInode;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn fileType(): FileType;
    fn toMetadata(): Metadata;
    fn findChild(name: &[]u8): VfsInodeId?;
    fn findChildIndex(name: &[]u8): usize?;
}

export class VfsCapDir {
    root_inode: VfsInodeId,
    rights: CapabilityRights,
    fn attenuate(allowed: CapabilityRights): VfsCapDir;
}

export class VfsFileCursor {
    inode: VfsInodeId,
    offset: usize,
    can_read: bool,
    can_write: bool,
    append_mode: bool,
}

export class MemoryCapFs {
    allocator: std.mem.Allocator,
    inodes: std.AutoHashMapUnmanaged(VfsInodeId, VfsInode),
    next_inode: VfsInodeId,
    root_inode: VfsInodeId,
    current_time: SystemTime,
    policy: SandboxPolicy,
    fn init(allocator: std.mem.Allocator): !MemoryCapFs;
    fn deinit(_: auto);
    fn rootCap(): VfsCapDir;
    fn setPolicy(_: auto, policy: SandboxPolicy);
    fn setClock(_: auto, now: SystemTime);
    fn inodeCount(): usize;
    fn allocInodeId(_: auto): VfsInodeId;
    fn lookupChild(dir_id: VfsInodeId, name: &[]u8): !VfsInodeId;
    fn resolveInode(_: auto, cap: VfsCapDir, rel_path: &[]u8, follow_final: FollowSymlinks): !VfsInodeId;
    fn openDir(_: auto, cap: VfsCapDir, rel_path: &[]u8): !VfsCapDir;
    fn createDir(_: auto, cap: VfsCapDir, rel_path: &[]u8, opts: DirOptions): !void;
    fn createDirAll(_: auto, cap: VfsCapDir, rel_path: &[]u8, opts: DirOptions): !void;
    fn writeFile(_: auto, cap: VfsCapDir, rel_path: &[]u8, contents: &[]u8): !void;
    fn readFile(_: auto, allocator: std.mem.Allocator, cap: VfsCapDir, rel_path: &[]u8): ![]u8;
    fn createSymlink(_: auto, cap: VfsCapDir, target_path: &[]u8, link_path: &[]u8): !void;
    fn injectRawSymlinkForTest(_: auto, cap: VfsCapDir, raw_target: &[]u8, link_path: &[]u8): !void;
    fn hardLink(_: auto, cap: VfsCapDir, src_path: &[]u8, dst_path: &[]u8): !void;
    fn removeFile(_: auto, cap: VfsCapDir, rel_path: &[]u8): !void;
    fn removeDir(_: auto, cap: VfsCapDir, rel_path: &[]u8): !void;
    fn stat(_: auto, cap: VfsCapDir, rel_path: &[]u8, follow: FollowSymlinks): !Metadata;
    fn readDir(_: auto, allocator: std.mem.Allocator, cap: VfsCapDir, rel_path: &[]u8): !ReadDir;
}

