// Origin: _ref/orca/native/orca-sidecar/src/{filter,watcher,canary,protocol}.rs (stablyai/orca MIT, absorbed 2026-12-27)
// @cap/host-io/fsWatch — Pure Safe Strict-RAII CP File Watcher Filter, Shallow `.git` Mode,
// 50ms Event Coalescer, Delivery Health Canary & NDJSON Wire Codec.
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap allocations).

const std = @import("std");
import { OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";

// ============================================================================
// 1. Constants, Errors & Core Wire Enums
// ============================================================================

pub const DEFAULT_COALESCE_WINDOW_MS: i64 = 50;
pub const DEFAULT_MAX_FLUSH_DEADLINE_MS: i64 = 250;
pub const DEFAULT_MAX_QUEUED_EVENTS: usize = 4096;
pub const DEFAULT_CANARY_TIMEOUT_MS: i64 = 5000;

pub err FsWatchError {
    OutOfMemory,
    InvalidPath,
}

pub enum FsWatchMode: u8 {
    Recursive = 0,
    ShallowGit = 1,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            FsWatchMode.Recursive => "recursive",
            FsWatchMode.ShallowGit => "shallow-git",
        };
    }
}

pub enum FsEventKind: u8 {
    Created = 0,
    Modified = 1,
    Removed = 2,
    Renamed = 3,
    Overflow = 4,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            FsEventKind.Created => "create",
            FsEventKind.Modified => "update",
            FsEventKind.Removed => "delete",
            FsEventKind.Renamed => "rename",
            FsEventKind.Overflow => "overflow",
        };
    }
}

pub enum DeliveryHealth: u8 {
    Unknown = 0,
    Healthy = 1,
    Stalled = 2,

    pub fn asWireName(): []const u8 {
        return switch (_) {
            DeliveryHealth.Unknown => "unknown",
            DeliveryHealth.Healthy => "healthy",
            DeliveryHealth.Stalled => "stalled",
        };
    }
}

// ============================================================================
// 2. Path Normalization & Zero-Stat Path Filter (`FsWatchFilter`)
// ============================================================================

/// Built-in default excluded path segments/subpaths for `FsWatchMode.Recursive`.
pub const DEFAULT_EXCLUDED_SEGMENTS: [11][]const u8 = [
    "node_modules",
    ".cap",
    "target",
    "dist",
    "build",
    "__pycache__",
    ".next",
    ".turbo",
    ".venv",
    ".git/objects",
    ".git/logs/refs/remotes",
];

/// Built-in exact shallow `.git` allowlist entries for `FsWatchMode.ShallowGit`.
pub const DEFAULT_SHALLOW_GIT_EXACT_INCLUDES: [7][]const u8 = [
    ".git/HEAD",
    ".git/index",
    ".git/logs/HEAD",
    ".git/MERGE_HEAD",
    ".git/REBASE_HEAD",
    ".git/CHERRY_PICK_HEAD",
    ".git/packed-refs",
];

/// Built-in shallow `.git` subtree prefix allowed in `FsWatchMode.ShallowGit`.
pub const DEFAULT_SHALLOW_GIT_REFS_PREFIX: []const u8 = ".git/refs/heads";

fn hasSuffixBytes(haystack: []const u8, suffix: []const u8): bool {
    if (suffix.len == 0) return true;
    if (haystack.len < suffix.len) return false;
    return std.mem.eql(u8, haystack[haystack.len - suffix.len ..], suffix);
}

fn containsParentTraversal(norm_path: []const u8): bool {
    let pos: usize = 0;
    while (pos < norm_path.len) {
        const seg_start = pos;
        while (pos < norm_path.len && norm_path[pos] != '/') : (pos += 1) {}
        const seg = norm_path[seg_start..pos];
        if (seg.len == 2 && seg[0] == '.' && seg[1] == '.') {
            return true;
        }
        if (pos < norm_path.len) pos += 1;
    }
    return false;
}

fn matchesSegmentSubpath(norm_path: []const u8, norm_pattern: []const u8): bool {
    if (norm_pattern.len == 0 || norm_path.len < norm_pattern.len) return false;
    let pos: usize = 0;
    while (pos + norm_pattern.len <= norm_path.len) {
        if (std.mem.eql(u8, norm_path[pos .. pos + norm_pattern.len], norm_pattern)) {
            const end = pos + norm_pattern.len;
            if (end == norm_path.len || norm_path[end] == '/') {
                return true;
            }
        }
        while (pos < norm_path.len && norm_path[pos] != '/') : (pos += 1) {}
        if (pos >= norm_path.len) break;
        pos += 1;
    }
    return false;
}

