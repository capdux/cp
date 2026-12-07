// Tests for spinning-top (crates.io/spinning_top@0.4.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Spin,
    Backoff,
    RawSpinlock,
    Spinlock,
    BackoffSpinlock,
    RawRwSpinlock,
    RwSpinlock,
    BackoffRwSpinlock,
} from "spinning-top";

struct Pair {
    a: i32,
    b: i32,
}

test("spinning-top: Relax strategies Spin and Backoff", () => {
    let s = Spin.init();
    s.relax();
    s.relax();
    expect(s.spinCount()).toBe(2);
    s.reset();
    expect(s.spinCount()).toBe(0);

    let b = Backoff.init();
    expect(b.isCompleted()).toBe(false);
    b.relax();
    expect(b.currentStep()).toBe(1);
    expect(b.totalHints()).toBe(1);
    b.relax();
    expect(b.currentStep()).toBe(2);
    expect(b.totalHints()).toBe(3);
    b.reset();
    expect(b.currentStep()).toBe(0);
});

test("spinning-top: RawSpinlock tryLock, isLocked, unlock", () => {
    let raw = RawSpinlock(Spin).init();
    expect(raw.isLocked()).toBe(false);
    expect(raw.tryLock()).toBe(true);
    expect(raw.isLocked()).toBe(true);
    expect(raw.tryLock()).toBe(false);
    raw.unlock();
    expect(raw.isLocked()).toBe(false);
    expect(raw.tryLock()).toBe(true);
    raw.unlock();
});

test("spinning-top: Spinlock and BackoffSpinlock guards + map", () => {
    let mu = Spinlock(Pair).init(Pair{ .a = 10, .b = 20 });
    expect(mu.isLocked()).toBe(false);

    {
        let g = mu.lock();
        expect(mu.isLocked()).toBe(true);
        expect(mu.tryLock() == null).toBe(true);
        let mapped = g.map(i32, &g.getMut().b);
        expect(mapped.get().*).toBe(20);
        mapped.set(99);
        mapped.unlock();
    }

    expect(mu.isLocked()).toBe(false);
    const val = mu.intoInner();
    expect(val.a).toBe(10);
    expect(val.b).toBe(99);

    let bmu = BackoffSpinlock(u32).init(1);
    {
        let g = bmu.lock();
        defer g.unlock();
        g.store(g.load() + 41);
    }
    expect(bmu.intoInner()).toBe(42);
});

test("spinning-top: RwSpinlock multiple readers, exclusive writer, upgrade and downgrade", () => {
    let rw = RwSpinlock(i32).init(5);
    expect(rw.isLocked()).toBe(false);

    // Multiple concurrent readers
    let r1 = rw.read();
    let r2 = rw.read();
    expect(r1.load()).toBe(5);
    expect(r2.load()).toBe(5);
    expect(rw.readerCount()).toBe(2);
    expect(rw.tryWrite() == null).toBe(true);

    // Upgradable reader can coexist with shared readers
    let u = rw.tryUpgradableRead().?;
    expect(u.load()).toBe(5);
    // Cannot acquire a second upgradable reader
    expect(rw.tryUpgradableRead() == null).toBe(true);
    // Cannot upgrade while r1, r2 are active
    expect(u.tryUpgrade() == null).toBe(true);

    r1.unlock();
    r2.unlock();
    expect(rw.readerCount()).toBe(0);

    // Now upgrade succeeds
    let w = u.tryUpgrade().?;
    expect(rw.isLockedExclusive()).toBe(true);
    w.store(42);
    expect(rw.tryRead() == null).toBe(true);

    // Downgrade write -> upgradable -> shared
    let u2 = w.downgradeToUpgradable();
    expect(rw.isLockedExclusive()).toBe(false);
    let r3 = u2.downgrade();
    expect(r3.load()).toBe(42);
    expect(rw.readerCount()).toBe(1);
    r3.unlock();
    expect(rw.isLocked()).toBe(false);
});

test("spinning-top: BackoffRwSpinlock write downgrade to shared read", () => {
    let rw = BackoffRwSpinlock(u64).init(100);
    let w = rw.write();
    w.store(250);
    let r = w.downgrade();
    expect(r.load()).toBe(250);
    expect(rw.isLockedExclusive()).toBe(false);
    expect(rw.readerCount()).toBe(1);
    let r2 = rw.tryRead().?;
    expect(r2.load()).toBe(250);
    r.unlock();
    r2.unlock();
    expect(rw.isLocked()).toBe(false);
});
