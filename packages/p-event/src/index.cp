// Source: npm/p-event@8.0.2 (https://github.com/sindresorhus/p-event, MIT) | Upstream LOC: 431 -> CP LOC: 503 (116.7%)
import { strEq } from "cap:ascii";

pub const DEFAULT_REJECTION_EVENTS: [1]([]const u8) = ["error"];
pub const EMPTY_EVENTS: [0]([]const u8) = [];
pub const MAX_EVENT_ARGS: usize = 8;
pub const MAX_LISTENERS: usize = 64;
pub const MAX_ITEMS: usize = 64;
pub const MAX_BOUND_HANDLERS: usize = 32;

pub enum PEventError { None, InvalidCount, InvalidLimit, InvalidTimeout, IncompatibleEmitter, Aborted, Rejected, TimedOut }

pub struct TimeoutError {
    pub message: []const u8 = "Promise timed out",
    pub timeout_ms: i64 = 0,
}

pub struct EventPayload {
    pub args: [8]([]const u8) = [""; 8],
    pub argc: usize = 0,
    pub multi_args: bool = false,

    pub static fn fromSingle(val: []const u8): EventPayload {
        let p = EventPayload{ argc: 1, multi_args: false };
        p.args[0] = val;
        return p;
    }

    pub static fn fromMulti(vals: []const ([]const u8)): EventPayload {
        let p = EventPayload{ argc: 0, multi_args: true };
        const n = if (vals.len < MAX_EVENT_ARGS) vals.len else MAX_EVENT_ARGS;
        for (i of 0..n) { p.args[i] = vals[i]; }
        p.argc = n;
        return p;
    }

    pub static fn empty(): EventPayload { return EventPayload{ argc: 0, multi_args: false }; }
    pub fn first(): ([]const u8)? { return if (_.argc == 0) null else _.args[0]; }
    pub fn at(idx: usize): ([]const u8)? { return if (idx >= _.argc) null else _.args[idx]; }
    pub fn slice(): []const ([]const u8) { return _.args[0.._.argc]; }
}

pub struct AbortSignal {
    pub aborted: bool = false,
    pub reason: ([]const u8)? = null,

    pub fn abort(*_, reason: ([]const u8)?) {
        _.aborted = true;
        _.reason = if (reason != null) reason else "AbortError";
    }
    pub fn isAborted(): bool { return _.aborted; }
}

pub enum HandlerRole { Value, Reject, Resolve }
pub enum EmitterFamily { EventTarget, NodeOnOff, NodeAddRemove, Incompatible }

pub type DispatchFn = fn (ctx: *anyopaque, role: HandlerRole, payload: EventPayload) void;
pub type FilterFn = fn (payload: EventPayload) bool;

pub struct ListenerSlot {
    pub id: usize = 0,
    pub active: bool = false,
    pub event_name: []const u8 = "",
    pub role: HandlerRole = HandlerRole.Value,
    pub ctx: (*anyopaque)? = null,
    pub dispatch: DispatchFn? = null,
}

pub struct EventEmitter {
    pub family: EmitterFamily = EmitterFamily.NodeOnOff,
    pub slots: [64]ListenerSlot = [ListenerSlot{}; 64],
    pub next_id: usize = 1,

    pub fn isCompatible(): bool {
        return _.family != EmitterFamily.Incompatible;
    }

    pub fn addListener(*_, event_name: []const u8, role: HandlerRole, ctx: *anyopaque, dispatch: DispatchFn): usize? {
        if (!_.isCompatible()) return null;
        for (i of 0..MAX_LISTENERS) {
            if (!_.slots[i].active) {
                const id = _.next_id;
                _.next_id += 1;
                _.slots[i] = ListenerSlot{
                    id: id,
                    active: true,
                    event_name: event_name,
                    role: role,
                    ctx: ctx,
                    dispatch: dispatch,
                };
                return id;
            }
        }
        return null;
    }

    pub fn removeListener(*_, id: usize): bool {
        for (i of 0..MAX_LISTENERS) {
            if (_.slots[i].active && _.slots[i].id == id) {
                _.slots[i].active = false;
                _.slots[i].ctx = null;
                _.slots[i].dispatch = null;
                return true;
            }
        }
        return false;
    }

    pub fn listenerCount(event_name: []const u8): usize {
        let count: usize = 0;
        for (i of 0..MAX_LISTENERS) {
            if (_.slots[i].active && strEq(_.slots[i].event_name, event_name)) count += 1;
        }
        return count;
    }

    pub fn totalListeners(): usize {
        let count: usize = 0;
        for (i of 0..MAX_LISTENERS) {
            if (_.slots[i].active) count += 1;
        }
        return count;
    }

