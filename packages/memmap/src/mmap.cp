// Mmap, MmapMut, and MmapOptions high-level APIs matching crates.io/memmap 0.7.0.
const std = @import("std");
import { MmapError, Advice } from "./error.cp";
import { MmapInner, RawFd, getFdSize, openReadOnly, openReadWrite, closeFd } from "./unix.cp";

/// An immutable memory-mapped buffer backed by a file or anonymous memory.
pub const Mmap = struct {
    inner: MmapInner,

    /// Creates a read-only memory map backed by an open file descriptor.
    pub static fn map(fd: RawFd): !Mmap {
        let opts = MmapOptions.new();
        return opts.map(fd);
    }

    /// Convenience helper: opens `path` read-only, maps its full contents, and closes the fd.
    pub static fn mapPath(path: []const u8): !Mmap {
        let opts = MmapOptions.new();
        return opts.mapPath(path);
    }

    /// Transitions this read-only memory map into a writable `MmapMut` via `mprotect`.
    /// Consumes and invalidates this `Mmap` handle.
    pub fn makeMut(*_): !MmapMut {
        _.inner.makeMut()?;
        const moved = _.inner;
        _.inner.base_ptr = null;
        _.inner.mapped_len = 0;
        _.inner.offset_in_page = 0;
        _.inner.user_len = 0;
        return MmapMut { inner: moved };
    }

    /// Returns the mapped buffer as an immutable byte slice.
    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    /// Returns the raw const pointer to the mapped buffer.
    pub fn ptr(): [*]const u8 {
        return _.inner.ptr();
    }

    /// Returns the length of the mapped buffer in bytes.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if the mapped buffer has zero length.
    pub fn isEmpty(): bool {
        return _.inner.len() == 0;
    }

    /// Applies an `madvise(2)` hint to the entire mapping.
    pub fn advise(advice: Advice): !void {
        return _.inner.adviseRange(0, _.inner.len(), advice);
    }

    /// Applies an `madvise(2)` hint to `[offset, offset + length)`.
    pub fn adviseRange(offset: usize, length: usize, advice: Advice): !void {
        return _.inner.adviseRange(offset, length, advice);
    }

    /// Locks mapped pages in physical memory (`mlock`).
    pub fn lock(): !void {
        return _.inner.lock();
    }

    /// Unlocks mapped pages (`munlock`).
    pub fn unlock(): !void {
        return _.inner.unlock();
    }

    /// Formats a Rust-style debug summary: `Mmap { ptr: 0x..., len: N }`.
    pub fn formatDebug(buf: []u8): ![]const u8 {
        const addr: usize = if (_.inner.isMapped()) @intFromPtr(_.inner.ptr()) else 0;
        return std.fmt.bufPrint(buf, "Mmap {{ ptr: 0x{x}, len: {d} }}", .{ addr, _.len() });
    }

    /// Unmaps the memory region.
    pub fn deinit(*_) {
        _.inner.deinit();
    }
};

/// A mutable memory-mapped buffer backed by a file or anonymous memory.
pub const MmapMut = struct {
    inner: MmapInner,

    /// Creates a writable memory map backed by an open file descriptor.
    pub static fn mapMut(fd: RawFd): !MmapMut {
        let opts = MmapOptions.new();
        return opts.mapMut(fd);
    }

    /// Creates an anonymous writable memory map of `length` bytes.
    pub static fn mapAnon(length: usize): !MmapMut {
        let opts = MmapOptions.new();
        * = opts.len(length);
        return opts.mapAnon();
    }

    /// Convenience helper: opens `path` read-write, maps it, and closes the fd.
    pub static fn mapPathMut(path: []const u8): !MmapMut {
        let opts = MmapOptions.new();
        return opts.mapPathMut(path);
    }

    /// Synchronously flushes all outstanding modifications to disk.
    pub fn flush(): !void {
        return _.inner.flush(0, _.inner.len());
    }

    /// Asynchronously flushes all outstanding modifications to disk.
    pub fn flushAsync(): !void {
        return _.inner.flushAsync(0, _.inner.len());
    }

    /// Synchronously flushes modifications in `[offset, offset + len)` to disk.
    pub fn flushRange(offset: usize, length: usize): !void {
        return _.inner.flush(offset, length);
    }

    /// Asynchronously flushes modifications in `[offset, offset + len)` to disk.
    pub fn flushAsyncRange(offset: usize, length: usize): !void {
        return _.inner.flushAsync(offset, length);
    }

    /// Transitions this mutable memory map into a read-only `Mmap` via `mprotect`.
    pub fn makeReadOnly(*_): !Mmap {
        _.inner.makeReadOnly()?;
        const moved = _.inner;
        _.inner.base_ptr = null;
        _.inner.mapped_len = 0;
        _.inner.offset_in_page = 0;
        _.inner.user_len = 0;
        return Mmap { inner: moved };
    }

    /// Transitions this mutable memory map into a readable + executable `Mmap` via `mprotect`.
    pub fn makeExec(*_): !Mmap {
        _.inner.makeExec()?;
        const moved = _.inner;
        _.inner.base_ptr = null;
        _.inner.mapped_len = 0;
        _.inner.offset_in_page = 0;
        _.inner.user_len = 0;
        return Mmap { inner: moved };
    }

    /// Returns the mapped buffer as an immutable byte slice.
    pub fn asSlice(): []const u8 {
        return _.inner.asSlice();
    }

    /// Returns the mapped buffer as a mutable byte slice.
    pub fn asMutSlice(*_): []u8 {
        return _.inner.asMutSlice();
    }

    /// Copies bytes from `src` into the start of the mapped buffer.
    pub fn copyFromSlice(*_, src: []const u8): !void {
        if (src.len > _.inner.len()) return error.OutOfBounds;
        const dst = _.asMutSlice();
        @memcpy(dst[0..src.len], src);
    }

    /// Returns the raw const pointer to the mapped buffer.
    pub fn ptr(): [*]const u8 {
        return _.inner.ptr();
    }

    /// Returns the raw mutable pointer to the mapped buffer.
    pub fn mutPtr(*_): [*]u8 {
        return _.inner.mutPtr();
    }

    /// Returns the length of the mapped buffer in bytes.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns `true` if the mapped buffer has zero length.
    pub fn isEmpty(): bool {
        return _.inner.len() == 0;
    }

    /// Applies an `madvise(2)` hint to the entire mutable mapping.
    pub fn advise(advice: Advice): !void {
        return _.inner.adviseRange(0, _.inner.len(), advice);
    }

    /// Applies an `madvise(2)` hint to `[offset, offset + length)`.
    pub fn adviseRange(offset: usize, length: usize, advice: Advice): !void {
        return _.inner.adviseRange(offset, length, advice);
    }

    /// Locks mapped pages in physical memory (`mlock`).
    pub fn lock(): !void {
        return _.inner.lock();
    }

    /// Unlocks mapped pages (`munlock`).
    pub fn unlock(): !void {
        return _.inner.unlock();
    }

    /// Formats a Rust-style debug summary: `MmapMut { ptr: 0x..., len: N }`.
    pub fn formatDebug(buf: []u8): ![]const u8 {
        const addr: usize = if (_.inner.isMapped()) @intFromPtr(_.inner.ptr()) else 0;
        return std.fmt.bufPrint(buf, "MmapMut {{ ptr: 0x{x}, len: {d} }}", .{ addr, _.len() });
    }

    /// Unmaps the memory region.
    pub fn deinit(*_) {
        _.inner.deinit();
    }
};

