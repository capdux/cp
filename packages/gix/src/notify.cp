// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Repository filesystem change monitor: watch inventory construction, event classification & coalescing,
// multi-worktree dispatch, overflow recovery, and async notification stream.
// Ported from `src/notify/{mod,inventory,worktrees,asynchronous}.rs`.

const std = @import("std");
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
} from "./types.cp";
import {
    DependencyKind,
    WatchedDependency,
    NotifyLayout,
    WorktreeScope,
    NotifyChanges,
    MetadataScope,
    ClassifyResult,
    notifySamePath,
    notifyStripPrefix,
    notifyIsBeneath,
    classifyDependencies,
    classifyMetadata,
    classifyMetadataScoped,
    classifyWorktreePath,
} from "./notify_classify.cp";
import { repoWorktrees } from "./worktree.cp";

// ---------------------------------------------------------------------------
// Watch Inventory (mirroring `src/notify/inventory.rs`)
// ---------------------------------------------------------------------------

/// Whether a watch target monitors only direct children or the entire subtree.
pub enum WatchMode {
    NonRecursive,
    Recursive,
}

/// A single directory or file registered with a filesystem watcher.
pub struct WatchTarget {
    pub path: []u8,
    pub mode: WatchMode,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.path);
        _.path = emptyU8Slice();
    }
}

/// Deduplicated set of watch targets derived from a repository [`NotifyLayout`].
pub struct WatchInventory {
    pub targets: GixList<WatchTarget>,
    pub ignore_case: bool,

    pub static fn empty(ignore_case: bool) -> WatchInventory {
        return WatchInventory{
            targets: GixList<WatchTarget>.empty(),
            ignore_case: ignore_case,
        };
    }

    /// Add `path` with `mode`, upgrading NonRecursive -> Recursive if already present.
    pub fn addTarget(*_, allocator: std.mem.Allocator, path: []const u8, mode: WatchMode) -> bool {
        if (path.len == 0) return false;
        let i: usize = 0;
        while (i < _.targets.len()) {
            let existing = &_.targets.ptr[i];
            if (notifySamePath(existing.path, path, _.ignore_case)) {
                if (mode == WatchMode.Recursive) {
                    existing.mode = WatchMode.Recursive;
                }
                return true;
            }
            // If already covered by a recursive ancestor, skip redundant child watch
            if (existing.mode == WatchMode.Recursive and notifyIsBeneath(path, existing.path, _.ignore_case)) {
                return true;
            }
            i += 1;
        }
        const dup = dupBytes(allocator, path) orelse return false;
        return _.targets.append(allocator, WatchTarget{ path: dup, mode: mode });
    }

    pub fn len() -> usize {
        return _.targets.len();
    }

    pub fn contains(path: []const u8) -> bool {
        for (t of _.targets.slice()) {
            if (notifySamePath(t.path, path, _.ignore_case)) return true;
        }
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.targets.len()) {
            _.targets.ptr[i].deinit(allocator);
            i += 1;
        }
        _.targets.deinit(allocator);
    }
}

/// Build a [`WatchInventory`] covering `layout`'s git dir, common dir, worktree, and external dependencies.
pub fn buildWatchInventory(
    allocator: std.mem.Allocator,
    layout: *const NotifyLayout,
    watch_worktree: bool,
    ignore_case: bool,
) -> WatchInventory {
    let inv = WatchInventory.empty(ignore_case);
    * = inv.addTarget(allocator, layout.git_dir, WatchMode.NonRecursive);
    * = inv.addTarget(allocator, layout.common_dir, WatchMode.NonRecursive);

    const meta_subdirs: [5][]const u8 = [
        "refs",
        "reftable",
        "info",
        "rebase-merge",
        "sequencer",
    ];
    for (sub of meta_subdirs) {
        if (p := gixJoinPath(allocator, layout.git_dir, sub)) {
            * = inv.addTarget(allocator, p, WatchMode.Recursive);
            freeBytes(allocator, p);
        }
        if (!notifySamePath(layout.git_dir, layout.common_dir, ignore_case)) {
            if (cp := gixJoinPath(allocator, layout.common_dir, sub)) {
                * = inv.addTarget(allocator, cp, WatchMode.Recursive);
                freeBytes(allocator, cp);
            }
        }
    }

    if (wt_dir := gixJoinPath(allocator, layout.common_dir, "worktrees")) {
        * = inv.addTarget(allocator, wt_dir, WatchMode.Recursive);
        freeBytes(allocator, wt_dir);
    }

    if (watch_worktree) {
        if (wt := layout.worktree) {
            * = inv.addTarget(allocator, wt, WatchMode.Recursive);
        }
    }

    for (dep of layout.dependencies.slice()) {
        * = inv.addTarget(allocator, dep.path, WatchMode.NonRecursive);
    }

    return inv;
}

