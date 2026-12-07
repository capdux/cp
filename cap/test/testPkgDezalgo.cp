// Tests for dezalgo (npm/dezalgo@1.0.4)
import { test, expect } from "cap:test";
import { CtxPtr, Dezalgo } from "dezalgo";

struct Counter {
    calls: i32,
}

fn onCallback(ctx: CtxPtr) {
    if (ptr := ctx) {
        unsafe {
            let counter: *Counter = @ptrCast(@alignCast(ptr));
            counter.calls += 1;
        }
    }
}

test("dezalgo: defers synchronous invoke until flush", () => {
    let counter = Counter { calls: 0 };
    let dz = Dezalgo.wrap(&onCallback);

    // Invoked while still in sync phase -> deferred, not called yet
    unsafe { dz.invoke(@ptrCast(&counter)); }
    expect(counter.calls).toBe(0);
    expect(dz.pending).toBe(true);

    // Flushing executes the deferred callback and transitions to async phase
    const ran = dz.flush();
    expect(ran).toBe(true);
    expect(counter.calls).toBe(1);
    expect(dz.sync).toBe(false);
    expect(dz.flush()).toBe(false);
});

test("dezalgo: invokes immediately once async phase is entered", () => {
    let counter = Counter { calls: 0 };
    let dz = Dezalgo.wrap(&onCallback);

    // Flush first without any pending call -> transitions to async phase
    expect(dz.flush()).toBe(false);
    expect(dz.sync).toBe(false);

    // Subsequent invoke fires immediately
    unsafe { dz.invoke(@ptrCast(&counter)); }
    expect(counter.calls).toBe(1);
    expect(dz.pending).toBe(false);
});
