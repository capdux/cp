// packages/gix-fs/src/snapshot.cp — Modification-time tracked file snapshots (mirrors gix_fs::snapshot)

const std = @import("std");

/// Read the modification time (nanoseconds since UNIX epoch) of `path`, or `null` if absent.
pub fn fileMtimeNanos(alloc: std.mem.Allocator, path: string): i128? {
    const zpath = alloc.dupeZ(u8, path) catch return null;
    defer alloc.free(zpath);
    let st: std.posix.Stat = undefined;
    if (std.posix.system.stat(zpath.ptr, &st) != 0) return null;
    const mtime = st.mtime();
    return @as(i128, mtime.sec) * 1_000_000_000 + @as(i128, mtime.nsec);
}

/// A value paired with the file modification timestamp at which it was loaded (`gix_fs::FileSnapshot<T>`).
pub struct FileSnapshot<T> {
    pub value: T;
    pub modified_ns: i128 = 0;

    /// Create a synthetic snapshot from `value` not linked to a file on disk (`modified_ns = 0`).
    pub static fn new(value: T): FileSnapshot<T> {
        return FileSnapshot<T> { value: value, modified_ns: 0 };
    }

    /// Create a snapshot with an explicit modification timestamp in nanoseconds.
    pub static fn withModified(value: T, modified_ns: i128): FileSnapshot<T> {
        return FileSnapshot<T> { value: value, modified_ns: modified_ns };
    }

    pub fn deref(*_): *const T {
        return &_.value;
    }

    pub fn derefMut(*_): *T {
        return &_.value;
    }

    pub fn intoInner(): T {
        return _.value;
    }
}

/// Mutable container managing an optional `FileSnapshot<T>` that reloads when on-disk mtime advances.
/// Mirrors `gix_fs::SharedFileSnapshotMut<T>`.
pub struct SharedFileSnapshotMut<T> {
    snapshot: FileSnapshot<T>? = null;

    pub static fn new(): SharedFileSnapshotMut<T> {
        return SharedFileSnapshotMut<T> { snapshot: null };
    }

    pub fn isLoaded(): bool {
        return _.snapshot != null;
    }

    pub fn get(*_): *const FileSnapshot<T>? {
        return &_.snapshot;
    }

    /// Forcefully replace the cached snapshot (or clear it if `next_val == null`).
    pub fn forceRefresh(*_, next_val: FileSnapshot<T>?) {
        _.snapshot = next_val;
    }

    /// Check whether a reload is required given `current_mtime_ns`.
    /// Returns `true` if `current_mtime_ns` is present and either no snapshot is cached
    /// or `current_mtime_ns > cached.modified_ns`.
    /// Clears the cached snapshot if `current_mtime_ns == null`.
    pub fn needsReload(*_, current_mtime_ns: i128?): bool {
        if (mtime := current_mtime_ns) {
            if (snap := _.snapshot) {
                return snap.modified_ns < mtime;
            }
            return true;
        }
        _.snapshot = null;
        return false;
    }

    /// Update the cached snapshot if `current_mtime_ns` is newer than cached,
    /// calling `loader(ctx)` only when a reload is needed.
    pub fn recentSnapshot(
        *_,
        current_mtime_ns: i128?,
        ctx: anytype,
        comptime loader: fn (@TypeOf(ctx)) T?,
    ): FileSnapshot<T>? {
        const mtime = current_mtime_ns orelse {
            _.snapshot = null;
            return null;
        };
        if (snap := _.snapshot) {
            if (snap.modified_ns >= mtime) {
                return snap;
            }
        }
        if (loaded := loader(ctx)) {
            _.snapshot = FileSnapshot<T>.withModified(loaded, mtime);
            return _.snapshot;
        }
        _.snapshot = null;
        return null;
    }
}
