// Core types for gix-worktree-state checkout engine.
const std = @import("std");
import { isValidUtf8 } from "cap:utf8";

pub const FLAG_SKIP_WORKTREE: u32 = 1 << 14;
pub const FLAG_EXTENDED: u32 = 1 << 13;
pub const FLAG_INTENT_TO_ADD: u32 = 1 << 12;

/// Entry mode matching Git index entry modes.
pub enum EntryMode: u8 {
    File,
    FileExecutable,
    Symlink,
    Dir,
    Commit,

    pub fn toUnixMode(): u32 {
        return switch (_) {
            EntryMode.File => 0o100644,
            EntryMode.FileExecutable => 0o100755,
            EntryMode.Symlink => 0o120000,
            EntryMode.Dir => 0o040000,
            EntryMode.Commit => 0o160000,
        };
    }

    pub static fn fromUnixMode(mode: u32): EntryMode {
        const masked = mode & 0o170000;
        if (masked == 0o120000) return EntryMode.Symlink;
        if (masked == 0o040000) return EntryMode.Dir;
        if (masked == 0o160000) return EntryMode.Commit;
        if ((mode & 0o111) != 0) return EntryMode.FileExecutable;
        return EntryMode.File;
    }

    pub fn isRegularFile(): bool {
        return _ == EntryMode.File || _ == EntryMode.FileExecutable;
    }
}

/// Filesystem capabilities controlling checkout behavior.
pub struct FsCapabilities {
    symlink: bool,
    executable_bit: bool,
    ignore_case: bool,
    precompose_unicode: bool,

    pub static fn defaultCapabilities(): FsCapabilities {
        return FsCapabilities { symlink: true, executable_bit: true, ignore_case: false, precompose_unicode: false };
    }
}

/// Path component validation options.
pub struct ValidateOptions {
    protect_windows: bool,
    protect_hfs: bool,
    protect_ntfs: bool,

    pub static fn defaultOptions(): ValidateOptions {
        return ValidateOptions { protect_windows: false, protect_hfs: false, protect_ntfs: false };
    }
}

/// Stat comparison options for freshness checks.
pub struct StatOptions {
    check_stat: bool,
    use_nsec: bool,
    use_stdev: bool,
    trust_ctime: bool,

    pub static fn defaultOptions(): StatOptions {
        return StatOptions { check_stat: true, use_nsec: false, use_stdev: true, trust_ctime: true };
    }
}

/// Filter process delay capability mode.
pub enum FilterDelayMode: u8 {
    Allow,
    Forbid,
}

/// Filesystem stat metadata captured for an index entry after checkout.
pub struct EntryStat {
    mtime_secs: i64,
    mtime_nsecs: u32,
    ctime_secs: i64,
    ctime_nsecs: u32,
    size: u32,
    uid: u32,
    gid: u32,
    ino: u32,
    dev: u32,

    pub static fn zero(): EntryStat {
        return EntryStat { mtime_secs: 0, mtime_nsecs: 0, ctime_secs: 0, ctime_nsecs: 0, size: 0, uid: 0, gid: 0, ino: 0, dev: 0 };
    }

    pub static fn fromSize(sz: usize): EntryStat {
        return EntryStat { mtime_secs: 0, mtime_nsecs: 0, ctime_secs: 0, ctime_nsecs: 0, size: @truncate(sz), uid: 0, gid: 0, ino: 0, dev: 0 };
    }
}

/// An entry in a Git index state to be checked out.
pub struct IndexEntry {
    path: []const u8,
    oid: []const u8,
    mode: EntryMode,
    flags: u32,
    stat: EntryStat,

    pub static fn init(path: []const u8, oid: []const u8, mode: EntryMode): IndexEntry {
        return IndexEntry { path: path, oid: oid, mode: mode, flags: 0, stat: EntryStat.zero() };
    }

    pub fn isSkipWorktree(): bool { return (_.flags & FLAG_SKIP_WORKTREE) != 0; }
}

/// In-memory index state holding entries to check out.
pub struct IndexState {
    entries: std.ArrayListUnmanaged(IndexEntry),

