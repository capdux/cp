// Watchman protocol command builders, subscription state machine (with defer_states buffering),
// multi-root project deduplication, and NativeWatcher rename-pairing registry for metro-file-map@0.88.1.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ChangeEventType, RawFileChange } from "./constants.cp";
import { normalizePathSeparatorsToPosix, sortStrings } from "./pathUtils.cp";
import { WatchmanFileRecord } from "./crawlers.cp";
import { RecrawlWarning, isFileIncludedByWatcher } from "./watchers.cp";

/// Build Watchman JSON-PDU commands matching `fb-watchman` wire format.
pub fn buildWatchProjectCommand(allocator: std.mem.Allocator, dir_path: []const u8): ([]u8)! {
    return std.fmt.allocPrint(allocator, "[\"watch-project\",\"{s}\"]", .{dir_path});
}

pub fn buildClockCommand(allocator: std.mem.Allocator, watch_root: []const u8): ([]u8)! {
    return std.fmt.allocPrint(allocator, "[\"clock\",\"{s}\"]", .{watch_root});
}

pub fn buildVersionCommand(
    allocator: std.mem.Allocator,
    required_caps: []const []const u8,
    optional_caps: []const []const u8,
): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("[\"version\",{\"required\":[");
    let i: usize = 0;
    while (i < required_caps.len) : (i += 1) {
        if (i > 0) try out.appendByte(',');
        const s = try std.fmt.allocPrint(allocator, "\"{s}\"", .{required_caps[i]});
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(s);
    }
    try out.appendSlice("],\"optional\":[");
    i = 0;
    while (i < optional_caps.len) : (i += 1) {
        if (i > 0) try out.appendByte(',');
        const s = try std.fmt.allocPrint(allocator, "\"{s}\"", .{optional_caps[i]});
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(s);
    }
    try out.appendSlice("]}]");
    return out.toOwnedSlice();
}

pub fn buildUnsubscribeCommand(
    allocator: std.mem.Allocator,
    watch_root: []const u8,
    subscription_name: []const u8,
): ([]u8)! {
    return std.fmt.allocPrint(
        allocator,
        "[\"unsubscribe\",\"{s}\",\"{s}\"]",
        .{ watch_root, subscription_name },
    );
}

pub struct WatchmanProjectRoot {
    pub watch_root: []u8 = &.{};
    pub relative_paths: std.ArrayList([]u8) = std.ArrayList([]u8).empty;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (rp of _.relative_paths.items) unsafe { allocator.free(rp); }
        _.relative_paths.deinit(allocator);
        if (_.watch_root.len > 0) unsafe { allocator.free(_.watch_root); }
    }
}

/// Deduplicates multiple Metro roots that share the same Watchman watch root
/// (e.g., `/repo/packages/a` and `/repo/packages/b` both watched under `/repo`).
pub struct WatchmanRootTable {
    pub allocator: std.mem.Allocator = undefined;
    pub projects: std.ArrayList(WatchmanProjectRoot) = std.ArrayList(WatchmanProjectRoot).empty;

    pub static fn init(allocator: std.mem.Allocator): WatchmanRootTable {
        return WatchmanRootTable{
            allocator: allocator,
            projects: std.ArrayList(WatchmanProjectRoot).empty,
        };
    }

    pub fn deinit(*_) {
        for (*p of _.projects.items) p.deinit(_.allocator);
        _.projects.deinit(_.allocator);
    }

    pub fn registerRoot(*_, watch_root: []const u8, relative_path: ([]const u8)?)! {
        const norm_wr = try normalizePathSeparatorsToPosix(_.allocator, watch_root);
        defer { unsafe { _.allocator.free(norm_wr); } }

        for (*p of _.projects.items) {
            if (std.mem.eql(u8, p.watch_root, norm_wr)) {
                if (rp := relative_path) {
                    if (rp.len > 0) {
                        const norm_rp = try normalizePathSeparatorsToPosix(_.allocator, rp);
                        let exists = false;
                        for (existing of p.relative_paths.items) {
                            if (std.mem.eql(u8, existing, norm_rp)) { exists = true; break; }
                        }
                        if (!exists) {
                            try p.relative_paths.append(_.allocator, norm_rp);
                        } else {
                            unsafe { _.allocator.free(norm_rp); }
                        }
                    }
                }
                return;
            }
        }

        let proj = WatchmanProjectRoot{
            watch_root: try unsafe { _.allocator.dupe(u8, norm_wr) },
            relative_paths: std.ArrayList([]u8).empty,
        };
        if (rp := relative_path) {
            if (rp.len > 0) {
                try proj.relative_paths.append(_.allocator, try normalizePathSeparatorsToPosix(_.allocator, rp));
            }
        }
        try _.projects.append(_.allocator, proj);
    }

    pub fn projectCount(): usize {
        return _.projects.items.len;
    }
}

/// Stateful Watchman subscription handler supporting `defer_states` (e.g. `hg.update`, `git.rebase`),
/// recrawl warning tracking, clock advancement, and buffered event flushing.
pub struct WatchmanSubscription {
    pub allocator: std.mem.Allocator = undefined;
    pub name: []u8 = &.{};
    pub watch_root: []u8 = &.{};
    pub clock: []u8 = &.{};
    pub active_defer_states: std.ArrayList([]u8) = std.ArrayList([]u8).empty;
    pub buffered_changes: std.ArrayList(RawFileChange) = std.ArrayList(RawFileChange).empty;
    pub ignored_substrings: []const []const u8 = &.{},
    pub dot: bool = true;
    pub fresh_instance_count: usize = 0;
    pub recrawl_warning_count: usize = 0;

