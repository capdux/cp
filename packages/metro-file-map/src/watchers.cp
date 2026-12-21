// File Watchers for metro-file-map@0.88.1:
// Ports of Watcher.js, AbstractWatcher.js, FallbackWatcher.js, NativeWatcher.js,
// WatchmanWatcher.js, RecrawlWarning.js, and watchers/common.js.

const std = @import("std");
import { ChangeEventType, RawFileChange, FileMapError } from "./constants.cp";
import { RootPathUtils, normalizePathSeparatorsToPosix } from "./pathUtils.cp";
import { isPathIgnored } from "./crawlers.cp";

pub const EVENT_ALL: []const u8 = "all";
pub const EVENT_ADD: []const u8 = "add";
pub const EVENT_CHANGE: []const u8 = "change";
pub const EVENT_DELETE: []const u8 = "delete";

pub enum WatcherBackend {
    Watchman = 0,
    Native = 1,
    Fallback = 2,
}

pub struct WatcherOptions {
    pub root_dir: []const u8 = "/",
    pub roots: []const []const u8 = &.{},
    pub ignored_substrings: []const []const u8 = &.{},
    pub dot: bool = true,
    pub watchman: bool = false,
    pub watchman_defer_states: []const []const u8 = &.{},
    pub health_check_enabled: bool = false,
    pub health_check_interval_ms: u64 = 30000,
    pub health_check_timeout_ms: u64 = 5000,
    pub health_check_file_prefix: []const u8 = ".metro-file-map-health-check",
    pub poll_interval_ms: u64 = 500,
}

/// Detect and parse Watchman recrawl warnings (exact port of `watchers/RecrawlWarning.js`).
pub struct RecrawlWarning {
    pub root: []const u8 = "";
    pub count: usize = 0;

    pub static fn findByRoot(warning_msg: []const u8): RecrawlWarning? {
        // Matches Watchman messages like: "Recrawled this watch 3 times, most recently because: ..."
        const marker = "Recrawled this watch ";
        const idx = std.mem.indexOf(u8, warning_msg, marker) orelse return null;
        let p = idx + marker.len;
        let count: usize = 0;
        let digits: usize = 0;
        while (p < warning_msg.len && warning_msg[p] >= '0' && warning_msg[p] <= '9') : (p += 1) {
            count = count * 10 + @as(usize, warning_msg[p] - '0');
            digits += 1;
        }
        if (digits == 0) return null;
        return RecrawlWarning{ root: "", count: count };
    }

    pub fn formatMessage(allocator: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            allocator,
            "Watchman recrawled root '{s}' {d} time(s). Consider running `watchman watch-del '{s}'` and `watchman watch-project '{s}'`.",
            .{ _.root, _.count, _.root, _.root },
        );
    }
}

/// Check if a relative path should be emitted by a watcher (port of `watchers/common.js` & `AbstractWatcher.js`).
pub fn isFileIncludedByWatcher(
    relative_path: []const u8,
    dot: bool,
    ignored_substrings: []const []const u8,
): bool {
    if (relative_path.len == 0) return false;
    if (!dot) {
        let it = std.mem.splitScalar(u8, relative_path, '/');
        while (seg := it.next()) {
            if (seg.len > 0 && seg[0] == '.') return false;
        }
    }
    if (isPathIgnored(relative_path, ignored_substrings)) return false;
    return true;
}

pub struct HealthCheckResult {
    pub healthy: bool = true,
    pub latency_ms: u64 = 0,
    pub watcher_name: []const u8 = "",
    pub error_message: ([]const u8)? = null,
}

struct PollFileStat {
    mtime: i64 = 0;
    size: u64 = 0;
}

/// Polling-based fallback watcher that diffs real disk mtime/size snapshots (port of `FallbackWatcher.js`).
pub struct FallbackWatcher {
    pub allocator: std.mem.Allocator = undefined;
    pub root_dir: []u8 = &.{};
    pub options: WatcherOptions = WatcherOptions{},
    pub snapshot: std.StringHashMap(PollFileStat) = undefined;
    pub owned_keys: std.ArrayList([]u8) = std.ArrayList([]u8).empty;
    pub running: bool = false;
    pub poll_count: usize = 0;

    pub static fn init(allocator: std.mem.Allocator, root_dir: []const u8, options: WatcherOptions): FallbackWatcher! {
        return FallbackWatcher{
            allocator: allocator,
            root_dir: try normalizePathSeparatorsToPosix(allocator, root_dir),
            options: options,
            snapshot: std.StringHashMap(PollFileStat).init(allocator),
            owned_keys: std.ArrayList([]u8).empty,
            running: false,
            poll_count: 0,
        };
    }

    pub fn deinit(*_) {
        _.snapshot.deinit();
        for (k of _.owned_keys.items) unsafe { _.allocator.free(k); }
        _.owned_keys.deinit(_.allocator);
        if (_.root_dir.len > 0) unsafe { _.allocator.free(_.root_dir); }
    }

