// Future and Stream support for SendWrapper<T>.
// Mirrors crates.io/send_wrapper src/futures.rs.

import { SendWrapper, SendWrapperError, ThreadId } from "./index.cp";

pub enum PollTag {
    Pending,
    Ready,
}

pub struct Poll<T> {
    pub tag: PollTag;
    pub value: T?;

    pub static fn pending(): Poll<T> {
        return Poll<T> { tag: PollTag.Pending, value: null };
    }

    pub static fn ready(val: T): Poll<T> {
        return Poll<T> { tag: PollTag.Ready, value: val };
    }

    pub fn isReady(): bool {
        return _.tag == PollTag.Ready;
    }

    pub fn isPending(): bool {
        return _.tag == PollTag.Pending;
    }

    pub fn unwrap(): T {
        return _.value.?;
    }
}

pub struct SizeHint {
    pub lower: usize;
    pub upper: usize?;

    pub static fn init(lower: usize, upper: usize?): SizeHint {
        return SizeHint { lower: lower, upper: upper };
    }
}

/// A SendWrapper adapter for pollable Future-like state machines.
/// Expects `F` to provide `pub fn poll(*_, ctx: *anyopaque): Poll<Output>`.
pub struct SendWrapperFuture<F, Output> {
    pub inner: SendWrapper<F>;

    pub static fn new(fut: F): SendWrapperFuture<F, Output> {
        return SendWrapperFuture<F, Output> { inner: SendWrapper<F>.new(fut) };
    }

    pub static fn newWithThreadId(fut: F, tid: ThreadId): SendWrapperFuture<F, Output> {
        return SendWrapperFuture<F, Output> { inner: SendWrapper<F>.newWithThreadId(fut, tid) };
    }

    pub fn valid(): bool {
        return _.inner.valid();
    }

    pub fn take(*_): F {
        return _.inner.take();
    }

    pub fn tryTake(*_): F ! SendWrapperError {
        return _.inner.tryTake();
    }

    /// Polls the wrapped future, panicking if called from a different thread.
    pub fn poll(*_, ctx: *anyopaque): Poll<Output> {
        _.inner.assertValidForPoll();
        let ptr = _.inner.derefMut();
        return ptr.poll(ctx);
    }

    /// Non-panicking poll that returns SendWrapperError.WrongThreadPoll on mismatch.
    pub fn tryPoll(*_, ctx: *anyopaque): Poll<Output> ! SendWrapperError {
        if (!_.inner.valid()) {
            return SendWrapperError.WrongThreadPoll;
        }
        if (_.inner.isTaken()) {
            return SendWrapperError.AlreadyTaken;
        }
        let ptr = _.inner.derefMut();
        return ptr.poll(ctx);
    }
}

/// A SendWrapper adapter for pollable Stream-like iterators.
/// Expects `S` to provide `pub fn pollNext(*_, ctx: *anyopaque): Poll<Item?>`
/// and `pub fn sizeHint(): SizeHint`.
pub struct SendWrapperStream<S, Item> {
    pub inner: SendWrapper<S>;

    pub static fn new(stream: S): SendWrapperStream<S, Item> {
        return SendWrapperStream<S, Item> { inner: SendWrapper<S>.new(stream) };
    }

    pub static fn newWithThreadId(stream: S, tid: ThreadId): SendWrapperStream<S, Item> {
        return SendWrapperStream<S, Item> { inner: SendWrapper<S>.newWithThreadId(stream, tid) };
    }

    pub fn valid(): bool {
        return _.inner.valid();
    }

    pub fn take(*_): S {
        return _.inner.take();
    }

    pub fn tryTake(*_): S ! SendWrapperError {
        return _.inner.tryTake();
    }

    /// Polls the next item from the wrapped stream, panicking on wrong thread.
    pub fn pollNext(*_, ctx: *anyopaque): Poll<Item?> {
        _.inner.assertValidForPoll();
        let ptr = _.inner.derefMut();
        return ptr.pollNext(ctx);
    }

    /// Non-panicking pollNext that returns SendWrapperError.WrongThreadPoll on mismatch.
    pub fn tryPollNext(*_, ctx: *anyopaque): Poll<Item?> ! SendWrapperError {
        if (!_.inner.valid()) {
            return SendWrapperError.WrongThreadPoll;
        }
        if (_.inner.isTaken()) {
            return SendWrapperError.AlreadyTaken;
        }
        let ptr = _.inner.derefMut();
        return ptr.pollNext(ctx);
    }

    /// Returns the bounds on the remaining length of the stream.
    pub fn sizeHint(*_): SizeHint {
        const ptr = _.inner.deref();
        return ptr.sizeHint();
    }

    /// Non-panicking sizeHint.
    pub fn trySizeHint(*_): SizeHint ! SendWrapperError {
        const ptr = _.inner.tryDeref()?;
        return ptr.sizeHint();
    }
}