    pub fn emit(*_, event_name: []const u8, val: []const u8) {
        _.emitPayload(event_name, EventPayload.fromSingle(val));
    }

    pub fn emitMulti(*_, event_name: []const u8, vals: []const ([]const u8)) {
        _.emitPayload(event_name, EventPayload.fromMulti(vals));
    }

    pub fn emitPayload(*_, event_name: []const u8, payload: EventPayload) {
        let snapshot: [64]ListenerSlot = [ListenerSlot{}; 64];
        let snap_len: usize = 0;
        for (i of 0..MAX_LISTENERS) {
            if (_.slots[i].active && strEq(_.slots[i].event_name, event_name)) {
                snapshot[snap_len] = _.slots[i];
                snap_len += 1;
            }
        }
        for (i of 0..snap_len) {
            const slot = snapshot[i];
            if (slot.ctx != null && slot.dispatch != null) {
                slot.dispatch.?(slot.ctx.?, slot.role, payload);
            }
        }
    }
}

pub struct HandlerSpec {
    pub event_name: []const u8 = "",
    pub role: HandlerRole = HandlerRole.Value,
}

pub struct HandlerMap {
    pub entries: [32]HandlerSpec = [HandlerSpec{}; 32],
    pub len: usize = 0,

    pub fn has(name: []const u8): bool {
        for (i of 0.._.len) {
            if (strEq(_.entries[i].event_name, name)) return true;
        }
        return false;
    }

    pub fn addFamily(*_, names: []const ([]const u8), role: HandlerRole) {
        for (i of 0..names.len) {
            const name = names[i];
            if (!_.has(name) && _.len < MAX_BOUND_HANDLERS) {
                _.entries[_.len] = HandlerSpec{ event_name: name, role: role };
                _.len += 1;
            }
        }
    }
}

pub fn buildListenerHandlers(
    main_events: []const ([]const u8),
    rejection_events: []const ([]const u8),
    resolution_events: []const ([]const u8),
): HandlerMap {
    let map = HandlerMap{};
    map.addFamily(main_events, HandlerRole.Value);
    map.addFamily(rejection_events, HandlerRole.Reject);
    map.addFamily(resolution_events, HandlerRole.Resolve);
    return map;
}

pub struct PEventOptions {
    pub count: usize = 1,
    pub limit: usize? = null,
    pub multi_args: bool = false,
    pub rejection_multi_args: bool = false,
    pub resolve_immediately: bool = false,
    pub timeout_ms: i64? = null,
    pub filter: FilterFn? = null,
    pub rejection_events: []const ([]const u8) = DEFAULT_REJECTION_EVENTS[0..],
    pub resolution_events: []const ([]const u8) = EMPTY_EVENTS[0..],
    pub signal: (*AbortSignal)? = null,
}

pub fn isValidTimeout(timeout_ms: i64?): bool {
    if (timeout_ms == null) return true;
    return timeout_ms.? > 0;
}

fn shapePayload(payload: EventPayload, multi_args: bool): EventPayload {
    if (multi_args) {
        return EventPayload{ args: payload.args, argc: payload.argc, multi_args: true };
    }
    if (payload.argc == 0) return EventPayload.empty();
    return EventPayload.fromSingle(payload.args[0]);
}

pub struct PEventMultiple {
    pub emitter: *EventEmitter,
    pub opts: PEventOptions = PEventOptions{},
    pub items: [64]EventPayload = [EventPayload{}; 64],
    pub item_count: usize = 0,
    pub listener_ids: [32]usize = [0; 32],
    pub listener_id_count: usize = 0,
    pub is_done: bool = false,
    pub settled: bool = false,
    pub resolved: bool = false,
    pub rejected: bool = false,
    pub err_kind: PEventError = PEventError.None,
    pub rejection_payload: EventPayload? = null,
    pub abort_reason: ([]const u8)? = null,

    pub static fn init(emitter: *EventEmitter, init_opts: PEventOptions): PEventMultiple {
        return PEventMultiple{ emitter: emitter, opts: init_opts };
    }

