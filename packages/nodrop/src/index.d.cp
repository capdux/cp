// Type definitions for CP

export enum FlagState {
    Alive = 0,
    Dropped = 1
}

export fn typeNeedsDrop(comptime T: type): bool;
export class NoDrop {
    state: FlagState,
    value: T,
    dropped_pad: u8,
    fn new(value: T): NoDrop<T>;
    fn isAlive(): bool;
    fn intoInner(_: auto): T;
    fn deref(_: auto): &T;
    fn derefMut(_: auto): &mut T;
    fn get(): T;
    fn replace(_: auto, next_val: T): T;
    fn needsDrop(): bool;
    fn drop(_: auto);
    fn deinit(_: auto);
}

export class NoDropUnion {
    storage: T,
    fn new(value: T): NoDropUnion<T>;
    fn intoInner(): T;
    fn deref(_: auto): &T;
    fn derefMut(_: auto): &mut T;
    fn get(): T;
    fn replace(_: auto, next_val: T): T;
}