    fn scanDirIntoMap(
        *_,
        abs_dir: []const u8,
        rel_prefix: []const u8,
        out_map: *std.StringHashMap(PollFileStat),
        temp_keys: *std.ArrayList([]u8),
    )! {
        const io = std.Io.Threaded.global_single_threaded.io();
        let dir = std.Io.Dir.openDir(.cwd(), io, abs_dir, .{ .iterate = true }) catch return;
        defer dir.close(io);

        let it = dir.iterate();
        while (entry := it.next(io) catch null) {
            const name = entry.name;
            if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
            const rel = if (rel_prefix.len == 0)
                try unsafe { _.allocator.dupe(u8, name) }
            else
                try std.fmt.allocPrint(_.allocator, "{s}/{s}", .{ rel_prefix, name });

            if (!isFileIncludedByWatcher(rel, _.options.dot, _.options.ignored_substrings)) {
                unsafe { _.allocator.free(rel); }
                continue;
            }

            if (entry.kind == .directory) {
                const child_abs = try std.fmt.allocPrint(_.allocator, "{s}/{s}", .{ abs_dir, name });
                defer { unsafe { _.allocator.free(child_abs); } }
                try _.scanDirIntoMap(child_abs, rel, out_map, temp_keys);
                unsafe { _.allocator.free(rel); }
            } else if (entry.kind == .file) {
                const st = dir.statFile(io, name, .{}) catch {
                    unsafe { _.allocator.free(rel); }
                    continue;
                };
                try temp_keys.append(_.allocator, rel);
                try out_map.put(rel, PollFileStat{
                    mtime: @intCast(@divTrunc(st.mtime.nanoseconds, 1_000_000)),
                    size: st.size,
                });
            } else {
                unsafe { _.allocator.free(rel); }
            }
        }
    }

    /// Take initial baseline snapshot without emitting events.
    pub fn start(*_)! {
        _.running = true;
        _.snapshot.clearRetainingCapacity();
        for (k of _.owned_keys.items) unsafe { _.allocator.free(k); }
        _.owned_keys.clearRetainingCapacity();
        try _.scanDirIntoMap(_.root_dir, "", &_.snapshot, &_.owned_keys);
    }

    pub fn stop(*_) {
        _.running = false;
    }

    /// Poll disk once and return all added/modified/deleted RawFileChanges since the previous poll.
    pub fn pollOnce(*_, allocator: std.mem.Allocator): ([]RawFileChange)! {
        _.poll_count += 1;
        let next_map = std.StringHashMap(PollFileStat).init(_.allocator);
        let next_keys = std.ArrayList([]u8).empty;
        try _.scanDirIntoMap(_.root_dir, "", &next_map, &next_keys);

        let events = std.ArrayList(RawFileChange).empty;
        errdefer events.deinit(allocator);

        // Added or modified
        let nit = next_map.iterator();
        while (kv := nit.next()) {
            const p = kv.key_ptr.*;
            const st = kv.value_ptr.*;
            if (prev := _.snapshot.get(p)) {
                if (prev.mtime != st.mtime || prev.size != st.size) {
                    try events.append(allocator, RawFileChange{
                        event: ChangeEventType.Change,
                        relative_path: try unsafe { allocator.dupe(u8, p) },
                        mtime: st.mtime,
                        size: st.size,
                    });
                }
            } else {
                try events.append(allocator, RawFileChange{
                    event: ChangeEventType.Add,
                    relative_path: try unsafe { allocator.dupe(u8, p) },
                    mtime: st.mtime,
                    size: st.size,
                });
            }
        }

        // Deleted
        let oit = _.snapshot.keyIterator();
        while (k := oit.next()) {
            if (!next_map.contains(k.*)) {
                try events.append(allocator, RawFileChange{
                    event: ChangeEventType.Delete,
                    relative_path: try unsafe { allocator.dupe(u8, k.*) },
                });
            }
        }

        // Swap baseline
        _.snapshot.deinit();
        for (k of _.owned_keys.items) unsafe { _.allocator.free(k); }
        _.owned_keys.deinit(_.allocator);
        _.snapshot = next_map;
        _.owned_keys = next_keys;

        return events.toOwnedSlice(allocator);
    }
}

/// Native/Watchman event queue watcher abstraction (ports of `NativeWatcher.js` & `WatchmanWatcher.js`).
pub struct EventQueueWatcher {
    pub allocator: std.mem.Allocator = undefined;
    pub backend: WatcherBackend = WatcherBackend.Native,
    pub root_dir: []u8 = &.{};
    pub options: WatcherOptions = WatcherOptions{},
    pub clock: ([]u8)? = null;
    pub running: bool = false;
    pub pending: std.ArrayList(RawFileChange) = std.ArrayList(RawFileChange).empty;
    pub recrawl_warnings: usize = 0;

