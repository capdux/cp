// Event aggregation, delta/full protobuf snapshot builder, and retention cleanup (src/aggregator/mod.rs).

const std = @import("std");
import {
    Timestamp, Id, MetaId, SpanId, Field, Location, Metadata, NewMetadata,
    RegisterMetadata, ConsoleTask, TaskKind, TaskStats, TaskStatsEntry, TaskUpdate,
    TaskDetails, PollTimesHistogram, Resource, ResourceKind, ResourceStats,
    ResourceStatsEntry, ResourceUpdate, PollOp, AsyncOp, AsyncOpStats,
    AsyncOpStatsEntry, AsyncOpUpdate, Update, Temporality, State,
} from "../../console-api/src/index.cp";
import {
    TimeAnchor, TaskStatsRecorder, ResourceStatsRecorder, AsyncOpStatsRecorder, WakeOp,
} from "./stats.cp";
import { AttributeUpdate } from "./attribute.cp";
import { ShrinkPolicy } from "./shrink.cp";

pub const MAX_MESSAGE_SIZE: usize = 4 * 1024 * 1024;

pub enum Include: u8 {
    UpdatedOnly,
    All,
}

/// Counts of dropped events per category when ring/event buffers overflow.
pub struct EventCounts {
    tasks: u64 = 0,
    resources: u64 = 0,
    async_ops: u64 = 0,
    metadata: u64 = 0,

    pub static fn init(): EventCounts { return EventCounts{}; }

    pub fn total(): u64 {
        return _.tasks + _.resources + _.async_ops + _.metadata;
    }

    pub fn reset(*_) {
        _.tasks = 0;
        _.resources = 0;
        _.async_ops = 0;
        _.metadata = 0;
    }
}

/// Stored metadata for a tracked Tokio task.
pub struct TaskRecord {
    id: u64 = 0,
    meta_id: u64 = 0,
    kind: TaskKind = .Spawn,
    fields: std.ArrayList(Field) = std.ArrayList(Field).empty,
    parents: std.ArrayList(u64) = std.ArrayList(u64).empty,
    location: Location? = null,
    stats: TaskStatsRecorder = TaskStatsRecorder.init(0, 1_000_000_000, 1_000_000_000),
    sent_new: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.fields.items) f.deinit(alloc);
        _.fields.deinit(alloc);
        _.parents.deinit(alloc);
        if (*loc := _.location) loc.deinit(alloc);
    }

    pub fn toProtoTask(alloc: std.mem.Allocator): ConsoleTask! {
        let task = ConsoleTask{
            id: Id.fromU64(_.id),
            metadata: MetaId.fromU64(_.meta_id),
            kind: @intFromEnum(_.kind),
        };
        errdefer task.deinit(alloc);
        for (p of _.parents.items) {
            task.parents.append(alloc, SpanId.fromU64(p))?;
        }
        if (loc := _.location) {
            let file_dup: ([]const u8)? = null;
            if (f := loc.file) file_dup = unsafe { alloc.dupe(u8, f) }?;
            let mod_dup: ([]const u8)? = null;
            if (m := loc.module_path) mod_dup = unsafe { alloc.dupe(u8, m) }?;
            task.location = Location.init(file_dup, mod_dup, loc.line, loc.column);
        }
        return task;
    }
}

/// Stored metadata for a tracked Tokio resource.
pub struct ResourceRecord {
    id: u64 = 0,
    meta_id: u64 = 0,
    concrete_type: []u8 = [],
    kind: ResourceKind = ResourceKind.fromKnown(.Timer),
    location: Location? = null,
    parent_resource_id: u64? = null,
    is_internal: bool = false,
    stats: ResourceStatsRecorder = ResourceStatsRecorder.init(0, false, null),
    sent_new: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.concrete_type.len > 0) { unsafe { alloc.free(_.concrete_type); } _.concrete_type = []; }
        _.kind.deinit(alloc);
        if (*loc := _.location) loc.deinit(alloc);
        _.stats.deinit(alloc);
    }

    pub fn toProtoResource(alloc: std.mem.Allocator): Resource! {
        const ct = unsafe { alloc.dupe(u8, _.concrete_type) }?;
        errdefer { unsafe { alloc.free(ct); } }
        let k = _.kind;
        if (k.tag == .Other && k.other.len > 0) {
            k.other = unsafe { alloc.dupe(u8, k.other) }?;
        }
        errdefer k.deinit(alloc);
        let pid: Id? = null;
        if (p := _.parent_resource_id) pid = Id.fromU64(p);
        return Resource{
            id: Id.fromU64(_.id),
            metadata: MetaId.fromU64(_.meta_id),
            concrete_type: ct,
            kind: k,
            parent_resource_id: pid,
            is_internal: _.is_internal,
        };
    }
}

