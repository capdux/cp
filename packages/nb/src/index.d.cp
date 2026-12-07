// Type definitions for CP

export class Infallible {
}

export enum NbErrorKind {
    Other,
    WouldBlock
}

export class NbError {
    kind: NbErrorKind,
    other_val: E?,
    fn from(err_val: E): NbError<E>;
    fn other(err_val: E): NbError<E>;
    fn wouldBlock(): NbError<E>;
    fn isWouldBlock(): bool;
    fn isOther(): bool;
    fn intoOther(): E?;
    fn map(op: (E) => T): NbError<T>;
    fn mapWith(ctx: Ctx, op: (Ctx, E) => T): NbError<T>;
    fn eql(rhs: NbError<E>): bool;
    fn debugString(alloc: std.mem.Allocator): ![]u8;
}

export class BlockingResult {
    is_ok: bool,
    ok_val: T?,
    err_val: E?,
    fn ok(val: T): BlockingResult<T, E>;
    fn errVal(e: E): BlockingResult<T, E>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn okValue(): T?;
    fn errValue(): E?;
    fn unwrapOr(fallback: T): T;
}

export class NbResult {
    is_ok: bool,
    ok_val: T?,
    err_val: NbError<E>?,
    fn ok(val: T): NbResult<T, E>;
    fn errVal(e: NbError<E>): NbResult<T, E>;
    fn wouldBlock(): NbResult<T, E>;
    fn other(e: E): NbResult<T, E>;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isWouldBlock(): bool;
    fn okValue(): T?;
    fn errValue(): NbError<E>?;
    fn map(op: (T) => U): NbResult<U, E>;
    fn mapErr(op: (E) => F): NbResult<T, F>;
    fn unwrapOr(fallback: T): T;
}

export fn block(op: () => NbResult<T, E>): BlockingResult<T, E>;
export fn blockWith(ctx: &mut Ctx, op: (&mut Ctx) => NbResult<T, E>): BlockingResult<T, E>;
export fn blockWithLimit(ctx: &mut Ctx, max_polls: usize, op: (&mut Ctx) => NbResult<T, E>): NbResult<T, E>;