    pub static fn init(
        allocator: std.mem.Allocator,
        name: []const u8,
        watch_root: []const u8,
        initial_clock: []const u8,
        dot: bool,
        ignored_substrings: []const []const u8,
    ): WatchmanSubscription! {
        return WatchmanSubscription{
            allocator: allocator,
            name: try unsafe { allocator.dupe(u8, name) },
            watch_root: try normalizePathSeparatorsToPosix(allocator, watch_root),
            clock: try unsafe { allocator.dupe(u8, initial_clock) },
            active_defer_states: std.ArrayList([]u8).empty,
            buffered_changes: std.ArrayList(RawFileChange).empty,
            ignored_substrings: ignored_substrings,
            dot: dot,
        };
    }

    pub fn deinit(*_) {
        for (st of _.active_defer_states.items) unsafe { _.allocator.free(st); }
        _.active_defer_states.deinit(_.allocator);
        for (ch of _.buffered_changes.items) unsafe { _.allocator.free(ch.relative_path); }
        _.buffered_changes.deinit(_.allocator);
        if (_.name.len > 0) unsafe { _.allocator.free(_.name); }
        if (_.watch_root.len > 0) unsafe { _.allocator.free(_.watch_root); }
        if (_.clock.len > 0) unsafe { _.allocator.free(_.clock); }
    }

    pub fn isDeferred(): bool {
        return _.active_defer_states.items.len > 0;
    }

    pub fn onStateEnter(*_, state_name: []const u8)! {
        for (s of _.active_defer_states.items) {
            if (std.mem.eql(u8, s, state_name)) return;
        }
        try _.active_defer_states.append(_.allocator, try unsafe { _.allocator.dupe(u8, state_name) });
    }

    pub fn onStateLeave(*_, state_name: []const u8) {
        let i: usize = 0;
        while (i < _.active_defer_states.items.len) {
            if (std.mem.eql(u8, _.active_defer_states.items[i], state_name)) {
                const removed = _.active_defer_states.orderedRemove(i);
                unsafe { _.allocator.free(removed); }
            } else {
                i += 1;
            }
        }
    }

    /// Process a subscription notification batch from Watchman.
    /// Returns the number of newly buffered events.
    pub fn onSubscriptionPayload(
        *_,
        new_clock: []const u8,
        is_fresh_instance: bool,
        warning_msg: ([]const u8)?,
        records: []const WatchmanFileRecord,
    ): usize! {
        if (new_clock.len > 0) {
            unsafe { _.allocator.free(_.clock); }
            _.clock = try unsafe { _.allocator.dupe(u8, new_clock) };
        }
        if (is_fresh_instance) _.fresh_instance_count += 1;
        if (w := warning_msg) {
            if (RecrawlWarning.findByRoot(w) != null) {
                _.recrawl_warning_count += 1;
            }
        }

        let added: usize = 0;
        for (rec of records) {
            const norm = try normalizePathSeparatorsToPosix(_.allocator, rec.name);
            if (!isFileIncludedByWatcher(norm, _.dot, _.ignored_substrings)) {
                unsafe { _.allocator.free(norm); }
                continue;
            }
            const evt = if (!rec.exists) ChangeEventType.Delete else ChangeEventType.Change;
            try _.buffered_changes.append(_.allocator, RawFileChange{
                event: evt,
                relative_path: norm,
                mtime: rec.mtime_ms,
                size: rec.size,
                is_symlink: rec.file_type == 'l',
                symlink_target: rec.symlink_target,
            });
            added += 1;
        }
        return added;
    }

    /// Flush buffered events only when not inside an active defer state.
    pub fn flushIfReady(*_, allocator: std.mem.Allocator): ([]RawFileChange)! {
        if (_.isDeferred()) return unsafe { allocator.alloc(RawFileChange, 0) };
        let out = try unsafe { allocator.alloc(RawFileChange, _.buffered_changes.items.len) };
        let i: usize = 0;
        while (i < _.buffered_changes.items.len) : (i += 1) {
            out[i] = _.buffered_changes.items[i];
            out[i].relative_path = try unsafe { allocator.dupe(u8, _.buffered_changes.items[i].relative_path) };
            unsafe { _.allocator.free(_.buffered_changes.items[i].relative_path); }
        }
        _.buffered_changes.clearRetainingCapacity();
        return out;
    }
}

/// Performs a real disk sentinel health check (create -> stat -> delete) for a watched root.
pub fn runSentinelHealthCheck(
    allocator: std.mem.Allocator,
    root_dir: []const u8,
    prefix: []const u8,
    nonce: u64,
): bool! {
    const sentinel_path = try std.fmt.allocPrint(
        allocator,
        "{s}/{s}-{d}",
        .{ root_dir, prefix, nonce },
    );
    defer { unsafe { allocator.free(sentinel_path); } }

    const io = std.Io.Threaded.global_single_threaded.io();
    const file = std.Io.Dir.createFile(.cwd(), io, sentinel_path, .{ .truncate = true }) catch return false;
    file.writeStreamingAll(io, "ok") catch {
        file.close(io);
        std.Io.Dir.deleteFile(.cwd(), io, sentinel_path) catch {};
        return false;
    };
    file.close(io);

    const st = std.Io.Dir.statFile(.cwd(), io, sentinel_path, .{}) catch {
        std.Io.Dir.deleteFile(.cwd(), io, sentinel_path) catch {};
        return false;
    };
    std.Io.Dir.deleteFile(.cwd(), io, sentinel_path) catch {};
    return st.size == 2;
}
