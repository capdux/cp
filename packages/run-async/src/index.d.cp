// Type definitions for CP

import { strEq } from "cap:ascii";
export enum OutcomeKind {
    Pending,
    Resolved,
    Rejected
}

export enum WarningKind {
    AlreadyResolved,
    AlreadyRejected,
    OutsideContext,
    AsyncReturnedPromise,
    SyncReturnedPromise,
    ProxyShadowed
}

export class Deferred {
    is_thenable: bool,
    settled: bool,
    is_rejected: bool,
    value: (&[]u8)?,
    err_msg: (&[]u8)?,
    fn resolved(val: &[]u8): Deferred;
    fn rejected(msg: &[]u8): Deferred;
    fn pending(): Deferred;
}

export fn isPromise(obj: Deferred?): bool;
export class TaskAnswer {
    sync_value: (&[]u8)?,
    deferred: Deferred?,
    fn sync(val: &[]u8): TaskAnswer;
    fn fromDeferred(d: Deferred): TaskAnswer;
    fn empty(): TaskAnswer;
}

export class RunResult {
    kind: OutcomeKind,
    value: (&[]u8)?,
    err_msg: (&[]u8)?,
    callback_invoked: bool,
    warnings: [8]WarningKind,
    warning_count: usize,
    fn pushWarning(_: auto, w: WarningKind);
}

export class DoneHandle {
    ctx: &mut RunContext,
    active: bool,
    fn call(_: auto, err_msg: (&[]u8)?, val: (&[]u8)?);
}

export class RunContext {
    proxy_property: &[]u8,
    has_existing_prop: bool,
    resolved: bool,
    rejected: bool,
    using_callback: bool,
    callback_conflict: bool,
    context_ended: bool,
    cb: CompletionCb?,
    result: RunResult,
    fn wrappedResolve(_: auto, val: (&[]u8)?);
    fn wrappedReject(_: auto, msg: &[]u8);
    fn asyncCb(_: auto): DoneHandle;
}

export fn runAsyncInto(ctx: &mut RunContext, func: TaskFn, args: &[]&[]u8);
export fn runAsync(func: TaskFn, args: &[]&[]u8, cb: CompletionCb?, proxy_property: &[]u8): RunContext;
export fn runAsyncCb(func: CbTaskFn, args: &[]&[]u8, expected_arity: usize, cb: CompletionCb?): RunContext;