/// Stored metadata for a tracked Tokio async operation.
pub struct AsyncOpRecord {
    id: u64 = 0,
    meta_id: u64 = 0,
    source: []u8 = [],
    parent_async_op_id: u64? = null,
    resource_id: u64? = null,
    stats: AsyncOpStatsRecorder = AsyncOpStatsRecorder.init(0),
    sent_new: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.source.len > 0) { unsafe { alloc.free(_.source); } _.source = []; }
        _.stats.deinit(alloc);
    }

    pub fn toProtoAsyncOp(alloc: std.mem.Allocator): AsyncOp! {
        const src = unsafe { alloc.dupe(u8, _.source) }?;
        errdefer { unsafe { alloc.free(src); } }
        let pid: Id? = null;
        if (p := _.parent_async_op_id) pid = Id.fromU64(p);
        let rid: Id? = null;
        if (r := _.resource_id) rid = Id.fromU64(r);
        return AsyncOp{
            id: Id.fromU64(_.id),
            metadata: MetaId.fromU64(_.meta_id),
            source: src,
            parent_async_op_id: pid,
            resource_id: rid,
        };
    }
}

/// Recorded poll operation waiting to be flushed in the next `ResourceUpdate`.
pub struct PollOpRecord {
    meta_id: u64 = 0,
    resource_id: u64 = 0,
    name: []u8 = [],
    task_id: u64 = 0,
    async_op_id: u64 = 0,
    is_ready: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) { unsafe { alloc.free(_.name); } _.name = []; }
    }

    pub fn toProto(alloc: std.mem.Allocator): PollOp! {
        return PollOp{
            metadata: MetaId.fromU64(_.meta_id),
            resource_id: Id.fromU64(_.resource_id),
            name: unsafe { alloc.dupe(u8, _.name) }?,
            task_id: Id.fromU64(_.task_id),
            async_op_id: Id.fromU64(_.async_op_id),
            is_ready: _.is_ready,
        };
    }
}

/// Central Tokio Console Aggregator (src/aggregator/mod.rs `Aggregator`).
/// Maintains live and recently-closed tasks, resources, async ops, poll ops,
/// and metadata, producing incremental or full `console-api` `Update` snapshots.
pub struct Aggregator {
    anchor: TimeAnchor = TimeAnchor.init(0, Timestamp.zero()),
    retention_ns: u64 = 6_000_000_000,
    poll_max_ns: u64 = 1_000_000_000,
    scheduled_max_ns: u64 = 1_000_000_000,
    temporality: Temporality = .Live,
    tasks: std.ArrayList(TaskRecord) = std.ArrayList(TaskRecord).empty,
    resources: std.ArrayList(ResourceRecord) = std.ArrayList(ResourceRecord).empty,
    async_ops: std.ArrayList(AsyncOpRecord) = std.ArrayList(AsyncOpRecord).empty,
    pending_poll_ops: std.ArrayList(PollOpRecord) = std.ArrayList(PollOpRecord).empty,
    dropped_counts: EventCounts = EventCounts.init(),
    shrink_policy: ShrinkPolicy = ShrinkPolicy.init(),
    publish_count: u64 = 0,

    pub static fn init(anchor: TimeAnchor, retention_ms: u64, poll_max_ns: u64, scheduled_max_ns: u64): Aggregator {
        return Aggregator{
            anchor: anchor,
            retention_ns: retention_ms * 1_000_000,
            poll_max_ns: poll_max_ns,
            scheduled_max_ns: scheduled_max_ns,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*t of _.tasks.items) t.deinit(alloc);
        _.tasks.deinit(alloc);
        for (*r of _.resources.items) r.deinit(alloc);
        _.resources.deinit(alloc);
        for (*a of _.async_ops.items) a.deinit(alloc);
        _.async_ops.deinit(alloc);
        for (*p of _.pending_poll_ops.items) p.deinit(alloc);
        _.pending_poll_ops.deinit(alloc);
    }

    pub fn pause(*_) { _.temporality = .Paused; }
    pub fn resumeLive(*_) { _.temporality = .Live; }
    pub fn isPaused(): bool { return _.temporality == .Paused; }
    pub fn state(): State { return State{ temporality: @intFromEnum(_.temporality) }; }

    pub fn taskCount(): usize { return _.tasks.items.len; }
    pub fn resourceCount(): usize { return _.resources.items.len; }
    pub fn asyncOpCount(): usize { return _.async_ops.items.len; }

    pub fn registerTask(*_, alloc: std.mem.Allocator, id: u64, meta_id: u64, kind: TaskKind, at_ns: u64, location: Location?): !void {
        const rec = TaskRecord{
            id: id,
            meta_id: meta_id,
            kind: kind,
            location: location,
            stats: TaskStatsRecorder.init(at_ns, _.poll_max_ns, _.scheduled_max_ns),
            sent_new: false,
        };
        _.tasks.append(alloc, rec)?;
    }

