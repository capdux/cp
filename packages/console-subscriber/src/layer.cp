// ConsoleLayer and Server implementation for console-subscriber (src/lib.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import {
    Timestamp, TaskKind, Update, TaskDetails, State,
    InstrumentServerConfig, InstrumentMethod,
} from "../../console-api/src/index.cp";
import { SpanStack } from "./stack.cp";
import { CallsiteRegistry } from "./callsites.cp";
import { TimeAnchor, WakeOp } from "./stats.cp";
import {
    VisitField, TaskVisitor, ResourceVisitor, AsyncOpVisitor,
    WakerVisitor, PollOpVisitor, StateUpdateVisitor,
    TASK_SPAWN_SPAN_NAME, RES_SPAN_NAME, ASYNC_OP_SPAN_NAME,
    ASYNC_OP_POLL_SPAN_NAME, POLL_OP_EVENT_NAME, WAKER_EVENT_NAME,
    STATE_UPDATE_EVENT_NAME, ASYNC_OP_STATE_UPDATE_EVENT_NAME,
} from "./visitors.cp";
import { Recorder, RecordEventKind } from "./record.cp";
import { Aggregator, Include } from "./aggregator.cp";
import { Builder, ServerAddr } from "./builder.cp";

/// Tracing callsite metadata descriptor passed to `ConsoleLayer.registerCallsite`.
pub struct CallsiteMeta {
    meta_id: u64 = 0,
    name: []const u8 = "",
    target: []const u8 = "",
    is_span: bool = true,
}

/// Logical kind of a span tracked by `ConsoleLayer`.
pub enum SpanKind: u8 {
    Unknown,
    Task,
    Resource,
    AsyncOp,
    AsyncOpPoll,
}

pub struct ActiveSpanEntry {
    span_id: u64 = 0,
    kind: SpanKind = .Unknown,
    parent_resource_id: u64? = null,
}

