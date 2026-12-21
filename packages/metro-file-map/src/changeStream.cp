// Live change event stream and transitive dependency graph index for metro-file-map@0.88.1.
// Supports HMR / Fast Refresh affected-file propagation, cycle detection, and change history replay.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { ChangeEventType, RawFileChange } from "./constants.cp";
import { sortStrings } from "./pathUtils.cp";
import { DependencyPlugin } from "./dependencyPlugin.cp";

pub struct ChangeBatchRecord {
    pub sequence: u64 = 0;
    pub timestamp_ms: i64 = 0;
    pub added_count: usize = 0;
    pub modified_count: usize = 0;
    pub removed_count: usize = 0;
    pub paths: [][]u8 = &.{};
}

/// Bounded ring-buffer stream of FileMap change batches supporting pause/resume and sequence replay.
pub struct ChangeStream {
    pub allocator: std.mem.Allocator = undefined;
    pub max_history: usize = 64;
    pub next_sequence: u64 = 1;
    pub paused: bool = false;
    pub batches: std.ArrayList(ChangeBatchRecord) = std.ArrayList(ChangeBatchRecord).empty;

    pub static fn init(allocator: std.mem.Allocator, max_history: usize): ChangeStream {
        return ChangeStream{
            allocator: allocator,
            max_history: if (max_history == 0) 64 else max_history,
            batches: std.ArrayList(ChangeBatchRecord).empty,
        };
    }

    pub fn deinit(*_) {
        for (b of _.batches.items) {
            for (p of b.paths) unsafe { _.allocator.free(p); }
            unsafe { _.allocator.free(b.paths); }
        }
        _.batches.deinit(_.allocator);
    }

    pub fn pause(*_) {
        _.paused = true;
    }

    pub fn resumeStream(*_) {
        _.paused = false;
    }

    /// Record a new batch of RawFileChanges and assign a monotonically increasing sequence number.
    pub fn publish(*_, changes: []const RawFileChange, timestamp_ms: i64): u64! {
        let added: usize = 0;
        let modified: usize = 0;
        let removed: usize = 0;
        let paths = try unsafe { _.allocator.alloc([]u8, changes.len) };
        let i: usize = 0;
        while (i < changes.len) : (i += 1) {
            paths[i] = try unsafe { _.allocator.dupe(u8, changes[i].relative_path) };
            switch (changes[i].event) {
                ChangeEventType.Add => added += 1,
                ChangeEventType.Change => modified += 1,
                ChangeEventType.Delete => removed += 1,
            }
        }

        const seq = _.next_sequence;
        _.next_sequence += 1;

        if (_.batches.items.len >= _.max_history) {
            const oldest = _.batches.orderedRemove(0);
            for (p of oldest.paths) unsafe { _.allocator.free(p); }
            unsafe { _.allocator.free(oldest.paths); }
        }

        try _.batches.append(_.allocator, ChangeBatchRecord{
            sequence: seq,
            timestamp_ms: timestamp_ms,
            added_count: added,
            modified_count: modified,
            removed_count: removed,
            paths: paths,
        });
        return seq;
    }