    pub fn attach(*_, events: []const ([]const u8)) {
        if (!isValidTimeout(_.opts.timeout_ms)) {
            _.failWith(PEventError.InvalidTimeout, null, null);
            return;
        }
        if (_.opts.signal != null && _.opts.signal.?.isAborted()) {
            _.failWith(PEventError.Aborted, null, _.opts.signal.?.reason);
            return;
        }
        if (!_.emitter.isCompatible()) {
            _.failWith(PEventError.IncompatibleEmitter, null, null);
            return;
        }
        if (_.opts.count == 0) {
            _.is_done = true;
            _.settled = true;
            _.resolved = true;
            return;
        }
        const handlers = buildListenerHandlers(events, _.opts.rejection_events, EMPTY_EVENTS[0..]);
        for (i of 0..handlers.len) {
            const spec = handlers.entries[i];
            const id_opt = _.emitter.addListener(spec.event_name, spec.role, unsafe { @ptrCast(_) }, dispatchMultiple);
            if (id_opt != null && _.listener_id_count < MAX_BOUND_HANDLERS) {
                _.listener_ids[_.listener_id_count] = id_opt.?;
                _.listener_id_count += 1;
            }
            if (_.is_done) {
                if (id_opt != null) * = _.emitter.removeListener(id_opt.?);
                return;
            }
        }
        if (!_.is_done && _.opts.resolve_immediately) {
            _.settled = true;
            _.resolved = true;
        }
    }

    pub fn failWith(*_, kind: PEventError, payload: EventPayload?, reason: ([]const u8)?) {
        _.cancel();
        _.settled = true;
        _.rejected = true;
        _.err_kind = kind;
        _.rejection_payload = payload;
        _.abort_reason = reason;
    }

    pub fn onEvent(*_, role: HandlerRole, raw_payload: EventPayload) {
        if (_.is_done) return;
        if (role == HandlerRole.Reject) {
            const shaped = shapePayload(raw_payload, _.opts.rejection_multi_args);
            _.failWith(PEventError.Rejected, shaped, shaped.first());
            return;
        }
        const value = shapePayload(raw_payload, _.opts.multi_args);
        if (_.opts.filter != null && !_.opts.filter.?(value)) return;
        if (_.item_count < MAX_ITEMS) {
            _.items[_.item_count] = value;
            _.item_count += 1;
        }
        if (_.item_count == _.opts.count) {
            _.cancel();
            _.settled = true;
            _.resolved = true;
        }
    }

    pub fn checkAbort(*_) {
        if (!_.is_done && _.opts.signal != null && _.opts.signal.?.isAborted()) {
            _.failWith(PEventError.Aborted, null, _.opts.signal.?.reason);
        }
    }

    pub fn checkTimeout(*_, elapsed_ms: i64): TimeoutError? {
        if (_.is_done || _.opts.timeout_ms == null) return null;
        if (elapsed_ms >= _.opts.timeout_ms.?) {
            if (_.opts.resolve_immediately) {
                _.cancel();
                return null;
            }
            _.failWith(PEventError.TimedOut, null, "Promise timed out");
            return TimeoutError{ timeout_ms: _.opts.timeout_ms.? };
        }
        return null;
    }

    pub fn cancel(*_) {
        _.is_done = true;
        for (i of 0.._.listener_id_count) {
            * = _.emitter.removeListener(_.listener_ids[i]);
        }
        _.listener_id_count = 0;
    }

    pub fn itemsSlice(): []const EventPayload {
        return _.items[0.._.item_count];
    }
}

fn dispatchMultiple(ctx: *anyopaque, role: HandlerRole, payload: EventPayload) {
    let handle: *PEventMultiple = unsafe { @ptrCast(@alignCast(ctx)) };
    handle.onEvent(role, payload);
}

pub struct PEvent {
    pub inner: PEventMultiple,

    pub static fn init(emitter: *EventEmitter, opts_in: PEventOptions): PEvent {
        const single_opts = PEventOptions{
            count: 1,
            limit: opts_in.limit,
            multi_args: opts_in.multi_args,
            rejection_multi_args: opts_in.rejection_multi_args,
            resolve_immediately: false,
            timeout_ms: opts_in.timeout_ms,
            filter: opts_in.filter,
            rejection_events: opts_in.rejection_events,
            resolution_events: opts_in.resolution_events,
            signal: opts_in.signal,
        };
        return PEvent{ inner: PEventMultiple.init(emitter, single_opts) };
    }

    pub fn attach(*_, events: []const ([]const u8)) {
        _.inner.attach(events);
    }

    pub fn value(): EventPayload? {
        if (!_.inner.resolved || _.inner.item_count == 0) return null;
        return _.inner.items[0];
    }

    pub fn cancel(*_) {
        _.inner.cancel();
    }
}

pub struct IteratorStep {
    pub done: bool = false,
    pub pending: bool = false,
    pub has_error: bool = false,
    pub err_kind: PEventError = PEventError.None,
    pub value: EventPayload? = null,
    pub err_payload: EventPayload? = null,
}

