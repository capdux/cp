import { nowUnixNs } from "./exec.cp";
import { JakeError } from "./logger.cp";
import { Jake } from "./jake.cp";
import { computeExecutionPlan } from "./dag.cp";
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

pub enum TaskEventKind {
    Start,
    Complete,
    Skip,
    Error,
}

pub struct TaskEvent {
    pub kind: TaskEventKind = TaskEventKind.Start,
    pub task_name: []u8 = "",
    pub timestamp_ns: i128 = 0,
    pub duration_ms: f64 = 0.0,
    pub detail: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.task_name.len > 0) unsafe { allocator.free(_.task_name); }
        if (_.detail.len > 0) unsafe { allocator.free(_.detail); }
    }
}

pub type TaskEventListenerFn = fn (ev: *const TaskEvent) void;

/// Lifecycle event emitter & recorder for Jake task execution (`start`, `complete`, `skip`, `error`).
pub struct TaskEventBus {
    pub history: ManagedVec<TaskEvent> = ManagedVec<TaskEvent>.init(std.heap.page_allocator),
    pub listeners: ManagedVec<TaskEventListenerFn> = ManagedVec<TaskEventListenerFn>.init(std.heap.page_allocator),

    pub static fn init(): TaskEventBus {
        return TaskEventBus{
            history: ManagedVec<TaskEvent>.init(std.heap.page_allocator),
            listeners: ManagedVec<TaskEventListenerFn>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.history.items.len) {
            _.history.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.history.deinit();
        _.listeners.deinit();
    }

    pub fn on(*_, allocator: std.mem.Allocator, listener: TaskEventListenerFn): !void {
        if (_.listeners.buf.len == 0) _.listeners.alloc = allocator;
        try _.listeners.push(listener);
    }

    pub fn emit(
        *_,
        allocator: std.mem.Allocator,
        kind: TaskEventKind,
        task_name: []const u8,
        duration_ms: f64,
        detail: []const u8,
    ): !void {
        if (_.history.buf.len == 0) _.history.alloc = allocator;
        const ev = TaskEvent{
            kind: kind,
            task_name: try unsafe { allocator.dupe(u8, task_name) },
            timestamp_ns: @as(i128, nowUnixNs()),
            duration_ms: duration_ms,
            detail: if (detail.len > 0) try unsafe { allocator.dupe(u8, detail) } else "",
        };
        try _.history.push(ev);
        const last = &_.history.items[_.history.items.len - 1];
        for (cb of _.listeners.items) {
            cb(last);
        }
    }

    pub fn countByKind(kind: TaskEventKind): usize {
        let n: usize = 0;
        for (ev of _.history.items) {
            if (ev.kind == kind) n += 1;
        }
        return n;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.history.items.len) {
            _.history.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.history.clearRetainingCapacity();
    }
}

pub struct TaskTiming {
    pub task_name: []u8 = "",
    pub duration_ms: f64 = 0.0,
    pub succeeded: bool = true,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.task_name.len > 0) unsafe { allocator.free(_.task_name); }
    }
}

pub struct BuildReport {
    pub timings: ManagedVec<TaskTiming> = ManagedVec<TaskTiming>.init(std.heap.page_allocator),
    pub dry_run: bool = false,
    pub keep_going: bool = false,

    pub static fn init(dry_run: bool, keep_going: bool): BuildReport {
        return BuildReport{
            timings: ManagedVec<TaskTiming>.init(std.heap.page_allocator),
            dry_run: dry_run,
            keep_going: keep_going,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.timings.items.len) {
            _.timings.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.timings.deinit();
    }

    pub fn record(*_, allocator: std.mem.Allocator, name: []const u8, duration_ms: f64, succeeded: bool): !void {
        if (_.timings.buf.len == 0) _.timings.alloc = allocator;
        try _.timings.push(TaskTiming{
            task_name: try unsafe { allocator.dupe(u8, name) },
            duration_ms: duration_ms,
            succeeded: succeeded,
        });
    }

    pub fn totalDurationMs(): f64 {
        let sum: f64 = 0.0;
        for (t of _.timings.items) sum += t.duration_ms;
        return sum;
    }

    pub fn failedCount(): usize {
        let n: usize = 0;
        for (t of _.timings.items) {
            if (!t.succeeded) n += 1;
        }
        return n;
    }

    pub fn formatReport(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        const mode: []const u8 = if (_.dry_run) "DRY-RUN" else "BUILD";
        const head = try std.fmt.allocPrint(
            allocator,
            "[{s}] {d} task(s), {d} failed, total {d:.2}ms\n",
            .{ mode, _.timings.items.len, _.failedCount(), _.totalDurationMs() },
        );
        defer { unsafe { allocator.free(head); } }
        try out.appendSlice(head);
        for (t of _.timings.items) {
            const st: []const u8 = if (t.succeeded) "OK" else "FAIL";
            const line = try std.fmt.allocPrint(allocator, "  [{s}] {s} ({d:.2}ms)\n", .{ st, t.task_name, t.duration_ms });
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(line);
        }
        return try out.toOwnedSlice();
    }
}

/// Run a target task (and its prerequisites) with lifecycle event emission, optional dry-run,
/// and per-task timing report.
pub fn runWithReport(
    jake: *Jake,
    allocator: std.mem.Allocator,
    target_task: []const u8,
    bus: *TaskEventBus,
    dry_run: bool,
    keep_going: bool,
): !BuildReport {
    let report = BuildReport.init(dry_run, keep_going);
    errdefer report.deinit(allocator);

    let plan = try computeExecutionPlan(allocator, jake, target_task);
    defer plan.deinit(allocator);

    for (tname of plan.order.items) {
        try bus.emit(allocator, TaskEventKind.Start, tname, 0.0, "");
        if (dry_run) {
            try bus.emit(allocator, TaskEventKind.Skip, tname, 0.0, "dry-run");
            try report.record(allocator, tname, 0.0, true);
            continue;
        }
        const t0 = nowUnixNs();
        let ok = true;
        jake.invoke(allocator, tname) catch {
            ok = false;
        };
        const elapsed = @as(f64, @floatFromInt(nowUnixNs() - t0)) / 1000000.0;
        if (ok) {
            try bus.emit(allocator, TaskEventKind.Complete, tname, elapsed, "");
            try report.record(allocator, tname, elapsed, true);
        } else {
            try bus.emit(allocator, TaskEventKind.Error, tname, elapsed, "failed");
            try report.record(allocator, tname, elapsed, false);
            if (!keep_going) return report;
        }
    }
    return report;
}