fn matchesExactOrSubtree(norm_path: []const u8, norm_prefix: []const u8): bool {
    if (norm_prefix.len == 0 || norm_path.len < norm_prefix.len) return false;
    if (!std.mem.eql(u8, norm_path[0..norm_prefix.len], norm_prefix)) return false;
    return norm_path.len == norm_prefix.len || norm_path[norm_prefix.len] == '/';
}

/// Normalizes `raw_path` into a stack buffer with `/` separators, stripping leading `./` or `/`,
/// trailing `/`, and redundant `.` or empty segments. Returns `null` only if output exceeds `dst.len`.
fn normalizeRelPathIntoBuf(raw_path: []const u8, dst: []u8): usize? {
    let out_len: usize = 0;
    let i: usize = 0;
    while (i < raw_path.len) {
        while (i < raw_path.len && (raw_path[i] == '/' || raw_path[i] == '\\')) : (i += 1) {}
        if (i >= raw_path.len) break;
        const seg_start = i;
        while (i < raw_path.len && raw_path[i] != '/' && raw_path[i] != '\\') : (i += 1) {}
        const seg = raw_path[seg_start..i];
        if (seg.len == 1 && seg[0] == '.') {
            continue;
        }
        const need = seg.len + (if (out_len > 0) @as(usize, 1) else @as(usize, 0));
        if (out_len + need > dst.len) return null;
        if (out_len > 0) {
            dst[out_len] = '/';
            out_len += 1;
        }
        @memcpy(dst[out_len .. out_len + seg.len], seg);
        out_len += seg.len;
    }
    return out_len;
}

/// Normalizes a relative path into POSIX `/` form (converting `\` to `/`, stripping leading `./`
/// or `/`, collapsing duplicate slashes, and dropping interior `.` segments).
pub fn normalizeRelPath(alloc: std.mem.Allocator, raw_path: []const u8): OwnedStr ! FsWatchError {
    let out = OwnedStr.init(alloc);
    if (raw_path.len == 0) return out;

    let i: usize = 0;
    while (i < raw_path.len) {
        while (i < raw_path.len && (raw_path[i] == '/' || raw_path[i] == '\\')) : (i += 1) {}
        if (i >= raw_path.len) break;
        const seg_start = i;
        while (i < raw_path.len && raw_path[i] != '/' && raw_path[i] != '\\') : (i += 1) {}
        const seg = raw_path[seg_start..i];
        if (seg.len == 1 && seg[0] == '.') {
            continue;
        }
        if (!out.isEmpty()) {
            out.appendByte('/') catch return FsWatchError.OutOfMemory;
        }
        out.appendSlice(seg) catch return FsWatchError.OutOfMemory;
    }
    return out;
}

