// Tests for thread-id (crates.io/thread-id@5.1.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    get,
    getAtomicFallback,
    activeBackend,
    isSameThread,
    ThreadId,
    ThreadIdBackend,
} from "thread-id";

test("thread-id: get() is consistent on the same thread", () => {
    const first = get();
    const second = get();
    expect(first == second).toBe(true);
    expect(isSameThread(first, second)).toBe(true);
});

test("thread-id: ThreadId wrapper and activeBackend", () => {
    const tid1 = ThreadId.current();
    const tid2 = ThreadId.current();
    expect(tid1.eql(tid2)).toBe(true);
    expect(tid1.asUsize() == get()).toBe(true);

    const backend = activeBackend();
    expect(backend == ThreadIdBackend.Posix or backend == ThreadIdBackend.Darwin or backend == ThreadIdBackend.Windows).toBe(true);
});

test("thread-id: atomic fallback is stable per thread", () => {
    const a = getAtomicFallback();
    const b = getAtomicFallback();
    expect(a > 0).toBe(true);
    expect(a == b).toBe(true);
});
