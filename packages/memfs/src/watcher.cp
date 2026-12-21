// packages/memfs/src/watcher.cp
// Filesystem change watchers: FSWatcher (event-driven via Superblock EventBus) and StatWatcher (stat-diff polling)
// Migrated from @jsonjoy.com/fs-core/lib/watch/CoreWatcher.js & @jsonjoy.com/fs-node/lib/volume.js

const std = @import("std");
import { Encoding, SEP } from "./constants.cp";
import { FsError, ErrorCode } from "./errors.cp";
import { resolvePath, isSubpath, basename } from "./path_util.cp";
import { FsEventType, FsEventRecord } from "./events.cp";
import { Stats } from "./stats.cp";
import { Superblock } from "./superblock.cp";
import { sbStatSync, StatOptions } from "./volume_read.cp";

/// Options for `Volume.watch()`
pub struct WatchOptions {
    pub persistent: bool = true,
    pub recursive: bool = false,
    pub encoding: Encoding = Encoding.Utf8,
}

/// Options for `Volume.watchFile()`
pub struct StatWatchOptions {
    pub bigint: bool = false,
    pub persistent: bool = true,
    pub interval_ms: u64 = 5007,
}

/// Watches a file or directory in a `Superblock` for filesystem events (`rename` / `change`)
pub struct FSWatcher {
    pub sb: *Superblock,
    pub target_path: []u8,
    pub recursive: bool,
    pub persistent: bool,
    pub encoding: Encoding,
    pub last_seq: u64,
    pub closed: bool,
    pub refed: bool,

    /// Start watching `path` in `sb` (verifies path exists, returns ENOENT if missing)
    pub static fn init(sb: *Superblock, path: []const u8, opts: WatchOptions): FSWatcher! {
        * = try sb.resolveLinkId(path, true, "watch");
        const abs = try resolvePath(sb.alloc, sb.cwd, path);
        return FSWatcher{
            .sb = sb,
            .target_path = abs,
            .recursive = opts.recursive,
            .persistent = opts.persistent,
            .encoding = opts.encoding,
            .last_seq = sb.events.latestSeq(),
            .closed = false,
            .refed = opts.persistent,
        };
    }