/// Pure string-path watcher filter with zero `stat()` syscalls.
/// Supports both `FsWatchMode.Recursive` (with default + custom segment exclusions) and
/// `FsWatchMode.ShallowGit` (strict allowlist for `.git` state files & refs, rejecting lock/object noise).
pub struct FsWatchFilter {
    alloc: std.mem.Allocator,
    pub mode: FsWatchMode = FsWatchMode.Recursive,
    custom_excludes: ManagedStringMap<u8>,
    shallow_includes: ManagedStringMap<u8>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, mode: FsWatchMode): FsWatchFilter {
        return FsWatchFilter{
            alloc: alloc,
            mode: mode,
            custom_excludes: ManagedStringMap<u8>.init(alloc),
            shallow_includes: ManagedStringMap<u8>.init(alloc),
            active: true,
        };
    }

    pub static fn initRecursive(alloc: std.mem.Allocator): FsWatchFilter {
        return FsWatchFilter.init(alloc, FsWatchMode.Recursive);
    }

    pub static fn initShallowGit(alloc: std.mem.Allocator): FsWatchFilter {
        return FsWatchFilter.init(alloc, FsWatchMode.ShallowGit);
    }

    pub fn isShallow(): bool {
        return _.mode == FsWatchMode.ShallowGit;
    }

    /// Registers an additional excluded segment or relative subpath (e.g. `"coverage"`, `".git/hooks"`).
    pub fn addExclude(*_, pattern: []const u8): void ! FsWatchError {
        let norm = normalizeRelPath(_.alloc, pattern)?;
        if (norm.isEmpty() || containsParentTraversal(norm.asSlice())) {
            return FsWatchError.InvalidPath;
        }
        _.custom_excludes.put(norm.asSlice(), 1) catch return FsWatchError.OutOfMemory;
    }

    /// Registers an additional allowlisted relative path or subtree prefix for `FsWatchMode.ShallowGit`
    /// (e.g. `".git/refs/tags"` or `".git/config"`).
    pub fn addShallowInclude(*_, rel_path: []const u8): void ! FsWatchError {
        let norm = normalizeRelPath(_.alloc, rel_path)?;
        if (norm.isEmpty() || containsParentTraversal(norm.asSlice())) {
            return FsWatchError.InvalidPath;
        }
        _.shallow_includes.put(norm.asSlice(), 1) catch return FsWatchError.OutOfMemory;
    }

    /// Returns `true` if `rel_path` should be watched/forwarded under the configured mode and rules.
    /// Pure string evaluation: performs zero filesystem `stat()` calls and zero heap allocations.
    pub fn shouldWatchPath(rel_path: []const u8): bool {
        let stack_buf: [4096]u8 = undefined;
        const norm_len = normalizeRelPathIntoBuf(rel_path, stack_buf[0..]) orelse return false;
        if (norm_len == 0) return false;
        const norm = stack_buf[0..norm_len];

        if (containsParentTraversal(norm)) return false;

        // Always enforce explicit custom exclusions first.
        const ex_slots = _.custom_excludes.slotCount();
        let ex_idx: usize = 0;
        while (ex_idx < ex_slots) : (ex_idx += 1) {
            if (_.custom_excludes.isOccupied(ex_idx)) {
                if (matchesSegmentSubpath(norm, _.custom_excludes.keyAt(ex_idx))) {
                    return false;
                }
            }
        }

        if (_.mode == FsWatchMode.ShallowGit) {
            for (allowed_exact of DEFAULT_SHALLOW_GIT_EXACT_INCLUDES) {
                if (std.mem.eql(u8, norm, allowed_exact)) return true;
            }
            if (matchesExactOrSubtree(norm, DEFAULT_SHALLOW_GIT_REFS_PREFIX)) {
                if (hasSuffixBytes(norm, ".lock")) return false;
                return true;
            }
            const inc_slots = _.shallow_includes.slotCount();
            let inc_idx: usize = 0;
            while (inc_idx < inc_slots) : (inc_idx += 1) {
                if (_.shallow_includes.isOccupied(inc_idx)) {
                    const inc = _.shallow_includes.keyAt(inc_idx);
                    if (matchesExactOrSubtree(norm, inc)) {
                        if (!std.mem.eql(u8, norm, inc) && hasSuffixBytes(norm, ".lock")) {
                            return false;
                        }
                        return true;
                    }
                }
            }
            return false;
        }

        // Recursive mode: reject built-in noisy segments and subpaths without calling stat().
        for (excluded of DEFAULT_EXCLUDED_SEGMENTS) {
            if (matchesSegmentSubpath(norm, excluded)) {
                return false;
            }
        }
        return true;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.active) {
            _.custom_excludes.deinit();
            _.shallow_includes.deinit();
            _.active = false;
        }
    }
}

// ============================================================================
// 3. Coalescing Event Queue (`FsEventCoalescer`, `CoalescedFsEvent`, `FsFlushBatch`)
// ============================================================================

/// A single coalesced filesystem event emitted by `FsEventCoalescer.flushBatch`.
pub struct CoalescedFsEvent {
    pub kind: FsEventKind,
    pub rel_path: OwnedStr,
    pub first_seen_ms: i64 = 0,
    pub last_seen_ms: i64 = 0,
    active: bool = true,

    pub fn pathSlice(): []const u8 {
        return _.rel_path.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.active) {
            _.rel_path.deinit();
            _.active = false;
        }
    }
}