/// Tokio Console tracing subscriber layer (src/lib.rs `ConsoleLayer`).
/// Intercepts `runtime.spawn`, `runtime.resource`, `runtime.resource.async_op`,
/// `runtime.waker`, `runtime.resource.poll_op`, and `state_update` spans/events,
/// updating the `Aggregator` and optional JSONL `Recorder`.
pub struct ConsoleLayer {
    callsites: CallsiteRegistry = CallsiteRegistry.init(),
    span_stack: SpanStack = SpanStack.init(),
    active_spans: std.ArrayList(ActiveSpanEntry) = std.ArrayList(ActiveSpanEntry).empty,
    aggregator: Aggregator = Aggregator.init(TimeAnchor.init(0, Timestamp.zero()), 6000, 1_000_000_000, 1_000_000_000),
    recorder: Recorder? = null,
    config: Builder = Builder.init(),
    next_span_id: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, config: Builder, anchor: TimeAnchor): ConsoleLayer! {
        let layer = ConsoleLayer{
            aggregator: Aggregator.init(
                anchor,
                config.retention_ms,
                config.poll_duration_histogram_max_ns,
                config.scheduled_duration_histogram_max_ns,
            ),
            config: config,
        };
        errdefer layer.deinit(alloc);
        if (rp := config.recording_path) {
            layer.recorder = Recorder.init(alloc, anchor.sys_ts, rp)?;
        }
        return layer;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.callsites.deinit(alloc);
        _.span_stack.deinit(alloc);
        _.active_spans.deinit(alloc);
        _.aggregator.deinit(alloc);
        if (*rec := _.recorder) rec.deinit(alloc);
    }

    /// Classify and register a tracing callsite so hot-path span/event checks
    /// run in O(1) against the inline callsite table.
    pub fn registerCallsite(*_, alloc: std.mem.Allocator, meta: CallsiteMeta): bool! {
        if (meta.is_span) {
            if (strEq(meta.target, "tokio::task") && strEq(meta.name, TASK_SPAWN_SPAN_NAME)) {
                return _.callsites.spawn_callsites.insert(alloc, meta.meta_id);
            }
            if (strEq(meta.name, RES_SPAN_NAME)) {
                return _.callsites.resource_callsites.insert(alloc, meta.meta_id);
            }
            if (strEq(meta.name, ASYNC_OP_SPAN_NAME)) {
                return _.callsites.async_op_callsites.insert(alloc, meta.meta_id);
            }
            if (strEq(meta.name, ASYNC_OP_POLL_SPAN_NAME)) {
                return _.callsites.async_op_poll_callsites.insert(alloc, meta.meta_id);
            }
        } else {
            if (strEq(meta.name, WAKER_EVENT_NAME) || strEq(meta.target, "tokio::task::waker")) {
                return _.callsites.waker_callsites.insert(alloc, meta.meta_id);
            }
            if (strEq(meta.name, POLL_OP_EVENT_NAME)) {
                return _.callsites.poll_op_callsites.insert(alloc, meta.meta_id);
            }
            if (strEq(meta.name, STATE_UPDATE_EVENT_NAME)) {
                return _.callsites.resource_state_update_callsites.insert(alloc, meta.meta_id);
            }
            if (strEq(meta.name, ASYNC_OP_STATE_UPDATE_EVENT_NAME)) {
                return _.callsites.async_op_state_update_callsites.insert(alloc, meta.meta_id);
            }
        }
        return false;
    }

    pub fn isSpawn(meta_id: u64): bool { return _.callsites.spawn_callsites.contains(meta_id); }
    pub fn isResource(meta_id: u64): bool { return _.callsites.resource_callsites.contains(meta_id); }
    pub fn isAsyncOp(meta_id: u64): bool { return _.callsites.async_op_callsites.contains(meta_id); }

    fn lookupSpanKind(span_id: u64): SpanKind {
        for (entry of _.active_spans.items) {
            if (entry.span_id == span_id) return entry.kind;
        }
        return .Unknown;
    }

    fn currentTaskId(): u64? {
        let idx = _.span_stack.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            const sid = _.span_stack.entries.items[idx].id;
            if (_.lookupSpanKind(sid) == .Task) return sid;
        }
        return null;
    }

    fn currentResourceId(): u64? {
        let idx = _.span_stack.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            const sid = _.span_stack.entries.items[idx].id;
            if (_.lookupSpanKind(sid) == .Resource) return sid;
        }
        return null;
    }

    fn currentAsyncOpId(): u64? {
        let idx = _.span_stack.entries.items.len;
        while (idx > 0) {
            idx -= 1;
            const sid = _.span_stack.entries.items[idx].id;
            if (_.lookupSpanKind(sid) == .AsyncOp) return sid;
        }
        return null;
    }

    /// Handle creation of a new span and return its assigned span ID.
    pub fn onNewSpan(*_, alloc: std.mem.Allocator, meta_id: u64, at_ns: u64, fields: []const VisitField): u64! {
        const sid = _.next_span_id;
        _.next_span_id += 1;

        if (_.callsites.spawn_callsites.contains(meta_id)) {
            let visitor = TaskVisitor.init(meta_id);
            defer visitor.deinit(alloc);
            for (f of fields) visitor.visit(alloc, f)?;
            const kind: TaskKind = if (visitor.isBlocking()) .Blocking else .Spawn;
            const loc = visitor.location_visitor.intoLocation();
            _.aggregator.registerTask(alloc, sid, meta_id, kind, at_ns, loc)?;
            _.active_spans.append(alloc, ActiveSpanEntry{ span_id: sid, kind: .Task })?;
            if (*rec := _.recorder) {
                * = rec.record(alloc, .Spawn, at_ns, sid, meta_id, visitor.task_name orelse "task")?;
            }
            return sid;
        }

        if (_.callsites.resource_callsites.contains(meta_id)) {
            let visitor = ResourceVisitor.init();
            defer visitor.deinit(alloc);
            for (f of fields) visitor.visit(alloc, f)?;
            if (res_opt := visitor.result(alloc)?) {
                let res = res_opt;
                const parent_res = _.currentResourceId();
                _.aggregator.registerResource(
                    alloc,
                    sid,
                    meta_id,
                    res.concrete_type,
                    res.kind,
                    parent_res,
                    res.is_internal,
                    res.inherit_child_attrs,
                    at_ns,
                )?;
                if (res.concrete_type.len > 0) unsafe { alloc.free(res.concrete_type); }
                if (*loc := res.location) loc.deinit(alloc);
                _.active_spans.append(alloc, ActiveSpanEntry{
                    span_id: sid,
                    kind: .Resource,
                    parent_resource_id: parent_res,
                })?;
                if (*rec := _.recorder) {
                    * = rec.record(alloc, .Resource, at_ns, sid, meta_id, "resource")?;
                }
            }
            return sid;
        }

        if (_.callsites.async_op_callsites.contains(meta_id)) {
            let visitor = AsyncOpVisitor.init();
            defer visitor.deinit(alloc);
            for (f of fields) visitor.visit(alloc, f)?;
            const src = visitor.source orelse "async_op";
            const parent_op = _.currentAsyncOpId();
            const res_id = _.currentResourceId();
            _.aggregator.registerAsyncOp(alloc, sid, meta_id, src, parent_op, res_id, at_ns)?;
            _.active_spans.append(alloc, ActiveSpanEntry{ span_id: sid, kind: .AsyncOp })?;
            if (*rec := _.recorder) {
                * = rec.record(alloc, .AsyncOp, at_ns, sid, meta_id, src)?;
            }
            return sid;
        }

        if (_.callsites.async_op_poll_callsites.contains(meta_id)) {
            _.active_spans.append(alloc, ActiveSpanEntry{ span_id: sid, kind: .AsyncOpPoll })?;
            return sid;
        }

        return sid;
    }

    /// Record entering a span on the current thread.
    pub fn onEnter(*_, alloc: std.mem.Allocator, span_id: u64, at_ns: u64): !void {
        const fresh = _.span_stack.push(alloc, span_id)?;
        if (!fresh) return;
        const kind = _.lookupSpanKind(span_id);
        switch (kind) {
            .Task => { * = _.aggregator.recordTaskEnter(span_id, at_ns); },
            .AsyncOp => {
                if (op := _.aggregator.findAsyncOp(span_id)) {
                    if (tid := _.currentTaskId()) op.stats.setTaskId(tid);
                    op.stats.startPoll(at_ns);
                }
            },
            else => {},
        }
        if (*rec := _.recorder) {
            * = rec.record(alloc, .Enter, at_ns, span_id, 0, "")?;
        }
    }

    /// Record exiting a span on the current thread.
    pub fn onExit(*_, alloc: std.mem.Allocator, span_id: u64, at_ns: u64): !void {
        const exited = _.span_stack.pop(span_id);
        if (!exited) return;
        const kind = _.lookupSpanKind(span_id);
        switch (kind) {
            .Task => { * = _.aggregator.recordTaskExit(span_id, at_ns); },
            .AsyncOp => {
                if (op := _.aggregator.findAsyncOp(span_id)) {
                    op.stats.endPoll(at_ns);
                }
            },
            else => {},
        }
        if (*rec := _.recorder) {
            * = rec.record(alloc, .Exit, at_ns, span_id, 0, "")?;
        }
    }

    /// Record closing (dropping) a span.
    pub fn onClose(*_, alloc: std.mem.Allocator, span_id: u64, at_ns: u64): !void {
        const kind = _.lookupSpanKind(span_id);
        switch (kind) {
            .Task => { * = _.aggregator.recordTaskClose(span_id, at_ns); },
            .Resource => { * = _.aggregator.recordResourceClose(span_id, at_ns); },
            .AsyncOp => {
                if (op := _.aggregator.findAsyncOp(span_id)) {
                    op.stats.dropAsyncOp(at_ns);
                }
            },
            else => {},
        }
        if (*rec := _.recorder) {
            * = rec.record(alloc, .Close, at_ns, span_id, 0, "")?;
        }
    }

    /// Handle a tracing event (waker ops, poll ops, or resource/async-op state updates).
    pub fn onEvent(*_, alloc: std.mem.Allocator, meta_id: u64, at_ns: u64, fields: []const VisitField): !void {
        if (_.callsites.waker_callsites.contains(meta_id)) {
            let wv = WakerVisitor.init();
            for (f of fields) wv.visit(f);
            if (tid := wv.task_id) {
                if (op := wv.op) {
                    let is_self = false;
                    if (cur := _.currentTaskId()) { is_self = (cur == tid); }
                    * = _.aggregator.recordTaskWake(tid, op, at_ns, is_self);
                    if (*rec := _.recorder) {
                        const rkind: RecordEventKind = switch (op) {
                            .Wake, .WakeByRef => .Wake,
                            .Clone => .WakerClone,
                            .Drop => .WakerDrop,
                        };
                        * = rec.record(alloc, rkind, at_ns, tid, meta_id, "")?;
                    }
                }
            }
            return;
        }

        if (_.callsites.poll_op_callsites.contains(meta_id)) {
            let pv = PollOpVisitor.init();
            defer pv.deinit(alloc);
            for (f of fields) pv.visit(alloc, f)?;
            if (op_name := pv.op_name) {
                const rid = _.currentResourceId() orelse 0;
                const tid = _.currentTaskId() orelse 0;
                const aid = _.currentAsyncOpId() orelse 0;
                _.aggregator.recordPollOp(alloc, meta_id, rid, op_name, tid, aid, pv.is_ready orelse false)?;
                if (*rec := _.recorder) {
                    * = rec.record(alloc, .PollOp, at_ns, rid, meta_id, op_name)?;
                }
            }
            return;
        }

        if (_.callsites.resource_state_update_callsites.contains(meta_id)) {
            let sv = StateUpdateVisitor.init(meta_id);
            defer sv.deinit(alloc);
            for (f of fields) sv.visit(alloc, f)?;
            if (upd_opt := sv.intoUpdate()) {
                let upd = upd_opt;
                defer upd.deinit(alloc);
                if (rid := _.currentResourceId()) {
                    * = _.aggregator.updateResourceAttribute(alloc, rid, upd)?;
                    if (*rec := _.recorder) {
                        * = rec.record(alloc, .StateUpdate, at_ns, rid, meta_id, upd.name)?;
                    }
                }
            }
            return;
        }
    }
}

