// Type definitions for CP

export enum ChainOutcome {
    Matched,
    Fallback
}

export class Chain {
    value: T?,
    fn some(v: T): Chain<T>;
    fn none(): Chain<T>;
    fn fromOptional(v: T?): Chain<T>;
    fn when(cond: bool): Chain<T>;
    fn filter(pred: (T) => bool): Chain<T>;
    fn ifIn(patterns: &[]T): Chain<T>;
    fn letMap(f: (T) => T): Chain<T>;
    fn andThen(f: (T) => T?): Chain<T>;
    fn isMatched(): bool;
    fn unwrapOr(fallback: T): T;
    fn thenElse(comptime R: type, on_then: (T) => R, on_else: () => R): R;
    fn thenDo(on_then: (T) => void): ChainOutcome;
}

export fn chainMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U): Chain<U>;
export fn chainFlatMap(comptime T: type, comptime U: type, c: Chain<T>, f: (T) => U?): Chain<U>;
export class GuardChain {
    ok: bool,
    steps_evaluated: usize,
    failed_step: usize?,
    fn begin(): GuardChain;
    fn ifCond(_: auto, cond: bool): &mut GuardChain;
    fn ifSome(_: auto, comptime T: type, opt: T?, out: &mut T): &mut GuardChain;
    fn ifAny(_: auto, comptime T: type, val: T, patterns: &[]T): &mut GuardChain;
    fn letAssign(_: auto, comptime T: type, val: T, out: &mut T): &mut GuardChain;
    fn passed(): bool;
    fn thenValue(comptime R: type, then_val: R, else_val: R): R;
    fn thenRun(comptime R: type, on_then: () => R, on_else: () => R): R;
}

export fn matchesAny(comptime T: type, val: T, patterns: &[]T): bool;
export fn allGuards(guards: &[]bool): bool;
export enum ClauseKind {
    IfCond,
    IfLetSome,
    IfLetMulti,
    LetBind
}

export class ChainClause {
    kind: ClauseKind,
    passed: bool,
    fn ifCond(cond: bool): ChainClause;
    fn ifLetSome(is_some: bool): ChainClause;
    fn ifLetMulti(matched: bool): ChainClause;
    fn letBind(): ChainClause;
}

export fn evalClauses(clauses: &[]ChainClause): ChainOutcome;