/// Flushed batch of coalesced events (or a collapsed overflow signal) with deterministic RAII cleanup.
pub struct FsFlushBatch {
    pub events: ManagedVec<CoalescedFsEvent>,
    pub overflowed: bool = false,
    pub overflow_count: u64 = 0,
    pub flushed_at_ms: i64 = 0,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, flushed_at_ms: i64): FsFlushBatch {
        return FsFlushBatch{
            events: ManagedVec<CoalescedFsEvent>.init(alloc),
            overflowed: false,
            overflow_count: 0,
            flushed_at_ms: flushed_at_ms,
            active: true,
        };
    }

    pub fn eventCount(): usize {
        return _.events.length();
    }

    pub fn isEmpty(): bool {
        return _.events.isEmpty() && !_.overflowed;
    }

    pub fn eventsSlice(): []const CoalescedFsEvent {
        return _.events.asSlice();
    }

    pub fn eventKindAt(idx: usize): FsEventKind? {
        const items = _.events.asSlice();
        if (idx >= items.len) return null;
        return items[idx].kind;
    }

    pub fn eventPathAt(idx: usize): ([]const u8)? {
        const items = _.events.asSlice();
        if (idx >= items.len) return null;
        return items[idx].rel_path.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.events.length()) : (i += 1) {
                if (ev := _.events.atMut(i)) {
                    ev.deinit();
                }
            }
            _.events.deinit();
            _.active = false;
        }
    }
}

struct PendingCoalesceEntry {
    kind: FsEventKind,
    seq: u64,
    first_seen_ms: i64,
    last_seen_ms: i64,
}

struct FlushOrderItem {
    slot: usize,
    seq: u64,
}

/// Coalesces two consecutive event kinds on the same normalized path.
/// Returns `null` when the net effect cancels out (`Created` + `Removed`).
pub fn coalesceEventKinds(existing: FsEventKind, incoming: FsEventKind): FsEventKind? {
    return switch (existing) {
        FsEventKind.Created => switch (incoming) {
            FsEventKind.Created => FsEventKind.Created,
            FsEventKind.Modified => FsEventKind.Created,
            FsEventKind.Removed => null,
            FsEventKind.Renamed => FsEventKind.Renamed,
            FsEventKind.Overflow => FsEventKind.Overflow,
        },
        FsEventKind.Modified => switch (incoming) {
            FsEventKind.Created => FsEventKind.Modified,
            FsEventKind.Modified => FsEventKind.Modified,
            FsEventKind.Removed => FsEventKind.Removed,
            FsEventKind.Renamed => FsEventKind.Renamed,
            FsEventKind.Overflow => FsEventKind.Overflow,
        },
        FsEventKind.Removed => switch (incoming) {
            FsEventKind.Created => FsEventKind.Modified,
            FsEventKind.Modified => FsEventKind.Removed,
            FsEventKind.Removed => FsEventKind.Removed,
            FsEventKind.Renamed => FsEventKind.Renamed,
            FsEventKind.Overflow => FsEventKind.Overflow,
        },
        FsEventKind.Renamed => switch (incoming) {
            FsEventKind.Created => FsEventKind.Modified,
            FsEventKind.Modified => FsEventKind.Renamed,
            FsEventKind.Removed => FsEventKind.Removed,
            FsEventKind.Renamed => FsEventKind.Renamed,
            FsEventKind.Overflow => FsEventKind.Overflow,
        },
        FsEventKind.Overflow => FsEventKind.Overflow,
    };
}

fn sortFlushOrder(items: []FlushOrderItem) {
    if (items.len < 2) return;
    const gaps: [8]usize = [701, 301, 132, 57, 23, 10, 4, 1];
    for (gap of gaps) {
        if (gap >= items.len) continue;
        let i: usize = gap;
        while (i < items.len) : (i += 1) {
            const cur = items[i];
            let j: usize = i;
            while (j >= gap && items[j - gap].seq > cur.seq) {
                items[j] = items[j - gap];
                j -= gap;
            }
            items[j] = cur;
        }
    }
}