pub struct PEventIterator {
    pub emitter: *EventEmitter,
    pub opts: PEventOptions = PEventOptions{},
    pub value_queue: [64]EventPayload = [EventPayload{}; 64],
    pub queue_head: usize = 0,
    pub queue_tail: usize = 0,
    pub listener_ids: [32]usize = [0; 32],
    pub listener_id_count: usize = 0,
    pub is_done: bool = false,
    pub is_resolving: bool = false,
    pub has_pending_error: bool = false,
    pub pending_err_kind: PEventError = PEventError.None,
    pub pending_err_payload: EventPayload? = null,
    pub resolution_value: EventPayload? = null,
    pub event_count: usize = 0,

    pub static fn init(emitter: *EventEmitter, init_opts: PEventOptions): PEventIterator {
        return PEventIterator{ emitter: emitter, opts: init_opts };
    }

    pub fn attach(*_, events: []const ([]const u8)) {
        if (_.opts.signal != null && _.opts.signal.?.isAborted()) {
            _.rejectIterator(PEventError.Aborted, EventPayload.fromSingle(if (_.opts.signal.?.reason != null) _.opts.signal.?.reason.? else "AbortError"));
            return;
        }
        if (!_.emitter.isCompatible()) {
            _.rejectIterator(PEventError.IncompatibleEmitter, null);
            return;
        }
        if (_.opts.limit != null && _.opts.limit.? == 0) {
            _.is_done = true;
            return;
        }
        const handlers = buildListenerHandlers(events, _.opts.rejection_events, _.opts.resolution_events);
        for (i of 0..handlers.len) {
            const spec = handlers.entries[i];
            const id_opt = _.emitter.addListener(spec.event_name, spec.role, unsafe { @ptrCast(_) }, dispatchIterator);
            if (id_opt != null && _.listener_id_count < MAX_BOUND_HANDLERS) {
                _.listener_ids[_.listener_id_count] = id_opt.?;
                _.listener_id_count += 1;
            }
            if (_.is_done) {
                if (id_opt != null) * = _.emitter.removeListener(id_opt.?);
                return;
            }
        }
    }

    pub fn cancel(*_, final_value: EventPayload?) {
        _.is_done = true;
        for (i of 0.._.listener_id_count) {
            * = _.emitter.removeListener(_.listener_ids[i]);
        }
        _.listener_id_count = 0;
        _.resolution_value = final_value;
    }

    pub fn rejectIterator(*_, kind: PEventError, payload: EventPayload?) {
        if (_.is_done) return;
        _.has_pending_error = true;
        _.pending_err_kind = kind;
        _.pending_err_payload = payload;
        _.cancel(null);
    }

    pub fn onEvent(*_, role: HandlerRole, raw_payload: EventPayload) {
        if (_.is_done) return;
        if (role == HandlerRole.Reject) {
            const shaped = shapePayload(raw_payload, _.opts.rejection_multi_args);
            _.rejectIterator(PEventError.Rejected, shaped);
            return;
        }
        if (role == HandlerRole.Resolve) {
            const val = shapePayload(raw_payload, _.opts.multi_args);
            _.is_resolving = true;
            const accepted = if (_.opts.filter != null) _.opts.filter.?(val) else true;
            _.cancel(if (accepted) val else null);
            return;
        }
        if (_.is_resolving) return;
        _.event_count += 1;
        const is_last = _.opts.limit != null && _.event_count == _.opts.limit.?;
        const value = shapePayload(raw_payload, _.opts.multi_args);
        const accepted = if (_.opts.filter != null) _.opts.filter.?(value) else true;
        if (accepted && _.queue_tail < MAX_ITEMS) {
            _.value_queue[_.queue_tail] = value;
            _.queue_tail += 1;
        }
        if (is_last) _.cancel(null);
    }

    pub fn next(*_): IteratorStep {
        if (_.queue_head < _.queue_tail) {
            const val = _.value_queue[_.queue_head];
            _.queue_head += 1;
            return IteratorStep{ done: false, value: val };
        }
        if (_.has_pending_error) {
            _.has_pending_error = false;
            return IteratorStep{ done: true, has_error: true, err_kind: _.pending_err_kind, err_payload: _.pending_err_payload };
        }
        if (_.is_done) {
            const val = _.resolution_value;
            _.resolution_value = null;
            return IteratorStep{ done: true, value: val };
        }
        return IteratorStep{ done: false, pending: true };
    }

    pub fn finish(*_, val: EventPayload?): IteratorStep {
        _.cancel(null);
        _.queue_head = 0;
        _.queue_tail = 0;
        _.has_pending_error = false;
        return IteratorStep{ done: true, value: val };
    }
}

fn dispatchIterator(ctx: *anyopaque, role: HandlerRole, payload: EventPayload) {
    let iter: *PEventIterator = unsafe { @ptrCast(@alignCast(ctx)) };
    iter.onEvent(role, payload);
}