/// Diff between an old and new [`WatchInventory`], listing paths to add and remove.
pub struct InventoryDiff {
    pub to_add: GixList<WatchTarget>,
    pub to_remove: GixList<[]u8>,

    pub fn isEmpty() -> bool {
        return _.to_add.len() == 0 and _.to_remove.len() == 0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.to_add.len()) {
            _.to_add.ptr[i].deinit(allocator);
            i += 1;
        }
        _.to_add.deinit(allocator);
        i = 0;
        while (i < _.to_remove.len()) {
            freeBytes(allocator, _.to_remove.ptr[i]);
            i += 1;
        }
        _.to_remove.deinit(allocator);
    }
}

/// Compute the minimal set of watch additions and removals needed to transition from `old_inv` to `new_inv`.
pub fn diffWatchInventories(
    allocator: std.mem.Allocator,
    old_inv: *const WatchInventory,
    new_inv: *const WatchInventory,
) -> InventoryDiff {
    let diff = InventoryDiff{
        to_add: GixList<WatchTarget>.empty(),
        to_remove: GixList<[]u8>.empty(),
    };
    for (nt of new_inv.targets.slice()) {
        if (!old_inv.contains(nt.path)) {
            if (dup := dupBytes(allocator, nt.path)) {
                * = diff.to_add.append(allocator, WatchTarget{ path: dup, mode: nt.mode });
            }
        }
    }
    for (ot of old_inv.targets.slice()) {
        if (!new_inv.contains(ot.path)) {
            if (dup := dupBytes(allocator, ot.path)) {
                * = diff.to_remove.append(allocator, dup);
            }
        }
    }
    return diff;
}

// ---------------------------------------------------------------------------
// Events, Batches & Options (mirroring `src/notify/mod.rs`)
// ---------------------------------------------------------------------------

/// Kind of raw filesystem event fed into [`RepositoryMonitor`].
pub enum FsEventKind {
    Create,
    Modify,
    Remove,
    Rename,
    Rescan,
}

/// Raw filesystem notification event.
pub struct RawFsEvent {
    pub kind: FsEventKind,
    pub path: []const u8,
    pub secondary_path: ([]const u8)?,

    pub static fn single(kind: FsEventKind, path: []const u8) -> RawFsEvent {
        return RawFsEvent{ kind: kind, path: path, secondary_path: null };
    }

    pub static fn rename(from_path: []const u8, to_path: []const u8) -> RawFsEvent {
        return RawFsEvent{ kind: FsEventKind.Rename, path: from_path, secondary_path: to_path };
    }
}

/// Coalesced batch of repository invalidations ready for consumer processing.
pub struct NotifyBatch {
    pub changes: NotifyChanges,
    pub worktree_paths: GixList<[]u8>,
    pub needs_inventory_refresh: bool,
    pub overflowed: bool,
    pub event_count: usize,

    pub static fn empty() -> NotifyBatch {
        return NotifyBatch{
            changes: NotifyChanges.empty(),
            worktree_paths: GixList<[]u8>.empty(),
            needs_inventory_refresh: false,
            overflowed: false,
            event_count: 0,
        };
    }

    pub fn isEmpty() -> bool {
        return _.changes.isEmpty() and _.worktree_paths.len() == 0 and !_.overflowed;
    }