    pub fn findTask(*_, id: u64): (*TaskRecord)? {
        for (i of 0.._.tasks.items.len) {
            if (_.tasks.items[i].id == id) return &_.tasks.items[i];
        }
        return null;
    }

    pub fn recordTaskWake(*_, id: u64, op: WakeOp, at_ns: u64, is_self_wake: bool): bool {
        if (t := _.findTask(id)) {
            t.stats.recordWakeOp(op, at_ns, is_self_wake);
            return true;
        }
        return false;
    }

    pub fn recordTaskEnter(*_, id: u64, at_ns: u64): bool {
        if (t := _.findTask(id)) {
            t.stats.startPoll(at_ns);
            return true;
        }
        return false;
    }

    pub fn recordTaskExit(*_, id: u64, at_ns: u64): bool {
        if (t := _.findTask(id)) {
            t.stats.endPoll(at_ns);
            return true;
        }
        return false;
    }

    pub fn recordTaskClose(*_, id: u64, at_ns: u64): bool {
        if (t := _.findTask(id)) {
            t.stats.dropTask(at_ns);
            return true;
        }
        return false;
    }

    pub fn registerResource(
        *_,
        alloc: std.mem.Allocator,
        id: u64,
        meta_id: u64,
        concrete_type: []const u8,
        kind: ResourceKind,
        parent_id: u64?,
        is_internal: bool,
        inherit_child_attrs: bool,
        at_ns: u64,
    ): !void {
        const ct_copy = unsafe { alloc.dupe(u8, concrete_type) }?;
        errdefer { unsafe { alloc.free(ct_copy); } }
        const rec = ResourceRecord{
            id: id,
            meta_id: meta_id,
            concrete_type: ct_copy,
            kind: kind,
            parent_resource_id: parent_id,
            is_internal: is_internal,
            stats: ResourceStatsRecorder.init(at_ns, inherit_child_attrs, parent_id),
            sent_new: false,
        };
        _.resources.append(alloc, rec)?;
    }

    pub fn findResource(*_, id: u64): (*ResourceRecord)? {
        for (i of 0.._.resources.items.len) {
            if (_.resources.items[i].id == id) return &_.resources.items[i];
        }
        return null;
    }

    pub fn updateResourceAttribute(*_, alloc: std.mem.Allocator, id: u64, upd: AttributeUpdate): bool! {
        if (r := _.findResource(id)) {
            r.stats.updateAttribute(alloc, upd)?;
            return true;
        }
        return false;
    }

    pub fn recordResourceClose(*_, id: u64, at_ns: u64): bool {
        if (r := _.findResource(id)) {
            r.stats.dropResource(at_ns);
            return true;
        }
        return false;
    }

    pub fn registerAsyncOp(
        *_,
        alloc: std.mem.Allocator,
        id: u64,
        meta_id: u64,
        source: []const u8,
        parent_id: u64?,
        resource_id: u64?,
        at_ns: u64,
    ): !void {
        const src_copy = unsafe { alloc.dupe(u8, source) }?;
        errdefer { unsafe { alloc.free(src_copy); } }
        const rec = AsyncOpRecord{
            id: id,
            meta_id: meta_id,
            source: src_copy,
            parent_async_op_id: parent_id,
            resource_id: resource_id,
            stats: AsyncOpStatsRecorder.init(at_ns),
            sent_new: false,
        };
        _.async_ops.append(alloc, rec)?;
    }

    pub fn findAsyncOp(*_, id: u64): (*AsyncOpRecord)? {
        for (i of 0.._.async_ops.items.len) {
            if (_.async_ops.items[i].id == id) return &_.async_ops.items[i];
        }
        return null;
    }

    pub fn recordPollOp(*_, alloc: std.mem.Allocator, meta_id: u64, resource_id: u64, name: []const u8, task_id: u64, async_op_id: u64, is_ready: bool): !void {
        _.pending_poll_ops.append(alloc, PollOpRecord{
            meta_id: meta_id,
            resource_id: resource_id,
            name: unsafe { alloc.dupe(u8, name) }?,
            task_id: task_id,
            async_op_id: async_op_id,
            is_ready: is_ready,
        })?;
    }

