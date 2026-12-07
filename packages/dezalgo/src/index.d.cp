// Type definitions for CP

export class Dezalgo {
    sync: bool,
    cb: Callback,
    pending: bool,
    pending_ctx: CtxPtr,
    fn wrap(cb: Callback): Dezalgo;
    fn invoke(_: auto, ctx: CtxPtr);
    fn flush(_: auto): bool;
}