    /// Return all batches with `sequence > since_sequence`.
    pub fn replaySince(allocator: std.mem.Allocator, since_sequence: u64): ([]ChangeBatchRecord)! {
        let out = std.ArrayList(ChangeBatchRecord).empty;
        errdefer out.deinit(allocator);
        for (b of _.batches.items) {
            if (b.sequence > since_sequence) {
                try out.append(allocator, b);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn latestSequence(): u64 {
        if (_.batches.items.len == 0) return 0;
        return _.batches.items[_.batches.items.len - 1].sequence;
    }

    pub fn batchCount(): usize {
        return _.batches.items.len;
    }
}

/// Transitive dependency graph queries built on top of `DependencyPlugin`.
pub struct DependencyGraphIndex {
    pub plugin: *const DependencyPlugin = undefined;

    pub static fn init(plugin: *const DependencyPlugin): DependencyGraphIndex {
        return DependencyGraphIndex{ plugin: plugin };
    }

    /// BFS traversal of transitive forward dependencies starting from `start_file`.
    pub fn getTransitiveDependencies(
        allocator: std.mem.Allocator,
        start_file: []const u8,
    ): ([][]const u8)! {
        let visited = std.StringHashMap(bool).init(allocator);
        defer visited.deinit();
        let queue = ManagedVec<[]const u8>.init(allocator);
        let result = std.ArrayList([]const u8).empty;
        errdefer result.deinit(allocator);

        try visited.put(start_file, true);
        try queue.push(start_file);

        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const cur = queue.items[head];
            const direct = try _.plugin.getDependencies(allocator, cur);
            defer { unsafe { allocator.free(direct); } }
            for (dep of direct) {
                if (!visited.contains(dep)) {
                    try visited.put(dep, true);
                    try queue.push(dep);
                    try result.append(allocator, dep);
                }
            }
        }

        sortStrings(result.items);
        return result.toOwnedSlice(allocator);
    }

    /// BFS traversal of transitive reverse dependents (all files impacted if `changed_file` changes).
    pub fn getTransitiveDependents(
        allocator: std.mem.Allocator,
        changed_file: []const u8,
    ): ([][]const u8)! {
        let visited = std.StringHashMap(bool).init(allocator);
        defer visited.deinit();
        let queue = ManagedVec<[]const u8>.init(allocator);
        let result = std.ArrayList([]const u8).empty;
        errdefer result.deinit(allocator);

        try visited.put(changed_file, true);
        try queue.push(changed_file);

        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const cur = queue.items[head];
            const direct = try _.plugin.getDependents(allocator, cur);
            defer { unsafe { allocator.free(direct); } }
            for (d of direct) {
                if (!visited.contains(d)) {
                    try visited.put(d, true);
                    try queue.push(d);
                    try result.append(allocator, d);
                }
            }
        }

        sortStrings(result.items);
        return result.toOwnedSlice(allocator);
    }

    /// Compute the full set of affected files (changed files + all transitive dependents).
    pub fn computeAffectedFiles(
        allocator: std.mem.Allocator,
        changed_files: []const []const u8,
    ): ([][]const u8)! {
        let affected = std.StringHashMap(bool).init(allocator);
        defer affected.deinit();
        let out = std.ArrayList([]const u8).empty;
        errdefer out.deinit(allocator);

        for (cf of changed_files) {
            if (!affected.contains(cf)) {
                try affected.put(cf, true);
                try out.append(allocator, cf);
            }
            const rev = try _.getTransitiveDependents(allocator, cf);
            defer { unsafe { allocator.free(rev); } }
            for (r of rev) {
                if (!affected.contains(r)) {
                    try affected.put(r, true);
                    try out.append(allocator, r);
                }
            }
        }
        sortStrings(out.items);
        return out.toOwnedSlice(allocator);
    }

    /// Detect whether `start_file` participates in a dependency cycle.
    pub fn hasCycleFrom(allocator: std.mem.Allocator, start_file: []const u8): bool! {
        let visited = std.StringHashMap(bool).init(allocator);
        defer visited.deinit();
        let queue = ManagedVec<[]const u8>.init(allocator);

        const initial = try _.plugin.getDependencies(allocator, start_file);
        defer { unsafe { allocator.free(initial); } }
        for (dep of initial) {
            if (std.mem.eql(u8, dep, start_file)) return true;
            if (!visited.contains(dep)) {
                try visited.put(dep, true);
                try queue.push(dep);
            }
        }

        let head: usize = 0;
        while (head < queue.items.len) : (head += 1) {
            const cur = queue.items[head];
            const nexts = try _.plugin.getDependencies(allocator, cur);
            defer { unsafe { allocator.free(nexts); } }
            for (n of nexts) {
                if (std.mem.eql(u8, n, start_file)) return true;
                if (!visited.contains(n)) {
                    try visited.put(n, true);
                    try queue.push(n);
                }
            }
        }
        return false;
    }
}