/// Bounded, non-starving filesystem event coalescer.
/// Enforces a quiet `coalesce_window_ms` (default 50ms) paired with a hard `max_flush_deadline_ms`
/// (default 250ms) and collapses runaway bursts past `max_queued_events` (default 4096) into a
/// single `.Overflow` signal.
pub struct FsEventCoalescer {
    alloc: std.mem.Allocator,
    pub coalesce_window_ms: i64 = DEFAULT_COALESCE_WINDOW_MS,
    pub max_flush_deadline_ms: i64 = DEFAULT_MAX_FLUSH_DEADLINE_MS,
    pub max_queued_events: usize = DEFAULT_MAX_QUEUED_EVENTS,
    pub overflow_count: u64 = 0,
    pub dropped_during_overflow: u64 = 0,
    pending: ManagedStringMap<PendingCoalesceEntry>,
    overflow_pending: bool = false,
    has_window: bool = false,
    window_started_ms: i64 = 0,
    last_event_ms: i64 = 0,
    next_seq: u64 = 1,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): FsEventCoalescer {
        return FsEventCoalescer.initWithConfig(
            alloc,
            DEFAULT_COALESCE_WINDOW_MS,
            DEFAULT_MAX_FLUSH_DEADLINE_MS,
            DEFAULT_MAX_QUEUED_EVENTS,
        );
    }

    pub static fn initWithConfig(
        alloc: std.mem.Allocator,
        coalesce_window_ms: i64,
        max_flush_deadline_ms: i64,
        max_queued_events: usize,
    ): FsEventCoalescer {
        const win_ms: i64 = if (coalesce_window_ms < 0) 0 else coalesce_window_ms;
        const max_ms: i64 = if (max_flush_deadline_ms < win_ms) win_ms else max_flush_deadline_ms;
        const cap_limit: usize = if (max_queued_events == 0) 1 else max_queued_events;
        return FsEventCoalescer{
            alloc: alloc,
            coalesce_window_ms: win_ms,
            max_flush_deadline_ms: max_ms,
            max_queued_events: cap_limit,
            overflow_count: 0,
            dropped_during_overflow: 0,
            pending: ManagedStringMap<PendingCoalesceEntry>.init(alloc),
            overflow_pending: false,
            has_window: false,
            window_started_ms: 0,
            last_event_ms: 0,
            next_seq: 1,
            active: true,
        };
    }

    fn triggerOverflow(*_, now_ms: i64) {
        _.pending.clearRetainingCapacity();
        _.overflow_pending = true;
        _.overflow_count += 1;
        if (!_.has_window) {
            _.window_started_ms = now_ms;
            _.has_window = true;
        }
        _.last_event_ms = now_ms;
    }

    /// Returns the number of pending items waiting to flush (`1` when collapsed into `.Overflow`).
    pub fn pendingCount(): usize {
        if (_.overflow_pending) return 1;
        return _.pending.count();
    }

    pub fn isOverflowPending(): bool {
        return _.overflow_pending;
    }

    /// Pushes a raw filesystem event into the coalescing queue.
    pub fn pushRawEvent(*_, kind: FsEventKind, rel_path: []const u8, now_ms: i64): void ! FsWatchError {
        if (kind == FsEventKind.Overflow) {
            if (!_.overflow_pending) {
                _.triggerOverflow(now_ms);
            } else {
                _.dropped_during_overflow += 1;
                _.last_event_ms = now_ms;
            }
            return;
        }

        if (_.overflow_pending) {
            _.dropped_during_overflow += 1;
            _.last_event_ms = now_ms;
            return;
        }

        let norm = normalizeRelPath(_.alloc, rel_path)?;
        if (norm.isEmpty()) return;
        const key = norm.asSlice();

        if (existing_ptr := _.pending.getPtr(key)) {
            if (merged := coalesceEventKinds(existing_ptr.kind, kind)) {
                existing_ptr.kind = merged;
                existing_ptr.last_seen_ms = now_ms;
                _.last_event_ms = now_ms;
            } else {
                // `Created` + `Removed` cancels out completely.
                * = _.pending.remove(key);
                if (_.pending.count() == 0) {
                    _.has_window = false;
                    _.window_started_ms = 0;
                    _.last_event_ms = 0;
                } else {
                    _.last_event_ms = now_ms;
                }
            }
            return;
        }

        // Enforce bounded queue cap: collapse into a single Overflow signal rather than OOMing.
        if (_.pending.count() >= _.max_queued_events) {
            _.triggerOverflow(now_ms);
            return;
        }

        const seq = _.next_seq;
        _.next_seq += 1;
        _.pending.put(key, PendingCoalesceEntry{
            kind: kind,
            seq: seq,
            first_seen_ms: now_ms,
            last_seen_ms: now_ms,
        }) catch return FsWatchError.OutOfMemory;

        if (!_.has_window) {
            _.window_started_ms = now_ms;
            _.has_window = true;
        }
        _.last_event_ms = now_ms;
    }

    /// Convenience helper: checks `filter.shouldWatchPath(rel_path)` before pushing.
    /// Returns `true` if the event was accepted (including `.Overflow`), `false` if filtered out.
    pub fn pushFilteredEvent(
        *_,
        filter: FsWatchFilter,
        kind: FsEventKind,
        rel_path: []const u8,
        now_ms: i64,
    ): bool ! FsWatchError {
        if (kind != FsEventKind.Overflow && !filter.shouldWatchPath(rel_path)) {
            return false;
        }
        _.pushRawEvent(kind, rel_path, now_ms)?;
        return true;
    }

    /// Returns `true` when the batch is ready to flush:
    /// - immediately on `.Overflow`,
    /// - once `coalesce_window_ms` of quiet time has elapsed since `last_event_ms`, or
    /// - once `max_flush_deadline_ms` has elapsed since `window_started_ms` (non-starving).
    pub fn shouldFlush(now_ms: i64): bool {
        if (_.overflow_pending) return true;
        if (_.pending.count() == 0 || !_.has_window) return false;
        if (now_ms >= _.last_event_ms && (now_ms - _.last_event_ms) >= _.coalesce_window_ms) {
            return true;
        }
        if (now_ms >= _.window_started_ms && (now_ms - _.window_started_ms) >= _.max_flush_deadline_ms) {
            return true;
        }
        return false;
    }

    /// Drains all pending coalesced events (or the collapsed `.Overflow` signal) into an owned batch.
    pub fn flushBatch(*_, alloc: std.mem.Allocator, now_ms: i64): FsFlushBatch ! FsWatchError {
        let batch = FsFlushBatch.init(alloc, now_ms);
        batch.overflow_count = _.overflow_count;

        if (_.overflow_pending) {
            batch.overflowed = true;
            batch.events.reserve(1) catch return FsWatchError.OutOfMemory;
            let empty_path = OwnedStr.init(alloc);
            batch.events.appendAssumeCapacity(CoalescedFsEvent{
                kind: FsEventKind.Overflow,
                rel_path: move empty_path,
                first_seen_ms: _.window_started_ms,
                last_seen_ms: now_ms,
                active: true,
            });
            _.overflow_pending = false;
            _.has_window = false;
            _.window_started_ms = 0;
            _.last_event_ms = 0;
            return batch;
        }

        const count = _.pending.count();
        if (count == 0) {
            _.has_window = false;
            _.window_started_ms = 0;
            _.last_event_ms = 0;
            return batch;
        }

        let order = ManagedVec<FlushOrderItem>.init(alloc);
        order.reserve(count) catch return FsWatchError.OutOfMemory;

        const slots = _.pending.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (_.pending.isOccupied(s)) {
                const entry = _.pending.valueAt(s);
                order.appendAssumeCapacity(FlushOrderItem{
                    slot: s,
                    seq: entry.seq,
                });
            }
        }
        sortFlushOrder(order.asMutSlice());

        batch.events.reserve(order.length()) catch return FsWatchError.OutOfMemory;
        let idx: usize = 0;
        const ordered_items = order.asSlice();
        while (idx < ordered_items.len) : (idx += 1) {
            const slot = ordered_items[idx].slot;
            const entry = _.pending.valueAt(slot);
            const key = _.pending.keyAt(slot);
            let owned_path = OwnedStr.fromSlice(alloc, key) catch return FsWatchError.OutOfMemory;
            batch.events.appendAssumeCapacity(CoalescedFsEvent{
                kind: entry.kind,
                rel_path: move owned_path,
                first_seen_ms: entry.first_seen_ms,
                last_seen_ms: entry.last_seen_ms,
                active: true,
            });
        }

        _.pending.clearRetainingCapacity();
        _.has_window = false;
        _.window_started_ms = 0;
        _.last_event_ms = 0;
        return batch;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        if (_.active) {
            _.pending.deinit();
            _.active = false;
        }
    }
}