/// Builder for configuring and creating file-backed or anonymous memory maps.
pub const MmapOptions = struct {
    offset_val: u64,
    len_val: usize?,
    stack_val: bool,
    populate_val: bool,

    pub static fn new(): MmapOptions {
        return MmapOptions.default();
    }

    pub static fn default(): MmapOptions {
        return MmapOptions {
            offset_val: 0,
            len_val: null,
            stack_val: false,
            populate_val: false,
        };
    }

    /// Sets the starting byte offset within the file (ignored for anonymous maps).
    pub fn offset(*_, off: u64): *MmapOptions {
        _.offset_val = off;
        return _;
    }

    /// Sets the byte length of the memory map (mandatory for anonymous maps).
    pub fn len(*_, length: usize): *MmapOptions {
        _.len_val = length;
        return _;
    }

    /// Configures an anonymous memory map with `MAP_STACK`.
    pub fn stack(*_): *MmapOptions {
        _.stack_val = true;
        return _;
    }

    /// Requests eager page-table population (`MAP_POPULATE` on Linux).
    pub fn populate(*_): *MmapOptions {
        _.populate_val = true;
        return _;
    }

    fn resolveLen(fd: RawFd): !usize {
        if (l := _.len_val) {
            return l;
        }
        const file_size = getFdSize(fd)?;
        if (_.offset_val > file_size) return error.OffsetExceedsFileSize;
        const rem = file_size - _.offset_val;
        if (rem > @as(u64, std.math.maxInt(usize))) {
            return error.LengthOverflow;
        }
        return @intCast(rem);
    }

    /// Creates a read-only file-backed `Mmap`.
    pub fn map(fd: RawFd): !Mmap {
        const length = _.resolveLen(fd)?;
        const inner = MmapInner.map(length, fd, _.offset_val, _.populate_val)?;
        return Mmap { inner: inner };
    }

    /// Creates a readable and executable file-backed `Mmap`.
    pub fn mapExec(fd: RawFd): !Mmap {
        const length = _.resolveLen(fd)?;
        const inner = MmapInner.mapExec(length, fd, _.offset_val, _.populate_val)?;
        return Mmap { inner: inner };
    }

    /// Creates a writable file-backed `MmapMut`.
    pub fn mapMut(fd: RawFd): !MmapMut {
        const length = _.resolveLen(fd)?;
        const inner = MmapInner.mapMut(length, fd, _.offset_val, _.populate_val)?;
        return MmapMut { inner: inner };
    }

    /// Creates a copy-on-write file-backed `MmapMut`.
    pub fn mapCopy(fd: RawFd): !MmapMut {
        const length = _.resolveLen(fd)?;
        const inner = MmapInner.mapCopy(length, fd, _.offset_val, _.populate_val)?;
        return MmapMut { inner: inner };
    }

    /// Creates an anonymous writable `MmapMut`.
    pub fn mapAnon(): !MmapMut {
        const length = _.len_val orelse 0;
        const inner = MmapInner.mapAnon(length, _.stack_val, _.populate_val)?;
        return MmapMut { inner: inner };
    }

    /// Opens `path` read-only, creates a read-only `Mmap`, and closes the fd.
    pub fn mapPath(path: []const u8): !Mmap {
        const fd = openReadOnly(path)?;
        defer closeFd(fd);
        return _.map(fd);
    }

    /// Opens `path` read-write, creates a writable `MmapMut`, and closes the fd.
    pub fn mapPathMut(path: []const u8): !MmapMut {
        const fd = openReadWrite(path)?;
        defer closeFd(fd);
        return _.mapMut(fd);
    }

    /// Opens `path` read-only, creates a copy-on-write `MmapMut`, and closes the fd.
    pub fn mapPathCopy(path: []const u8): !MmapMut {
        const fd = openReadOnly(path)?;
        defer closeFd(fd);
        return _.mapCopy(fd);
    }
};
