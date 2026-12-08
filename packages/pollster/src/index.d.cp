// Type definitions for CP

import { Futex } from "cap:sync/futex";
export fn Poll(comptime T: type): type;
export class Signal {
    state: std.atomic.Value(u32),
    thread_is_set: std.atomic.Value(bool),
    fn init(): Signal;
    fn wakeByRef(_: auto);
    fn wake(_: auto);
    fn park(_: auto);
}

export class Waker {
    signal: &mut Signal,
    fn fromSignal(sig: &mut Signal): Waker;
    fn wake();
    fn wakeByRef();
    fn clone(): Waker;
    fn willWake(other: Waker): bool;
}

export class Context {
    waker_ref: Waker,
    fn fromWaker(w: Waker): Context;
    fn waker(): Waker;
}

export fn Ready(comptime T: type): type;
export fn blockOn(comptime T: type, fut_ptr: auto): T;