/// gRPC server wrapper managing `ConsoleLayer`'s aggregator and RPC dispatch.
pub struct Server {
    addr: ServerAddr = ServerAddr.defaultAddr(),
    grpc_config: InstrumentServerConfig = InstrumentServerConfig.init(),
    enable_grpc_web: bool = false,

    pub static fn init(config: Builder): Server {
        return Server{
            addr: config.server_addr,
            grpc_config: InstrumentServerConfig.init(),
            enable_grpc_web: config.enable_grpc_web,
        };
    }

    pub fn bindAddr(): ServerAddr {
        return _.addr;
    }

    pub fn routeRpc(path: []const u8): InstrumentMethod? {
        return _.grpc_config.routePath(path);
    }

    pub fn handlePause(layer: *ConsoleLayer): State {
        layer.aggregator.pause();
        return layer.aggregator.state();
    }

    pub fn handleResume(layer: *ConsoleLayer): State {
        layer.aggregator.resumeLive();
        return layer.aggregator.state();
    }

    pub fn handleWatchUpdates(layer: *ConsoleLayer, alloc: std.mem.Allocator, now_ns: u64, full: bool): Update! {
        return layer.aggregator.buildUpdate(alloc, now_ns, if (full) .All else .UpdatedOnly);
    }

    pub fn handleWatchTaskDetails(layer: *ConsoleLayer, alloc: std.mem.Allocator, task_id: u64, now_ns: u64): TaskDetails?! {
        return layer.aggregator.buildTaskDetails(alloc, task_id, now_ns);
    }
}
