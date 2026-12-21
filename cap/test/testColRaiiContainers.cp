// cap/test/testColRaiiContainers.cp
// Layer 1 verification: Allocator-aware RAII containers (`OwnedBytes`, `OwnedStr`, `ManagedVec<T>`)
// Tests:
//   1. OwnedBytes / OwnedStr automatic ~init() scope cleanup under DebugAllocator -> 0 leaks
//   2. ManagedVec<u64> automatic ~init() scope cleanup + push/pop/reserve/get -> 0 leaks
//   3. FailingAllocator OOM sweep (0..48) across multiple OwnedStr & ManagedVec<i32> locals
//      with ZERO hand-written errdefer or alloc.free -> 0 leaks & 0 double-free.
//   4. Idempotent ~init() (0 double-free) & ArenaAllocator compatibility.

import std from "std";
import { expect, expect_eq } from "cap:test";
import { RaiiColError, OwnedBytes, OwnedStr, ManagedVec } from "cap:col";

fn runOwnedBytesScope(alloc: std.mem.Allocator): void! {
    let bytes = OwnedBytes.init(alloc);
    expect(bytes.isEmpty()).toBe(true);
    expect_eq(bytes.length(), 0 as usize);

    bytes.reserve(32)?;
    bytes.appendSlice("hello")?;
    bytes.appendByte(32)?; // ' '
    bytes.appendSlice("raii-world")?;

    expect(bytes.isEmpty()).toBe(false);
    expect_eq(bytes.length(), 16 as usize);
    expect(std.mem.eql(u8, bytes.asSlice(), "hello raii-world")).toBe(true);

    bytes.clear();
    expect(bytes.isEmpty()).toBe(true);
    expect_eq(bytes.length(), 0 as usize);

    bytes.appendSlice("reused")?;
    expect(std.mem.eql(u8, bytes.asSlice(), "reused")).toBe(true);

    let s: OwnedStr = OwnedStr.fromSlice(alloc, "owned-str-value")?;
    expect(std.mem.eql(u8, s.asSlice(), "owned-str-value")).toBe(true);
    expect_eq(s.length(), 15 as usize);
    // ZERO manual free / ZERO defer — automatic ~init() cleans up `s` and `bytes`.
}

fn runManagedVecScope(alloc: std.mem.Allocator): void! {
    let v = ManagedVec<u64>.init(alloc);
    expect(v.isEmpty()).toBe(true);
    expect_eq(v.length(), 0 as usize);
    expect_eq(v.capacity(), 0 as usize);

    v.reserve(10)?;
    expect(v.capacity() >= 10).toBe(true);

    let i: u64 = 0;
    while (i < 25) : (i += 1) {
        v.push(i * 10)?;
    }

    expect(v.isEmpty()).toBe(false);
    expect_eq(v.length(), 25 as usize);
    expect(v.capacity() >= 25).toBe(true);

    if (first := v.get(0)) {
        expect_eq(first, 0 as u64);
    } else {
        @panic("expected element at index 0");
    }
    if (mid := v.get(12)) {
        expect_eq(mid, 120 as u64);
    } else {
        @panic("expected element at index 12");
    }
    expect(v.get(99) == null).toBe(true);

    const slice = v.asSlice();
    expect_eq(slice.len, 25 as usize);
    expect_eq(slice[24], 240 as u64);

    if (popped := v.pop()) {
        expect_eq(popped, 240 as u64);
    } else {
        @panic("expected popped value");
    }
    expect_eq(v.length(), 24 as usize);

    v.clear();
    expect(v.isEmpty()).toBe(true);
    expect_eq(v.length(), 0 as usize);
    expect(v.pop() == null).toBe(true);
    // ZERO manual free / ZERO defer — automatic ~init() cleans up `v`.
}

fn runOomWorkload(alloc: std.mem.Allocator): void! {
    // Multiple OwnedStr and ManagedVec<i32> locals that grow multiple times.
    // ZERO hand-written errdefer or alloc.free — CP's automatic RAII ~init()
    // must clean up every partial allocation on any OOM exit path.
    let s1: OwnedStr = OwnedStr.fromSlice(alloc, "prefix-")?;
    let v1 = ManagedVec<i32>.init(alloc);
    let s2: OwnedStr = OwnedStr.init(alloc);
    let v2 = ManagedVec<i32>.init(alloc);

    let i: i32 = 0;
    while (i < 32) : (i += 1) {
        v1.push(i)?;
        s1.appendByte(65 + (i % 26) as u8)?;
        if ((i % 2) == 0) {
            v2.push(i * 3)?;
            s2.appendSlice("chunk")?;
        }
    }

    let s3: OwnedStr = OwnedStr.fromSlice(alloc, s1.asSlice())?;
    expect_eq(s3.length(), s1.length());
    expect_eq(v1.length(), 32 as usize);
    expect_eq(v2.length(), 16 as usize);
    expect_eq(s2.length(), 80 as usize);
}

test("1. OwnedBytes / OwnedStr automatic ~init() RAII scope cleanup (DebugAllocator 0 leaks)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    runOwnedBytesScope(gpa.allocator()) catch @panic("unexpected OOM in OwnedBytes test");
    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

test("2. ManagedVec<u64> automatic ~init() RAII scope cleanup + push/pop/reserve/get (DebugAllocator 0 leaks)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    runManagedVecScope(gpa.allocator()) catch @panic("unexpected OOM in ManagedVec test");
    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

test("3. FailingAllocator OOM sweep (0..48) with ZERO hand-written errdefer/free (0 leaks, 0 double-free)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const base = gpa.allocator();

    let oom_count: usize = 0;
    let ok_count: usize = 0;
    let fi: usize = 0;
    while (fi < 48) : (fi += 1) {
        let fa = std.testing.FailingAllocator.init(base, .{ .fail_index = fi });
        let ok = true;
        runOomWorkload(fa.allocator()) catch {
            ok = false;
            oom_count += 1;
        };
        if (ok) {
            ok_count += 1;
        }
    }

    expect(oom_count > 0).toBe(true);
    expect(ok_count > 0).toBe(true);

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

test("4. Idempotent ~init() (0 double-free) & ArenaAllocator compatibility", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    {
        let b = OwnedBytes.fromSlice(gpa.allocator(), "double-drop-safe") catch @panic("oom");
        b.~init();
        expect(b.isEmpty()).toBe(true);
        expect_eq(b.length(), 0 as usize);
        // Scope exit triggers automatic ~init() a second time -> must be a no-op (0 double-free).
    }
    {
        let v = ManagedVec<u32>.init(gpa.allocator());
        v.push(1) catch @panic("oom");
        v.push(2) catch @panic("oom");
        v.~init();
        expect(v.isEmpty()).toBe(true);
        expect_eq(v.capacity(), 0 as usize);
        // Scope exit triggers automatic ~init() a second time -> must be a no-op (0 double-free).
    }
    {
        let arena = std.heap.ArenaAllocator.init(gpa.allocator());
        defer arena.deinit();
        let s: OwnedStr = OwnedStr.fromSlice(arena.allocator(), "arena-owned") catch @panic("oom");
        let nums = ManagedVec<i32>.init(arena.allocator());
        nums.push(42) catch @panic("oom");
        expect(std.mem.eql(u8, s.asSlice(), "arena-owned")).toBe(true);
        expect_eq(nums.length(), 1 as usize);
    }
    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