// ============================================================================
// 4. Delivery Health Canary (`WatchDeliveryCanary`)
// ============================================================================

/// Liveness canary for OS file-watcher event delivery.
/// Tracks synthetic probe dispatches and transitions to `DeliveryHealth.Stalled` when an active
/// probe goes unanswered past `timeout_ms`, signaling the host to restart the watcher backend.
pub struct WatchDeliveryCanary {
    pub probe_id: u64 = 0,
    pub probe_sent_ms: i64 = 0,
    pub last_delivered_ms: i64 = 0,
    pub consecutive_misses: u32 = 0,
    pub timeout_ms: i64 = DEFAULT_CANARY_TIMEOUT_MS,
    pub max_consecutive_misses: u32 = 1,
    pub health: DeliveryHealth = DeliveryHealth.Unknown,
    pub probe_pending: bool = false,
    pub stall_started_ms: i64 = 0,
    probe_timed_out: bool = false,

    pub static fn init(timeout_ms: i64): WatchDeliveryCanary {
        return WatchDeliveryCanary.initWithThreshold(timeout_ms, 1);
    }

    pub static fn initDefault(): WatchDeliveryCanary {
        return WatchDeliveryCanary.init(DEFAULT_CANARY_TIMEOUT_MS);
    }

    pub static fn initWithThreshold(timeout_ms: i64, max_consecutive_misses: u32): WatchDeliveryCanary {
        const clamped_timeout: i64 = if (timeout_ms <= 0) 1 else timeout_ms;
        const clamped_misses: u32 = if (max_consecutive_misses == 0) 1 else max_consecutive_misses;
        return WatchDeliveryCanary{
            probe_id: 0,
            probe_sent_ms: 0,
            last_delivered_ms: 0,
            consecutive_misses: 0,
            timeout_ms: clamped_timeout,
            max_consecutive_misses: clamped_misses,
            health: DeliveryHealth.Unknown,
            probe_pending: false,
            stall_started_ms: 0,
            probe_timed_out: false,
        };
    }