    /// Build a `console-api` `Update` containing either all tracked entities
    /// (for a newly connected subscriber) or only entities modified since the
    /// last publish.
    pub fn buildUpdate(*_, alloc: std.mem.Allocator, now_ns: u64, include: Include): Update! {
        let task_upd = TaskUpdate{ dropped_events: _.dropped_counts.tasks };
        errdefer task_upd.deinit(alloc);
        for (*t of _.tasks.items) {
            if (include == .All || !t.sent_new) {
                task_upd.new_tasks.append(alloc, t.toProtoTask(alloc)?)?;
                if (include == .UpdatedOnly) t.sent_new = true;
            }
            if (include == .All || t.stats.isUnsent()) {
                task_upd.stats_update.append(alloc, TaskStatsEntry{
                    key: t.id,
                    value: t.stats.toProto(_.anchor),
                })?;
                if (include == .UpdatedOnly) * = t.stats.takeUnsent();
            }
        }

        let res_upd = ResourceUpdate{ dropped_events: _.dropped_counts.resources };
        errdefer res_upd.deinit(alloc);
        for (*r of _.resources.items) {
            if (include == .All || !r.sent_new) {
                res_upd.new_resources.append(alloc, r.toProtoResource(alloc)?)?;
                if (include == .UpdatedOnly) r.sent_new = true;
            }
            if (include == .All || r.stats.isUnsent()) {
                res_upd.stats_update.append(alloc, ResourceStatsEntry{
                    key: r.id,
                    value: r.stats.toProto(alloc, _.anchor)?,
                })?;
                if (include == .UpdatedOnly) * = r.stats.takeUnsent();
            }
        }
        for (p of _.pending_poll_ops.items) {
            res_upd.new_poll_ops.append(alloc, p.toProto(alloc)?)?;
        }
        if (include == .UpdatedOnly) {
            for (*p of _.pending_poll_ops.items) p.deinit(alloc);
            _.pending_poll_ops.clearRetainingCapacity();
        }

        let op_upd = AsyncOpUpdate{ dropped_events: _.dropped_counts.async_ops };
        errdefer op_upd.deinit(alloc);
        for (*a of _.async_ops.items) {
            if (include == .All || !a.sent_new) {
                op_upd.new_async_ops.append(alloc, a.toProtoAsyncOp(alloc)?)?;
                if (include == .UpdatedOnly) a.sent_new = true;
            }
            if (include == .All || a.stats.isUnsent()) {
                op_upd.stats_update.append(alloc, AsyncOpStatsEntry{
                    key: a.id,
                    value: a.stats.toProto(alloc, _.anchor)?,
                })?;
                if (include == .UpdatedOnly) * = a.stats.takeUnsent();
            }
        }

        if (include == .UpdatedOnly) {
            _.publish_count += 1;
        }

        return Update{
            now: _.anchor.toTimestamp(now_ns),
            task_update: task_upd,
            resource_update: res_upd,
            async_op_update: op_upd,
        };
    }

    /// Build a `TaskDetails` snapshot (including poll & scheduled duration histograms)
    /// for a specific task ID.
    pub fn buildTaskDetails(*_, alloc: std.mem.Allocator, task_id: u64, now_ns: u64): TaskDetails?! {
        const t = _.findTask(task_id) orelse return null;
        return TaskDetails{
            task_id: Id.fromU64(task_id),
            now: _.anchor.toTimestamp(now_ns),
            poll_times_histogram: PollTimesHistogram{
                tag: .Histogram,
                histogram: t.stats.pollDurationHistogram(alloc)?,
            },
            scheduled_times_histogram: t.stats.scheduledDurationHistogram(alloc)?,
        };
    }

    /// Drop closed tasks, resources, and async ops whose `dropped_at + retention_ns <= now_ns`.
    /// Returns the total number of purged entities.
    pub fn cleanupClosed(*_, alloc: std.mem.Allocator, now_ns: u64): usize {
        let purged: usize = 0;

        let t_write: usize = 0;
        for (i of 0.._.tasks.items.len) {
            const t = _.tasks.items[i];
            if (da := t.stats.droppedAt()) {
                if (now_ns >= da + _.retention_ns) {
                    let dropped_t = t;
                    dropped_t.deinit(alloc);
                    purged += 1;
                    continue;
                }
            }
            _.tasks.items[t_write] = t;
            t_write += 1;
        }
        _.tasks.items.len = t_write;

        let r_write: usize = 0;
        for (i of 0.._.resources.items.len) {
            const r = _.resources.items[i];
            if (da := r.stats.droppedAt()) {
                if (now_ns >= da + _.retention_ns) {
                    let dropped_r = r;
                    dropped_r.deinit(alloc);
                    purged += 1;
                    continue;
                }
            }
            _.resources.items[r_write] = r;
            r_write += 1;
        }
        _.resources.items.len = r_write;

        let a_write: usize = 0;
        for (i of 0.._.async_ops.items.len) {
            const a = _.async_ops.items[i];
            if (da := a.stats.droppedAt()) {
                if (now_ns >= da + _.retention_ns) {
                    let dropped_a = a;
                    dropped_a.deinit(alloc);
                    purged += 1;
                    continue;
                }
            }
            _.async_ops.items[a_write] = a;
            a_write += 1;
        }
        _.async_ops.items.len = a_write;

        return purged;
    }
}