    pub fn deinit(*_) {
        _.close();
        unsafe { _.sb.alloc.free(_.target_path); }
        _.target_path = &.{};
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn isClosed(): bool {
        return _.closed;
    }

    pub fn ref(*_) {
        _.refed = true;
    }

    pub fn unref(*_) {
        _.refed = false;
    }

    /// Check if an event at `event_path` matches this watcher's target path & recursion scope
    pub fn matchesPath(event_path: []const u8): bool {
        if (std.mem.eql(u8, event_path, _.target_path)) {
            return true;
        }
        if (!isSubpath(_.target_path, event_path)) {
            return false;
        }
        if (_.recursive) {
            return true;
        }
        // Non-recursive directory watch matches direct children only
        const prefix_len = if (std.mem.eql(u8, _.target_path, "/")) 1 else (_.target_path.len + 1);
        if (event_path.len <= prefix_len) return true;
        const remainder = event_path[prefix_len..event_path.len];
        for (i of 0..remainder.len) {
            if (remainder[i] == SEP) return false;
        }
        return true;
    }

    /// Poll and consume all matching events emitted since the last poll
    pub fn pollEvents(*_, alloc: std.mem.Allocator): std.ArrayListUnmanaged(FsEventRecord)! {
        let out = std.ArrayListUnmanaged(FsEventRecord).empty;
        if (_.closed) return out;
        errdefer {
            for (i of 0..out.items.len) {
                out.items[i].deinit(alloc);
            }
            out.deinit(alloc);
        }

        const records = _.sb.events.records.items;
        let max_seq = _.last_seq;
        for (i of 0..records.len) {
            const rec = &records[i];
            if (rec.seq <= _.last_seq) continue;
            if (rec.seq > max_seq) max_seq = rec.seq;
            if (_.matchesPath(rec.path)) {
                try out.append(alloc, try rec.clone(alloc));
            }
        }
        _.last_seq = max_seq;
        return out;
    }

    /// Count how many unread matching events are currently pending without consuming them
    pub fn pendingCount(): usize {
        if (_.closed) return 0;
        let count: usize = 0;
        const records = _.sb.events.records.items;
        for (i of 0..records.len) {
            const rec = &records[i];
            if (rec.seq <= _.last_seq) continue;
            if (_.matchesPath(rec.path)) {
                count += 1;
            }
        }
        return count;
    }

    pub fn hasEvents(): bool {
        return _.pendingCount() > 0;
    }

    /// Return the relative filename of an event relative to the watched target
    pub fn relativeEventName(alloc: std.mem.Allocator, event_path: []const u8): ([]u8)! {
        if (std.mem.eql(u8, event_path, _.target_path)) {
            return unsafe { alloc.dupe(u8, basename(event_path)) };
        }
        if (std.mem.eql(u8, _.target_path, "/")) {
            if (event_path.len > 1 && event_path[0] == SEP) {
                return unsafe { alloc.dupe(u8, event_path[1..event_path.len]) };
            }
            return unsafe { alloc.dupe(u8, event_path) };
        }
        if (std.mem.startsWith(u8, event_path, _.target_path) && event_path.len > _.target_path.len + 1) {
            return unsafe { alloc.dupe(u8, event_path[(_.target_path.len + 1)..event_path.len]) };
        }
        return unsafe { alloc.dupe(u8, basename(event_path)) };
    }
}

/// Free a list of FsEventRecord values returned by `FSWatcher.pollEvents`
pub fn freeEventList(alloc: std.mem.Allocator, list: *std.ArrayListUnmanaged(FsEventRecord)) {
    for (i of 0..list.items.len) {
        list.items[i].deinit(alloc);
    }
    list.deinit(alloc);
}

/// Result of a `StatWatcher.checkChange()` poll
pub struct StatChange {
    pub curr: Stats,
    pub prev: Stats,
}

/// Stat-snapshot polling watcher mirroring Node.js `fs.StatWatcher` (`watchFile` / `unwatchFile`)
pub struct StatWatcher {
    pub sb: *Superblock,
    pub path: []u8,
    pub bigint: bool,
    pub persistent: bool,
    pub interval_ms: u64,
    pub prev_stats: Stats,
    pub curr_stats: Stats,
    pub active: bool,
    pub change_count: u64,

    /// Start watching stat metadata for `path` (succeeds even if file does not yet exist, with zeroed Stats)
    pub static fn init(sb: *Superblock, path: []const u8, opts: StatWatchOptions): StatWatcher! {
        const abs = try resolvePath(sb.alloc, sb.cwd, path);
        const initial_opt = sbStatSync(sb, abs, StatOptions{
            .bigint = opts.bigint,
            .throw_if_no_entry = false,
        }) catch null;
        const initial = initial_opt ?? Stats.zero();

        return StatWatcher{
            .sb = sb,
            .path = abs,
            .bigint = opts.bigint,
            .persistent = opts.persistent,
            .interval_ms = opts.interval_ms,
            .prev_stats = initial,
            .curr_stats = initial,
            .active = true,
            .change_count = 0,
        };
    }

    pub fn deinit(*_) {
        _.stop();
        unsafe { _.sb.alloc.free(_.path); }
        _.path = &.{};
    }

    pub fn stop(*_) {
        _.active = false;
    }

    pub fn isActive(): bool {
        return _.active;
    }

    /// Re-stat the target path and return `StatChange` if metadata changed since last check, or `null`
    pub fn checkChange(*_): StatChange? {
        if (!_.active) return null;
        const latest_opt = sbStatSync(_.sb, _.path, StatOptions{
            .bigint = _.bigint,
            .throw_if_no_entry = false,
        }) catch null;
        const latest = latest_opt ?? Stats.zero();

        if (latest.hasChanged(&_.curr_stats)) {
            _.prev_stats = _.curr_stats;
            _.curr_stats = latest;
            _.change_count += 1;
            return StatChange{
                .curr = _.curr_stats,
                .prev = _.prev_stats,
            };
        }
        return null;
    }

    pub fn getPrevStats(): Stats {
        return _.prev_stats;
    }

    pub fn getCurrStats(): Stats {
        return _.curr_stats;
    }
}