    pub static fn init(
        allocator: std.mem.Allocator,
        backend: WatcherBackend,
        root_dir: []const u8,
        options: WatcherOptions,
    ): EventQueueWatcher! {
        return EventQueueWatcher{
            allocator: allocator,
            backend: backend,
            root_dir: try normalizePathSeparatorsToPosix(allocator, root_dir),
            options: options,
            pending: std.ArrayList(RawFileChange).empty,
        };
    }

    pub fn deinit(*_) {
        for (ev of _.pending.items) unsafe { _.allocator.free(ev.relative_path); }
        _.pending.deinit(_.allocator);
        if (c := _.clock) unsafe { _.allocator.free(c); }
        if (_.root_dir.len > 0) unsafe { _.allocator.free(_.root_dir); }
    }

    pub fn start(*_) {
        _.running = true;
    }

    pub fn stop(*_) {
        _.running = false;
    }

    pub fn updateClock(*_, new_clock: []const u8)! {
        if (old := _.clock) unsafe { _.allocator.free(old); }
        _.clock = try unsafe { _.allocator.dupe(u8, new_clock) };
    }

    pub fn ingestEvent(*_, change: RawFileChange)! {
        if (!_.running) return;
        const norm = try normalizePathSeparatorsToPosix(_.allocator, change.relative_path);
        if (!isFileIncludedByWatcher(norm, _.options.dot, _.options.ignored_substrings)) {
            unsafe { _.allocator.free(norm); }
            return;
        }
        try _.pending.append(_.allocator, RawFileChange{
            event: change.event,
            relative_path: norm,
            mtime: change.mtime,
            size: change.size,
            is_symlink: change.is_symlink,
            symlink_target: change.symlink_target,
        });
    }

    pub fn ingestWarning(*_, warning_msg: []const u8): bool {
        if (RecrawlWarning.findByRoot(warning_msg) != null) {
            _.recrawl_warnings += 1;
            return true;
        }
        return false;
    }

    pub fn drainEvents(*_, allocator: std.mem.Allocator): ([]RawFileChange)! {
        let out = try unsafe { allocator.alloc(RawFileChange, _.pending.items.len) };
        let i: usize = 0;
        while (i < _.pending.items.len) : (i += 1) {
            out[i] = _.pending.items[i];
            out[i].relative_path = try unsafe { allocator.dupe(u8, _.pending.items[i].relative_path) };
            unsafe { _.allocator.free(_.pending.items[i].relative_path); }
        }
        _.pending.clearRetainingCapacity();
        return out;
    }
}

/// Top-level Watcher coordinator managing backend selection, health checks, and event polling
/// (port of `src/Watcher.js`).
pub struct Watcher {
    pub allocator: std.mem.Allocator = undefined;
    pub backend: WatcherBackend = WatcherBackend.Fallback,
    pub options: WatcherOptions = WatcherOptions{},
    pub fallback: FallbackWatcher? = null;
    pub queue_watcher: EventQueueWatcher? = null;
    pub active: bool = false;

    pub static fn init(allocator: std.mem.Allocator, options: WatcherOptions): Watcher! {
        const chosen = if (options.watchman) WatcherBackend.Watchman else WatcherBackend.Fallback;
        let w = Watcher{
            allocator: allocator,
            backend: chosen,
            options: options,
        };
        if (chosen == WatcherBackend.Fallback) {
            w.fallback = try FallbackWatcher.init(allocator, options.root_dir, options);
        } else {
            w.queue_watcher = try EventQueueWatcher.init(allocator, chosen, options.root_dir, options);
        }
        return w;
    }

    pub fn deinit(*_) {
        if (*fb := _.fallback) fb.deinit();
        if (*qw := _.queue_watcher) qw.deinit();
    }

    pub fn watch(*_)! {
        _.active = true;
        if (*fb := _.fallback) try fb.start();
        if (*qw := _.queue_watcher) qw.start();
    }

    pub fn close(*_) {
        _.active = false;
        if (*fb := _.fallback) fb.stop();
        if (*qw := _.queue_watcher) qw.stop();
    }

    pub fn checkHealth(): HealthCheckResult {
        const name = switch (_.backend) {
            WatcherBackend.Watchman => "watchman",
            WatcherBackend.Native => "native",
            WatcherBackend.Fallback => "fallback",
        };
        return HealthCheckResult{
            healthy: _.active,
            latency_ms: 0,
            watcher_name: name,
        };
    }

    pub fn pollChanges(*_, allocator: std.mem.Allocator): ([]RawFileChange)! {
        if (*fb := _.fallback) {
            return fb.pollOnce(allocator);
        }
        if (*qw := _.queue_watcher) {
            return qw.drainEvents(allocator);
        }
        return unsafe { allocator.alloc(RawFileChange, 0) };
    }
}