    /// Starts tracking an outgoing canary probe.
    pub fn startProbe(*_, probe_id: u64, now_ms: i64) {
        _.probe_id = probe_id;
        _.probe_sent_ms = now_ms;
        _.probe_pending = true;
        _.probe_timed_out = false;
    }

    /// Records delivery of `probe_id`, resetting miss counters and marking health as `Healthy`.
    /// Stale/mismatched probe IDs are ignored so old responses cannot mask an active stall.
    pub fn recordProbeDelivered(*_, probe_id: u64, now_ms: i64) {
        if (_.probe_id != probe_id) return;
        _.probe_pending = false;
        _.probe_timed_out = false;
        _.last_delivered_ms = now_ms;
        _.consecutive_misses = 0;
        _.stall_started_ms = 0;
        _.health = DeliveryHealth.Healthy;
    }

    /// Notes any real OS watcher delivery, proving liveness and clearing stall state.
    pub fn recordNativeDelivery(*_, now_ms: i64) {
        _.last_delivered_ms = now_ms;
        _.consecutive_misses = 0;
        _.stall_started_ms = 0;
        _.probe_timed_out = false;
        _.health = DeliveryHealth.Healthy;
    }

    /// Evaluates delivery health at `now_ms`. Transitions to `DeliveryHealth.Stalled` once an
    /// unanswered probe passes `timeout_ms` (and reaches `max_consecutive_misses`).
    pub fn evaluateHealth(*_, now_ms: i64): DeliveryHealth {
        if (_.probe_pending && now_ms >= _.probe_sent_ms) {
            const elapsed = now_ms - _.probe_sent_ms;
            if (elapsed >= _.timeout_ms && !_.probe_timed_out) {
                _.probe_timed_out = true;
                _.consecutive_misses += 1;
                if (_.consecutive_misses >= _.max_consecutive_misses) {
                    if (_.health != DeliveryHealth.Stalled) {
                        _.stall_started_ms = now_ms;
                    }
                    _.health = DeliveryHealth.Stalled;
                }
            }
        }
        return _.health;
    }

    pub fn shouldRestartWatcher(): bool {
        return _.health == DeliveryHealth.Stalled;
    }

    pub fn reset(*_) {
        _.probe_id = 0;
        _.probe_sent_ms = 0;
        _.consecutive_misses = 0;
        _.health = DeliveryHealth.Unknown;
        _.probe_pending = false;
        _.probe_timed_out = false;
        _.stall_started_ms = 0;
    }
}

// ============================================================================
// 5. NDJSON Protocol Codec (with U+2028/U+2029 JS Line-Splitter Escaping)
// ============================================================================