    pub static fn init(): IndexState { return IndexState { entries: .empty }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.entries.deinit(alloc); }
    pub fn addEntry(*_, alloc: std.mem.Allocator, entry: IndexEntry): !void { try _.entries.append(alloc, entry); }
    pub fn len(): usize { return _.entries.items.len; }
}

/// In-memory object database for resolving blob contents by OID.
pub struct ObjectStore {
    blobs: std.StringHashMapUnmanaged([]const u8),

    pub static fn init(): ObjectStore { return ObjectStore { blobs: .empty }; }
    pub fn deinit(*_, alloc: std.mem.Allocator) { _.blobs.deinit(alloc); }
    pub fn insertBlob(*_, alloc: std.mem.Allocator, oid: []const u8, data: []const u8): !void { try _.blobs.put(alloc, oid, data); }
    pub fn findBlob(oid: []const u8): ([]const u8)? { return _.blobs.get(oid); }
}

/// Kind of collision error encountered on disk.
pub enum CollisionKind: u8 {
    AlreadyExists,
    IsADirectory,
    NotADirectory,
    PermissionDenied,
    Other,
}

/// Information about a path that failed to checkout as something else was already present.
pub struct Collision {
    path: []u8,
    error_kind: CollisionKind,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
    }
}

/// A path that encountered a non-collision error during checkout.
pub struct ErrorRecord {
    path: []u8,
    message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.message); }
    }
}

/// Result of converting blob bytes through the filter pipeline.
pub enum FilterOutcomeKind: u8 {
    Unchanged,
    Transformed,
    Delayed,
}

pub struct FilterResult {
    kind: FilterOutcomeKind,
    data: []const u8,
    owned: bool,
    delay_key: []const u8,
}

/// Delayed item queued by a filter driver for deferred retrieval.
pub struct DelayedDriverItem {
    key: []const u8,
    rela_path: []const u8,
    content: []const u8,
}

/// Pluggable filter pipeline supporting smudge transformations and delayed filter streams.
pub struct FilterPipeline {
    crlf_to_lf: bool,
    lf_to_crlf: bool,
    delay_prefix: ([]const u8)?,
    delay_key: []const u8,
    delayed_items: std.ArrayListUnmanaged(DelayedDriverItem),
    extra_unknown_delayed: std.ArrayListUnmanaged([]const u8),
    drop_delayed_paths: bool,
    shutdown_called: bool,

    pub static fn init(): FilterPipeline {
        return FilterPipeline {
            crlf_to_lf: false,
            lf_to_crlf: false,
            delay_prefix: null,
            delay_key: "default-driver",
            delayed_items: .empty,
            extra_unknown_delayed: .empty,
            drop_delayed_paths: false,
            shutdown_called: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.delayed_items.deinit(alloc);
        _.extra_unknown_delayed.deinit(alloc);
    }

    pub fn convertToWorktree(
        *_,
        alloc: std.mem.Allocator,
        data: []const u8,
        entry_path: []const u8,
        can_delay: FilterDelayMode,
    ): !FilterResult {
        if (can_delay == FilterDelayMode.Allow) {
            if (prefix := _.delay_prefix) {
                if (std.mem.startsWith(u8, entry_path, prefix)) {
                    if (!_.drop_delayed_paths) {
                        try _.delayed_items.append(alloc, DelayedDriverItem {
                            key: _.delay_key,
                            rela_path: entry_path,
                            content: data,
                        });
                    }
                    return FilterResult {
                        kind: FilterOutcomeKind.Delayed,
                        data: "",
                        owned: false,
                        delay_key: _.delay_key,
                    };
                }
            }
        }

        if (_.lf_to_crlf) {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            let i: usize = 0;
            while (i < data.len) {
                if (data[i] == '\n' && (i == 0 || data[i - 1] != '\r')) {
                    try out.append(alloc, '\r');
                }
                try out.append(alloc, data[i]);
                i += 1;
            }
            return FilterResult {
                kind: FilterOutcomeKind.Transformed,
                data: try out.toOwnedSlice(alloc),
                owned: true,
                delay_key: "",
            };
        }

        if (_.crlf_to_lf) {
            let out: std.ArrayListUnmanaged(u8) = .empty;
            errdefer out.deinit(alloc);
            let i: usize = 0;
            while (i < data.len) {
                if (data[i] == '\r' && i + 1 < data.len && data[i + 1] == '\n') {
                    i += 1;
                    continue;
                }
                try out.append(alloc, data[i]);
                i += 1;
            }
            return FilterResult {
                kind: FilterOutcomeKind.Transformed,
                data: try out.toOwnedSlice(alloc),
                owned: true,
                delay_key: "",
            };
        }

        return FilterResult {
            kind: FilterOutcomeKind.Unchanged,
            data: data,
            owned: false,
            delay_key: "",
        };
    }

    pub fn shutdown(*_) {
        _.shutdown_called = true;
    }
}

/// The outcome of checking out an entire index.
pub struct Outcome {
    files_updated: usize,
    bytes_written: u64,
    collisions: std.ArrayListUnmanaged(Collision),
    errors: std.ArrayListUnmanaged(ErrorRecord),
    delayed_paths_unknown: std.ArrayListUnmanaged([]u8),
    delayed_paths_unprocessed: std.ArrayListUnmanaged([]u8),