    pub fn addWorktreePath(*_, allocator: std.mem.Allocator, rel_path: []const u8, max_paths: usize, ignore_case: bool) {
        if (_.changes.worktree_scope == WorktreeScope.All) return;
        for (existing of _.worktree_paths.slice()) {
            if (notifySamePath(existing, rel_path, ignore_case)) return;
        }
        if (max_paths > 0 and _.worktree_paths.len() >= max_paths) {
            // Escalate to full worktree rescan to bound memory
            _.clearWorktreePaths(allocator);
            _.changes.worktree_scope = WorktreeScope.All;
            return;
        }
        if (dup := dupBytes(allocator, rel_path)) {
            * = _.worktree_paths.append(allocator, dup);
            _.changes.worktree_scope = WorktreeScope.Paths;
        }
    }

    fn clearWorktreePaths(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.worktree_paths.len()) {
            freeBytes(allocator, _.worktree_paths.ptr[i]);
            i += 1;
        }
        _.worktree_paths.deinit(allocator);
        _.worktree_paths = GixList<[]u8>.empty();
    }

    pub fn markOverflow(*_, allocator: std.mem.Allocator) {
        _.clearWorktreePaths(allocator);
        _.changes.merge(NotifyChanges.metadataAll());
        _.needs_inventory_refresh = true;
        _.overflowed = true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clearWorktreePaths(allocator);
    }
}

/// Configuration options for [`RepositoryMonitor`].
pub struct MonitorOptions {
    pub debounce_ms: u64,
    pub watch_worktree: bool,
    pub watch_all_worktrees: bool,
    pub ignore_case: bool,
    pub max_worktree_paths: usize,

    pub static fn defaults() -> MonitorOptions {
        return MonitorOptions{
            debounce_ms: 50,
            watch_worktree: true,
            watch_all_worktrees: false,
            ignore_case: false,
            max_worktree_paths: 4096,
        };
    }
}

// ---------------------------------------------------------------------------
// RepositoryMonitor (mirroring `src/notify/mod.rs` & `worktrees.rs`)
// ---------------------------------------------------------------------------