fn appendHexByte(out: *OwnedBytes, byte: u8): void ! FsWatchError {
    const digits: []const u8 = "0123456789abcdef";
    out.appendByte(digits[(byte >> 4) & 0x0F]) catch return FsWatchError.OutOfMemory;
    out.appendByte(digits[byte & 0x0F]) catch return FsWatchError.OutOfMemory;
}

fn appendJsonEscapedNdjson(out: *OwnedBytes, src: []const u8): void ! FsWatchError {
    let i: usize = 0;
    while (i < src.len) {
        const c = src[i];
        // Escape UTF-8 U+2028 (E2 80 A8) and U+2029 (E2 80 A9) so JS line readers never split frames.
        if (c == 0xE2 && i + 2 < src.len && src[i + 1] == 0x80 && (src[i + 2] == 0xA8 || src[i + 2] == 0xA9)) {
            if (src[i + 2] == 0xA8) {
                out.appendSlice("\\u2028") catch return FsWatchError.OutOfMemory;
            } else {
                out.appendSlice("\\u2029") catch return FsWatchError.OutOfMemory;
            }
            i += 3;
            continue;
        }
        switch (c) {
            '"' => out.appendSlice("\\\"") catch return FsWatchError.OutOfMemory,
            '\\' => out.appendSlice("\\\\") catch return FsWatchError.OutOfMemory,
            '\n' => out.appendSlice("\\n") catch return FsWatchError.OutOfMemory,
            '\r' => out.appendSlice("\\r") catch return FsWatchError.OutOfMemory,
            '\t' => out.appendSlice("\\t") catch return FsWatchError.OutOfMemory,
            else => {
                if (c < 0x20) {
                    out.appendSlice("\\u00") catch return FsWatchError.OutOfMemory;
                    appendHexByte(out, c)?;
                } else {
                    out.appendByte(c) catch return FsWatchError.OutOfMemory;
                }
            },
        }
        i += 1;
    }
}

/// Encodes a flushed filesystem event batch (or collapsed overflow signal) into a single
/// newline-terminated NDJSON frame.
pub fn encodeFsBatchNdjson(
    alloc: std.mem.Allocator,
    watch_id: u64,
    batch: FsFlushBatch,
): OwnedBytes ! FsWatchError {
    let out = OwnedBytes.init(alloc);
    if (batch.overflowed) {
        out.appendFmt(
            "{{\"op\":\"overflow\",\"id\":{d},\"overflowCount\":{d},\"flushedAtMs\":{d}}}\n",
            .{ watch_id, batch.overflow_count, batch.flushed_at_ms },
        ) catch return FsWatchError.OutOfMemory;
        return out;
    }

    out.appendFmt(
        "{{\"op\":\"events\",\"id\":{d},\"flushedAtMs\":{d},\"events\":[",
        .{ watch_id, batch.flushed_at_ms },
    ) catch return FsWatchError.OutOfMemory;

    const events = batch.events.asSlice();
    let i: usize = 0;
    while (i < events.len) : (i += 1) {
        if (i > 0) {
            out.appendByte(',') catch return FsWatchError.OutOfMemory;
        }
        out.appendSlice("{\"type\":\"") catch return FsWatchError.OutOfMemory;
        out.appendSlice(events[i].kind.asWireName()) catch return FsWatchError.OutOfMemory;
        out.appendSlice("\",\"path\":\"") catch return FsWatchError.OutOfMemory;
        appendJsonEscapedNdjson(*out, events[i].rel_path.asSlice())?;
        out.appendSlice("\"}") catch return FsWatchError.OutOfMemory;
    }

    out.appendSlice("]}\n") catch return FsWatchError.OutOfMemory;
    return out;
}

/// Encodes a watcher delivery health status transition into a single newline-terminated NDJSON frame.
pub fn encodeDeliveryHealthNdjson(
    alloc: std.mem.Allocator,
    watch_id: u64,
    health: DeliveryHealth,
    now_ms: i64,
): OwnedBytes ! FsWatchError {
    let out = OwnedBytes.init(alloc);
    out.appendFmt(
        "{{\"op\":\"delivery-health\",\"id\":{d},\"state\":\"{s}\",\"timestampMs\":{d}}}\n",
        .{ watch_id, health.asWireName(), now_ms },
    ) catch return FsWatchError.OutOfMemory;
    return out;
}
