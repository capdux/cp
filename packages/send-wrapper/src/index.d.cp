// Type definitions for CP

export error SendWrapperError { WrongThreadDeref, WrongThreadPoll, WrongThreadDrop, AlreadyTaken }

export fn currentThreadId(): ThreadId;
export fn invalidDeref(): noreturn;
export fn invalidPoll(): noreturn;
export fn invalidDrop(): noreturn;
export fn invalidTaken(): noreturn;
export fn needsDrop(comptime T: type): bool;
export class SendWrapper {
    data: T,
    thread_id: ThreadId,
    taken: bool,
    fn new(val: T): SendWrapper<T>;
    fn newWithThreadId(val: T, tid: ThreadId): SendWrapper<T>;
    fn valid(): bool;
    fn isTaken(): bool;
    fn threadId(): ThreadId;
    fn assertValidForDeref();
    fn assertValidForPoll();
    fn deref(_: auto): &T;
    fn derefMut(_: auto): &mut T;
    fn tryDeref(_: auto): &T ! SendWrapperError;
    fn tryDerefMut(_: auto): &mut T ! SendWrapperError;
    fn take(_: auto): T;
    fn tryTake(_: auto): T ! SendWrapperError;
    fn clone(): SendWrapper<T>;
    fn tryClone(): SendWrapper<T> ! SendWrapperError;
    fn deinit(_: auto);
    fn tryDeinit(_: auto): !SendWrapperError;
    fn dropWith(_: auto, comptime destructor: (&mut T) => void);
    fn tryDropWith(_: auto, comptime destructor: (&mut T) => void): !SendWrapperError;
}