/// Build a [`NotifyLayout`] from a [`Repository`].
pub fn buildNotifyLayoutFromRepo(repo: *const Repository) -> NotifyLayoutRes {
    const alloc = repo.allocator;
    const gd = dupBytes(alloc, repo.git_dir) orelse return NotifyLayoutRes{
        layout: null,
        err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
    };
    const cd = dupBytes(alloc, repo.commonDir()) orelse {
        freeBytes(alloc, gd);
        return NotifyLayoutRes{ layout: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    const idx = gixJoinPath(alloc, repo.git_dir, "index") orelse {
        freeBytes(alloc, gd);
        freeBytes(alloc, cd);
        return NotifyLayoutRes{ layout: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    const wt: ([]u8)? = if (w := repo.work_dir) dupBytes(alloc, w) else null;

    return NotifyLayoutRes{
        layout: NotifyLayout{
            git_dir: gd,
            common_dir: cd,
            index: idx,
            worktree: wt,
            dependencies: GixList<WatchedDependency>.empty(),
        },
        err: GixError.ok(),
    };
}

/// Stateful monitor that classifies, coalesces, and batches filesystem events for a Git repository.
pub struct RepositoryMonitor {
    pub layout: NotifyLayout,
    pub inventory: WatchInventory,
    pub options: MonitorOptions,
    pub pending: NotifyBatch,
    pub scope: MetadataScope,
    pub allocator: std.mem.Allocator,

    pub static fn init(repo: *const Repository, opts: MonitorOptions) -> MonitorInitRes {
        const lres = buildNotifyLayoutFromRepo(repo);
        if (lres.err.isErr() or lres.layout == null) {
            return MonitorInitRes{ monitor: null, err: lres.err };
        }
        const layout = lres.layout.?;
        const eff_opts = MonitorOptions{
            debounce_ms: opts.debounce_ms,
            watch_worktree: opts.watch_worktree,
            watch_all_worktrees: opts.watch_all_worktrees,
            ignore_case: opts.ignore_case or repo.fs_caps.ignore_case,
            max_worktree_paths: opts.max_worktree_paths,
        };
        const inv = buildWatchInventory(repo.allocator, &layout, eff_opts.watch_worktree, eff_opts.ignore_case);
        const scope = if (eff_opts.watch_all_worktrees) MetadataScope.Primary else MetadataScope.SelectedOnly;

        return MonitorInitRes{
            monitor: RepositoryMonitor{
                layout: layout,
                inventory: inv,
                options: eff_opts,
                pending: NotifyBatch.empty(),
                scope: scope,
                allocator: repo.allocator,
            },
            err: GixError.ok(),
        };
    }

    /// Ingest a single path change into the pending coalesced batch.
    pub fn ingestPath(*_, abs_path: []const u8) {
        _.pending.event_count += 1;

        const dep_res = classifyDependencies(abs_path, &_.layout, _.options.ignore_case);
        _.pending.changes.merge(dep_res.changes);
        if (dep_res.refresh_inventory) _.pending.needs_inventory_refresh = true;

        const meta_res = classifyMetadataScoped(abs_path, &_.layout, _.options.ignore_case, _.scope);
        _.pending.changes.merge(meta_res.changes);
        if (meta_res.refresh_inventory) _.pending.needs_inventory_refresh = true;

        if (_.options.watch_worktree) {
            if (wt := _.layout.worktree) {
                // Ignore events inside `.git/` for worktree path tracking
                if (!notifyIsBeneath(abs_path, _.layout.git_dir, _.options.ignore_case)) {
                    if (rel := notifyStripPrefix(abs_path, wt, _.options.ignore_case)) {
                        const wt_res = classifyWorktreePath(abs_path, &_.layout, _.options.ignore_case);
                        _.pending.changes.merge(wt_res.changes);
                        if (wt_res.refresh_inventory) _.pending.needs_inventory_refresh = true;
                        if (rel.len > 0 and wt_res.changes.worktree_scope == WorktreeScope.Paths) {
                            _.pending.addWorktreePath(_.allocator, rel, _.options.max_worktree_paths, _.options.ignore_case);
                        }
                    }
                }
            }
        }
    }

    /// Ingest a raw filesystem event (handling Rescan overflow and Rename dual-path events).
    pub fn ingestEvent(*_, ev: RawFsEvent) {
        if (ev.kind == FsEventKind.Rescan) {
            _.pending.markOverflow(_.allocator);
            return;
        }
        _.ingestPath(ev.path);
        if (sec := ev.secondary_path) {
            _.ingestPath(sec);
        }
    }

    /// Drain and return the currently accumulated batch, resetting internal state for the next cycle.
    pub fn drainBatch(*_) -> NotifyBatch {
        const out = _.pending;
        _.pending = NotifyBatch.empty();
        return out;
    }

    /// Rebuild the watch inventory from the current layout and return the diff of watches to update.
    pub fn refreshInventory(*_) -> InventoryDiff {
        let next_inv = buildWatchInventory(_.allocator, &_.layout, _.options.watch_worktree, _.options.ignore_case);
        const diff = diffWatchInventories(_.allocator, &_.inventory, &next_inv);
        _.inventory.deinit(_.allocator);
        _.inventory = next_inv;
        return diff;
    }

    pub fn deinit(*_) {
        _.pending.deinit(_.allocator);
        _.inventory.deinit(_.allocator);
        _.layout.deinit(_.allocator);
    }
}

// ---------------------------------------------------------------------------
// Asynchronous Queue Adapter (mirroring `src/notify/asynchronous.rs`)
// ---------------------------------------------------------------------------

/// Non-blocking FIFO stream of coalesced [`NotifyBatch`] notifications.
pub struct AsyncNotifyStream {
    pub queue: GixList<NotifyBatch>,
    pub head: usize,
    pub closed: bool,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator) -> AsyncNotifyStream {
        return AsyncNotifyStream{
            queue: GixList<NotifyBatch>.empty(),
            head: 0,
            closed: false,
            allocator: allocator,
        };
    }

    pub fn push(*_, batch: NotifyBatch) -> bool {
        if (_.closed) return false;
        return _.queue.append(_.allocator, batch);
    }

    pub fn pollNext(*_) -> NotifyBatch? {
        if (_.head >= _.queue.len()) return null;
        const idx = _.head;
        _.head += 1;
        return _.queue.ptr[idx];
    }

    pub fn pendingCount() -> usize {
        if (_.head >= _.queue.len()) return 0;
        return _.queue.len() - _.head;
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn deinit(*_) {
        let i = _.head;
        while (i < _.queue.len()) {
            _.queue.ptr[i].deinit(_.allocator);
            i += 1;
        }
        _.queue.deinit(_.allocator);
    }
}

// ---------------------------------------------------------------------------
// Result Structs
// ---------------------------------------------------------------------------

pub struct NotifyLayoutRes {
    pub layout: NotifyLayout?,
    pub err: GixError,
}

pub struct MonitorInitRes {
    pub monitor: RepositoryMonitor?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.monitor != null;
    }
}

// ---------------------------------------------------------------------------
// Extended Debouncing, Metrics & Multi-Worktree Monitor Coordination
// (mirroring remaining sections of `src/notify/{mod,worktrees,inventory}.rs`)
// ---------------------------------------------------------------------------

/// Timestamp-based debounce window for batching bursts of filesystem events.
pub struct DebounceWindow {
    pub debounce_ms: u64,
    pub max_wait_ms: u64,
    pub first_event_ms: u64?,
    pub last_event_ms: u64?,

    pub static fn init(debounce_ms: u64, max_wait_ms: u64) -> DebounceWindow {
        return DebounceWindow{
            debounce_ms: debounce_ms,
            max_wait_ms: max_wait_ms,
            first_event_ms: null,
            last_event_ms: null,
        };
    }

    pub fn recordEvent(*_, now_ms: u64) {
        if (_.first_event_ms == null) {
            _.first_event_ms = now_ms;
        }
        _.last_event_ms = now_ms;
    }

    /// Return `true` when enough quiet time has elapsed since the last event,
    /// or when `max_wait_ms` has been exceeded since the first event.
    pub fn isReady(now_ms: u64) -> bool {
        const last = _.last_event_ms orelse return false;
        const first = _.first_event_ms orelse return false;
        if (now_ms >= last and (now_ms - last) >= _.debounce_ms) return true;
        if (_.max_wait_ms > 0 and now_ms >= first and (now_ms - first) >= _.max_wait_ms) return true;
        return false;
    }

    pub fn reset(*_) {
        _.first_event_ms = null;
        _.last_event_ms = null;
    }
}

/// Telemetry counters for a [`RepositoryMonitor`] or [`MultiWorktreeMonitor`].
pub struct NotifyMonitorStats {
    pub events_ingested: u64,
    pub batches_emitted: u64,
    pub overflows: u64,
    pub inventory_refreshes: u64,
    pub noise_events_skipped: u64,

    pub static fn empty() -> NotifyMonitorStats {
        return NotifyMonitorStats{
            events_ingested: 0,
            batches_emitted: 0,
            overflows: 0,
            inventory_refreshes: 0,
            noise_events_skipped: 0,
        };
    }
}

/// Per-worktree pending state tracked by [`MultiWorktreeMonitor`].
pub struct LinkedWorktreeSlot {
    pub id: []u8,
    pub git_dir: []u8,
    pub work_dir: ([]u8)?,
    pub pending: NotifyBatch,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.id);
        freeBytes(allocator, _.git_dir);
        if (wd := _.work_dir) freeBytes(allocator, wd);
        _.pending.deinit(allocator);
        _.id = emptyU8Slice();
        _.git_dir = emptyU8Slice();
        _.work_dir = null;
    }
}

/// Coordinates filesystem monitoring across a primary repository and all of its linked worktrees.
pub struct MultiWorktreeMonitor {
    pub primary: RepositoryMonitor,
    pub linked: GixList<LinkedWorktreeSlot>,
    pub debounce: DebounceWindow,
    pub stats: NotifyMonitorStats,

    pub static fn init(repo: *const Repository, opts: MonitorOptions) -> MultiMonitorInitRes {
        const eff_opts = MonitorOptions{
            debounce_ms: opts.debounce_ms,
            watch_worktree: opts.watch_worktree,
            watch_all_worktrees: true,
            ignore_case: opts.ignore_case,
            max_worktree_paths: opts.max_worktree_paths,
        };
        const mres = RepositoryMonitor.init(repo, eff_opts);
        if (mres.err.isErr() or mres.monitor == null) {
            return MultiMonitorInitRes{ monitor: null, err: mres.err };
        }
        let mon = MultiWorktreeMonitor{
            primary: mres.monitor.?,
            linked: GixList<LinkedWorktreeSlot>.empty(),
            debounce: DebounceWindow.init(eff_opts.debounce_ms, eff_opts.debounce_ms * 10),
            stats: NotifyMonitorStats.empty(),
        };
        mon.discoverLinkedWorktrees(repo);
        return MultiMonitorInitRes{ monitor: mon, err: GixError.ok() };
    }

    /// Populate linked worktree slots from `<common_dir>/worktrees/*`.
    pub fn discoverLinkedWorktrees(*_, repo: *const Repository) {
        const alloc = _.primary.allocator;
        const lres = repoWorktrees(repo);
        if (lres.err.isErr()) return;
        let proxies = lres.proxies;
        defer {
            let i: usize = 0;
            while (i < proxies.len()) {
                proxies.ptr[i].deinit();
                i += 1;
            }
            proxies.deinit(alloc);
        }

        for (p of proxies.slice()) {
            const id_dup = dupBytes(alloc, p.id()) orelse continue;
            const gd_dup = dupBytes(alloc, p.gitDir()) orelse {
                freeBytes(alloc, id_dup);
                continue;
            };
            const bres = p.base(alloc);
            const wd_opt: ([]u8)? = if (bres.err.isOk()) bres.path else null;

            if (wd := wd_opt) {
                if (_.primary.options.watch_worktree) {
                    * = _.primary.inventory.addTarget(alloc, wd, WatchMode.Recursive);
                }
            }
            * = _.primary.inventory.addTarget(alloc, gd_dup, WatchMode.NonRecursive);

            * = _.linked.append(alloc, LinkedWorktreeSlot{
                id: id_dup,
                git_dir: gd_dup,
                work_dir: wd_opt,
                pending: NotifyBatch.empty(),
            });
        }
    }

    /// Ingest a raw event with timestamp `now_ms`, routing it to the primary or matching linked worktree.
    pub fn ingestEventAt(*_, ev: RawFsEvent, now_ms: u64) {
        _.stats.events_ingested += 1;
        _.debounce.recordEvent(now_ms);

        if (ev.kind == FsEventKind.Rescan) {
            _.stats.overflows += 1;
            _.primary.pending.markOverflow(_.primary.allocator);
            let i: usize = 0;
            while (i < _.linked.len()) {
                _.linked.ptr[i].pending.markOverflow(_.primary.allocator);
                i += 1;
            }
            return;
        }

        const ic = _.primary.options.ignore_case;
        let matched_linked = false;
        let i: usize = 0;
        while (i < _.linked.len()) {
            const slot = &_.linked.ptr[i];
            if (notifyIsBeneath(ev.path, slot.git_dir, ic)) {
                slot.pending.event_count += 1;
                slot.pending.changes.references = true;
                slot.pending.changes.index = true;
                matched_linked = true;
            } else if (wd := slot.work_dir) {
                if (rel := notifyStripPrefix(ev.path, wd, ic)) {
                    slot.pending.event_count += 1;
                    if (rel.len > 0) {
                        slot.pending.addWorktreePath(_.primary.allocator, rel, _.primary.options.max_worktree_paths, ic);
                    }
                    matched_linked = true;
                }
            }
            i += 1;
        }

        if (!matched_linked) {
            _.primary.ingestEvent(ev);
        }
    }

    /// Return the number of linked worktrees currently tracked.
    pub fn linkedWorktreeCount() -> usize {
        return _.linked.len();
    }

    /// Drain the primary repository's pending batch if the debounce window is ready.
    pub fn pollPrimaryBatch(*_, now_ms: u64) -> NotifyBatch? {
        if (!_.debounce.isReady(now_ms)) return null;
        if (_.primary.pending.isEmpty()) return null;
        _.debounce.reset();
        _.stats.batches_emitted += 1;
        return _.primary.drainBatch();
    }

    pub fn deinit(*_) {
        const alloc = _.primary.allocator;
        let i: usize = 0;
        while (i < _.linked.len()) {
            _.linked.ptr[i].deinit(alloc);
            i += 1;
        }
        _.linked.deinit(alloc);
        _.primary.deinit();
    }
}

pub struct MultiMonitorInitRes {
    pub monitor: MultiWorktreeMonitor?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.monitor != null;
    }
}
