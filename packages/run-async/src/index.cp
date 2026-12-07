// Source: npm/run-async@4.0.6 (https://github.com/SBoudrias/run-async, MIT) | Upstream LOC: 131 -> CP LOC: 152 (116.0%)
import { strEq } from "cap:ascii";

pub enum OutcomeKind { Pending, Resolved, Rejected }

pub enum WarningKind {
    AlreadyResolved,
    AlreadyRejected,
    OutsideContext,
    AsyncReturnedPromise,
    SyncReturnedPromise,
    ProxyShadowed,
}

pub struct Deferred {
    pub is_thenable: bool = true,
    pub settled: bool = false,
    pub is_rejected: bool = false,
    pub value: ([]const u8)? = null,
    pub err_msg: ([]const u8)? = null,

    pub static fn resolved(val: []const u8): Deferred {
        return Deferred{ is_thenable: true, settled: true, is_rejected: false, value: val, err_msg: null };
    }
    pub static fn rejected(msg: []const u8): Deferred {
        return Deferred{ is_thenable: true, settled: true, is_rejected: true, value: null, err_msg: msg };
    }
    pub static fn pending(): Deferred {
        return Deferred{ is_thenable: true, settled: false, is_rejected: false, value: null, err_msg: null };
    }
}

pub fn isPromise(obj: Deferred?): bool {
    if (obj == null) return false;
    return obj.?.is_thenable;
}

pub struct TaskAnswer {
    pub sync_value: ([]const u8)? = null,
    pub deferred: Deferred? = null,

    pub static fn sync(val: []const u8): TaskAnswer { return TaskAnswer{ sync_value: val, deferred: null }; }
    pub static fn fromDeferred(d: Deferred): TaskAnswer { return TaskAnswer{ sync_value: null, deferred: d }; }
    pub static fn empty(): TaskAnswer { return TaskAnswer{ sync_value: null, deferred: null }; }
}

pub struct RunResult {
    pub kind: OutcomeKind = OutcomeKind.Pending,
    pub value: ([]const u8)? = null,
    pub err_msg: ([]const u8)? = null,
    pub callback_invoked: bool = false,
    pub warnings: [8]WarningKind = [WarningKind.AlreadyResolved; 8],
    pub warning_count: usize = 0,

    pub fn pushWarning(*_, w: WarningKind) {
        if (_.warning_count < 8) {
            _.warnings[_.warning_count] = w;
            _.warning_count += 1;
        }
    }
}

pub type CompletionCb = fn (err_msg: ([]const u8)?, val: ([]const u8)?) void;
pub type TaskFn = fn (ctx: *RunContext, args: []const ([]const u8)) TaskAnswer;
pub type CbTaskFn = fn (ctx: *RunContext, args: []const ([]const u8), done: *DoneHandle) TaskAnswer;

pub struct DoneHandle {
    pub ctx: *RunContext,
    pub active: bool = true,

    pub fn call(*_, err_msg: ([]const u8)?, val: ([]const u8)?) {
        if (!_.active) return;
        if (err_msg != null) { _.ctx.wrappedReject(err_msg.?); } else { _.ctx.wrappedResolve(val); }
    }
}

pub struct RunContext {
    pub proxy_property: []const u8 = "async",
    pub has_existing_prop: bool = false,
    pub resolved: bool = false,
    pub rejected: bool = false,
    pub using_callback: bool = false,
    pub callback_conflict: bool = false,
    pub context_ended: bool = false,
    pub cb: CompletionCb? = null,
    pub result: RunResult = RunResult{},

    pub fn wrappedResolve(*_, val: ([]const u8)?) {
        if (_.resolved) _.result.pushWarning(WarningKind.AlreadyResolved);
        _.resolved = true;
        _.result.kind = OutcomeKind.Resolved;
        _.result.value = val;
        if (_.cb != null) { _.result.callback_invoked = true; _.cb.?(null, val); }
    }

    pub fn wrappedReject(*_, msg: []const u8) {
        if (_.rejected) _.result.pushWarning(WarningKind.AlreadyRejected);
        _.rejected = true;
        _.result.kind = OutcomeKind.Rejected;
        _.result.err_msg = msg;
        if (_.cb != null) { _.result.callback_invoked = true; _.cb.?(msg, null); }
    }

    pub fn asyncCb(*_): DoneHandle {
        if (_.has_existing_prop && !strEq(_.proxy_property, "")) _.result.pushWarning(WarningKind.ProxyShadowed);
        if (_.context_ended) {
            _.result.pushWarning(WarningKind.OutsideContext);
            return DoneHandle{ ctx: _, active: false };
        }
        if (_.callback_conflict) _.result.pushWarning(WarningKind.AsyncReturnedPromise);
        _.using_callback = true;
        return DoneHandle{ ctx: _, active: true };
    }
}

pub fn runAsyncInto(ctx: *RunContext, func: TaskFn, args: []const ([]const u8)) {
    const answer = func(ctx, args);
    if (ctx.using_callback) {
        if (isPromise(answer.deferred)) ctx.result.pushWarning(WarningKind.SyncReturnedPromise);
    } else if (isPromise(answer.deferred)) {
        ctx.callback_conflict = true;
        const d = answer.deferred.?;
        if (d.settled) {
            if (d.is_rejected) { ctx.wrappedReject(if (d.err_msg != null) d.err_msg.? else "rejected"); } else { ctx.wrappedResolve(d.value); }
        }
    } else {
        ctx.wrappedResolve(answer.sync_value);
    }
    ctx.context_ended = true;
}

pub fn runAsync(func: TaskFn, args: []const ([]const u8), cb: CompletionCb?, proxy_property: []const u8): RunContext {
    let ctx = RunContext{ proxy_property: if (proxy_property.len == 0) "async" else proxy_property, cb: cb };
    runAsyncInto(&ctx, func, args);
    return ctx;
}

pub fn runAsyncCb(func: CbTaskFn, args: []const ([]const u8), expected_arity: usize, cb: CompletionCb?): RunContext {
    let ctx = RunContext{ cb: cb };
    let done = if (args.len + 1 == expected_arity) ctx.asyncCb() else DoneHandle{ ctx: &ctx, active: false };
    const answer = func(&ctx, args, &done);
    if (!ctx.using_callback) {
        if (isPromise(answer.deferred)) {
            const d = answer.deferred.?;
            if (d.settled) {
                if (d.is_rejected) { ctx.wrappedReject(if (d.err_msg != null) d.err_msg.? else "rejected"); } else { ctx.wrappedResolve(d.value); }
            }
        } else { ctx.wrappedResolve(answer.sync_value); }
    }
    ctx.context_ended = true;
    return ctx;
}