    pub static fn init(): Outcome {
        return Outcome {
            files_updated: 0, bytes_written: 0,
            collisions: .empty, errors: .empty,
            delayed_paths_unknown: .empty, delayed_paths_unprocessed: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*c of _.collisions.items) c.deinit(alloc);
        _.collisions.deinit(alloc);
        for (*e of _.errors.items) e.deinit(alloc);
        _.errors.deinit(alloc);
        for (p of _.delayed_paths_unknown.items) unsafe { alloc.free(p); }
        _.delayed_paths_unknown.deinit(alloc);
        for (p of _.delayed_paths_unprocessed.items) unsafe { alloc.free(p); }
        _.delayed_paths_unprocessed.deinit(alloc);
    }
}

/// Options to further configure the checkout operation.
pub struct Options {
    fs: FsCapabilities,
    validate: ValidateOptions,
    thread_limit: usize?,
    destination_is_initially_empty: bool,
    overwrite_existing: bool,
    keep_going: bool,
    stat_options: StatOptions,
    filter_process_delay: FilterDelayMode,

    pub static fn defaultOptions(): Options {
        return Options {
            fs: FsCapabilities.defaultCapabilities(),
            validate: ValidateOptions.defaultOptions(),
            thread_limit: null,
            destination_is_initially_empty: false,
            overwrite_existing: false,
            keep_going: false,
            stat_options: StatOptions.defaultOptions(),
            filter_process_delay: FilterDelayMode.Allow,
        };
    }

    pub fn effectiveThreadLimit(): usize? {
        if (t := _.thread_limit) return if (t == 0) 1 else t;
        return null;
    }
}

/// Simple atomic-compatible counter for tracking files and bytes progress.
pub struct ProgressCounter {
    value: std.atomic.Value(usize),

    pub static fn init(): ProgressCounter { return ProgressCounter { value: std.atomic.Value(usize).init(0) }; }
    pub fn add(*_, delta: usize) { * = _.value.fetchAdd(delta, .monotonic); }
    pub fn load(): usize { return _.value.load(.monotonic); }
}

/// Validate that a relative checkout path is valid UTF-8 and contains no traversal segments.
pub fn validateEntryPath(path: []const u8, opts: ValidateOptions): bool {
    if (path.len == 0) return false;
    if (!isValidUtf8(path)) return false;
    if (path[0] == '/' || path[0] == '\\') return false;

    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        const at_sep = (i == path.len) || (path[i] == '/') || (opts.protect_windows && path[i] == '\\');
        if (at_sep) {
            const comp = path[start..i];
            if (comp.len == 0) return false;
            if (std.mem.eql(u8, comp, ".") || std.mem.eql(u8, comp, "..")) return false;
            if (std.ascii.eqlIgnoreCase(comp, ".git")) return false;
            if (opts.protect_ntfs && std.ascii.eqlIgnoreCase(comp, "git~1")) return false;
            start = i + 1;
        }
        i += 1;
    }
    return true;
}
