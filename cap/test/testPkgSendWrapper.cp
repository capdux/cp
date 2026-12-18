// cap/test/testPkgSendWrapper.cp — Tests for send-wrapper package
import { test, expect } from "cap:test";
import {
    SendWrapper,
    SendWrapperError,
    SendWrapperFuture,
    SendWrapperStream,
    Poll,
    PollTag,
    SizeHint,
    ThreadId,
    currentThreadId,
    needsDrop,
} from "send-wrapper";

const std = @import("std");

struct NonTrivialResource {
    pub id: i32;
    pub dropped_flag: *bool;

    pub fn deinit(*_) {
        _.dropped_flag.* = true;
    }
}

struct CounterFuture {
    pub remaining: u32;
    pub result: i32;

    pub fn poll(*_, _ctx: *anyopaque): Poll<i32> {
        if (_.remaining == 0) {
            return Poll<i32>.ready(_.result);
        }
        _.remaining -= 1;
        return Poll<i32>.pending();
    }
}

struct RangeStream {
    pub cur: i32;
    pub end: i32;

    pub fn pollNext(*_, _ctx: *anyopaque): Poll<i32?> {
        if (_.cur >= _.end) {
            return Poll<i32?>.ready(null);
        }
        const v = _.cur;
        _.cur += 1;
        return Poll<i32?>.ready(v);
    }

    pub fn sizeHint(): SizeHint {
        const rem: usize = if (_.end > _.cur) @intCast(_.end - _.cur) else 0;
        return SizeHint.init(rem, rem);
    }
}

fn isErr(res: auto, expected: SendWrapperError): bool {
    * = res catch (e) {
        return e == expected;
    };
    return false;
}

struct ThreadCheckCtx {
    pub wrapper: *SendWrapper<i32>;
    pub valid_on_other: bool = true;
    pub deref_failed: bool = false;
    pub take_failed: bool = false;
}

fn workerCheck(ctx: *ThreadCheckCtx) {
    ctx.valid_on_other = ctx.wrapper.valid();
    ctx.deref_failed = isErr(ctx.wrapper.tryDeref(), SendWrapperError.WrongThreadDeref);
    ctx.take_failed = isErr(ctx.wrapper.tryTake(), SendWrapperError.WrongThreadDeref);
}

test("send-wrapper basic deref, derefMut, take, clone", () => {
    let w = SendWrapper<i32>.new(42);
    expect(w.valid()).toBe(true);
    expect(w.threadId() == currentThreadId()).toBe(true);
    expect(w.deref().*).toBe(42);

    let p = w.derefMut();
    p.* = 99;
    expect(w.deref().*).toBe(99);

    let cloned = w.clone();
    expect(cloned.deref().*).toBe(99);

    const taken = w.take();
    expect(taken).toBe(99);
    expect(w.isTaken()).toBe(true);
    expect(isErr(w.tryDeref(), SendWrapperError.AlreadyTaken)).toBe(true);
});

test("send-wrapper real cross-thread checks", () => {
    let w = SendWrapper<i32>.new(123);
    let ctx = ThreadCheckCtx { wrapper: &w };
    const t = std.Thread.spawn(.{}, workerCheck, .{&ctx})?;
    t.join();

    expect(ctx.valid_on_other).toBe(false);
    expect(ctx.deref_failed).toBe(true);
    expect(ctx.take_failed).toBe(true);
    expect(w.valid()).toBe(true);
    expect(w.deref().*).toBe(123);
});

test("send-wrapper trivial vs non-trivial drop", () => {
    expect(needsDrop(i32)).toBe(false);
    expect(needsDrop(NonTrivialResource)).toBe(true);

    const other_tid: ThreadId = currentThreadId() +% 1;
    let trivial = SendWrapper<i32>.newWithThreadId(7, other_tid);
    expect(trivial.valid()).toBe(false);
    trivial.tryDeinit()?;
    expect(trivial.isTaken()).toBe(true);

    let dropped = false;
    let res = SendWrapper<NonTrivialResource>.newWithThreadId(
        NonTrivialResource { id: 1, dropped_flag: &dropped },
        other_tid,
    );
    expect(isErr(res.tryDeinit(), SendWrapperError.WrongThreadDrop)).toBe(true);
    expect(dropped).toBe(false);

    let res2 = SendWrapper<NonTrivialResource>.new(
        NonTrivialResource { id: 2, dropped_flag: &dropped },
    );
    res2.deinit();
    expect(dropped).toBe(true);
});

test("send-wrapper future and stream adapters", () => {
    let dummy: u8 = 0;
    let ctx_ptr: *anyopaque = unsafe { @ptrCast(&dummy) };

    let fut = SendWrapperFuture<CounterFuture, i32>.new(CounterFuture { remaining: 1, result: 77 });
    expect(fut.valid()).toBe(true);
    const p1 = fut.poll(ctx_ptr);
    expect(p1.isPending()).toBe(true);
    const p2 = fut.poll(ctx_ptr);
    expect(p2.isReady()).toBe(true);
    expect(p2.unwrap()).toBe(77);

    const other_tid: ThreadId = currentThreadId() +% 1;
    let bad_fut = SendWrapperFuture<CounterFuture, i32>.newWithThreadId(
        CounterFuture { remaining: 0, result: 1 },
        other_tid,
    );
    expect(isErr(bad_fut.tryPoll(ctx_ptr), SendWrapperError.WrongThreadPoll)).toBe(true);

    let st = SendWrapperStream<RangeStream, i32>.new(RangeStream { cur: 10, end: 12 });
    const h = st.sizeHint();
    expect(h.lower).toBe(2);
    const s1 = st.pollNext(ctx_ptr);
    expect(s1.isReady()).toBe(true);
    expect(s1.unwrap().?).toBe(10);
    const s2 = st.pollNext(ctx_ptr);
    expect(s2.unwrap().?).toBe(11);
    const s3 = st.pollNext(ctx_ptr);
    expect(s3.unwrap() == null).toBe(true);
});
