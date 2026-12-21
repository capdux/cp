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
import { RaiiColError, OwnedBytes, OwnedStr, ManagedVec, ManagedStringMap, ManagedAutoMap } from "cap:col";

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

fn runManagedVecAndBytesOpsScope(alloc: std.mem.Allocator): void! {
    // ManagedVec<i32> extended ops
    let v = ManagedVec<i32>.init(alloc);
    v.ensureUnusedCapacity(8)?;
    v.appendAssumeCapacity(10);
    v.appendAssumeCapacity(30);
    v.appendAssumeCapacity(40);
    v.insert(1, 20)?; // [10, 20, 30, 40]
    expect_eq(v.length(), 4 as usize);

    if (p := v.atMut(2)) {
        p.* = 35;
    } else {
        @panic("atMut(2) expected pointer");
    }
    let ms = v.asMutSlice();
    ms[3] = 45; // [10, 20, 35, 45]
    expect_eq(v.get(2).?, 35 as i32);
    expect_eq(v.get(3).?, 45 as i32);

    const ord = v.orderedRemove(1).?; // removes 20 -> [10, 35, 45]
    expect_eq(ord, 20 as i32);
    expect_eq(v.length(), 3 as usize);
    expect_eq(v.get(1).?, 35 as i32);

    const swp = v.swapRemove(0).?; // removes 10, swaps 45 into 0 -> [45, 35]
    expect_eq(swp, 10 as i32);
    expect_eq(v.length(), 2 as usize);
    expect_eq(v.get(0).?, 45 as i32);

    const cap_before = v.capacity();
    v.clearRetainingCapacity();
    expect(v.isEmpty()).toBe(true);
    expect_eq(v.capacity(), cap_before);

    // OwnedBytes extended ops: appendFmt, clearRetainingCapacity, toOwnedSlice
    let b = OwnedBytes.init(alloc);
    b.appendFmt("id={d},tag={s}", .{ 7 as u32, "ok" })?;
    expect(std.mem.eql(u8, b.asSlice(), "id=7,tag=ok")).toBe(true);

    const b_cap = b.capacity();
    b.clearRetainingCapacity();
    expect(b.isEmpty()).toBe(true);
    expect_eq(b.capacity(), b_cap);

    b.appendFmt("v={d}", .{ 99 as u32 })?;
    const owned = b.toOwnedSlice()?;
    defer {
        unsafe { alloc.free(owned); }
    }
    expect(b.isEmpty()).toBe(true);
    expect(std.mem.eql(u8, owned, "v=99")).toBe(true);
}

fn runManagedMapsScope(alloc: std.mem.Allocator): void! {
    // 1. ManagedStringMap<u64> with 24 entries (triggers multiple 2x rehashes) + tombstone reuse
    let sm = ManagedStringMap<u64>.init(alloc);
    expect(sm.isEmpty()).toBe(true);

    let i: u64 = 0;
    while (i < 24) : (i += 1) {
        let kb = OwnedBytes.init(alloc);
        kb.appendFmt("key-{d}", .{ i })?;
        sm.put(kb.asSlice(), i * 100)?;
    }
    expect_eq(sm.count(), 24 as usize);
    expect(sm.contains("key-0")).toBe(true);
    expect(sm.contains("key-23")).toBe(true);
    expect(sm.contains("missing")).toBe(false);
    expect_eq(sm.get("key-12").?, 1200 as u64);

    // Mutate in place via getPtr
    if (vp := sm.getPtr("key-12")) {
        vp.* = 9999;
    } else {
        @panic("expected key-12 ptr");
    }
    expect_eq(sm.get("key-12").?, 9999 as u64);

    // Overwrite existing key (must not leak old key copy or bump count)
    sm.put("key-12", 12345)?;
    expect_eq(sm.count(), 24 as usize);
    expect_eq(sm.get("key-12").?, 12345 as u64);

    // fetchRemove + tombstone re-insert
    const removed = sm.fetchRemove("key-5").?;
    expect_eq(removed, 500 as u64);
    expect_eq(sm.count(), 23 as usize);
    expect(sm.get("key-5") == null).toBe(true);
    sm.put("key-5", 5555)?;
    expect_eq(sm.count(), 24 as usize);
    expect_eq(sm.get("key-5").?, 5555 as u64);

    // clearRetainingCapacity frees owned key copies and keeps table allocation
    const cap_keep = sm.capacity();
    sm.clearRetainingCapacity();
    expect(sm.isEmpty()).toBe(true);
    expect_eq(sm.capacity(), cap_keep);
    sm.put("fresh", 42)?;
    expect_eq(sm.get("fresh").?, 42 as u64);

    // 2. ManagedAutoMap<u32, i64> with rehash + getPtr + remove
    let am = ManagedAutoMap<u32, i64>.init(alloc);
    let k: u32 = 0;
    while (k < 20) : (k += 1) {
        am.put(k, (k as i64) * -10)?;
    }
    expect_eq(am.count(), 20 as usize);
    expect_eq(am.get(15).?, -150 as i64);
    if (ap := am.getPtr(15)) {
        ap.* = 777;
    } else {
        @panic("expected key 15 ptr");
    }
    expect_eq(am.get(15).?, 777 as i64);
    expect(am.remove(15)).toBe(true);
    expect(am.remove(15)).toBe(false);
    expect_eq(am.count(), 19 as usize);
}

fn runManagedMapsOomWorkload(alloc: std.mem.Allocator): void! {
    let sm = ManagedStringMap<u64>.init(alloc);
    let am = ManagedAutoMap<u32, u64>.init(alloc);
    let v = ManagedVec<u32>.init(alloc);

    let i: u32 = 0;
    while (i < 16) : (i += 1) {
        let kb = OwnedBytes.init(alloc);
        kb.appendFmt("k{d}", .{ i })?;
        sm.put(kb.asSlice(), i as u64)?;
        am.put(i, (i as u64) * 2)?;
        v.push(i)?;
    }
    expect_eq(sm.count(), 16 as usize);
    expect_eq(am.count(), 16 as usize);
    expect_eq(v.length(), 16 as usize);
}

test("5. ManagedVec & OwnedBytes extended ops (insert/remove/atMut/appendFmt/toOwnedSlice, 0 leaks)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    runManagedVecAndBytesOpsScope(gpa.allocator()) catch @panic("unexpected OOM in test 5");
    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

test("6. ManagedStringMap<u64> & ManagedAutoMap<u32, i64> CRUD/rehash/tombstone/clear (0 leaks)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    runManagedMapsScope(gpa.allocator()) catch @panic("unexpected OOM in test 6");
    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

test("7. FailingAllocator OOM sweep (0..96) on ManagedStringMap & ManagedAutoMap (0 leaks, 0 double-free)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const base = gpa.allocator();

    let oom_hits: usize = 0;
    let ok_hits: usize = 0;
    let fi: usize = 0;
    while (fi < 96) : (fi += 1) {
        let fa = std.testing.FailingAllocator.init(base, .{ .fail_index = fi });
        let ok = true;
        runManagedMapsOomWorkload(fa.allocator()) catch {
            ok = false;
            oom_hits += 1;
        };
        if (ok) {
            ok_hits += 1;
        }
    }

    expect(oom_hits > 0).toBe(true);
    expect(ok_hits > 0).toBe(true);

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

struct RaiiVecHolder {
    vec: ManagedVec<u32>,

    pub fn deinit(*_) {
        _.vec.deinit();
    }
}

fn makeRaiiVecHolder(alloc: std.mem.Allocator): RaiiVecHolder! {
    let v = ManagedVec<u32>.init(alloc);
    v.push(42)?;
    v.push(84)?;
    // Moving `v` into struct literal field must set `__v_moved = true` (0 UAF!).
    return RaiiVecHolder{ vec: v };
}

test("8. RAII move-flag transfer on struct-literal field, field assign & container push (0 UAF, 0 leaks)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    // 1) Struct literal field move
    {
        let h = makeRaiiVecHolder(alloc) catch @panic("oom");
        defer h.deinit();
        expect_eq(h.vec.length(), 2 as usize);
        expect_eq(h.vec.get(0).?, 42 as u32);
        expect_eq(h.vec.get(1).?, 84 as u32);
    }

    // 2) Field assignment move
    {
        let holder = RaiiVecHolder{ vec: ManagedVec<u32>.init(alloc) };
        defer holder.deinit();
        {
            let tmp = ManagedVec<u32>.init(alloc);
            tmp.push(99) catch @panic("oom");
            holder.vec = tmp;
        }
        expect_eq(holder.vec.length(), 1 as usize);
        expect_eq(holder.vec.get(0).?, 99 as u32);
    }

    // 3) Container sink pass-by-value push
    {
        let outer = ManagedVec<RaiiVecHolder>.init(alloc);
        defer {
            let i: usize = 0;
            while (i < outer.items.len) : (i += 1) {
                outer.items[i].deinit();
            }
        }
        {
            let inner = ManagedVec<u32>.init(alloc);
            inner.push(777) catch @panic("oom");
            let item = RaiiVecHolder{ vec: inner };
            outer.push(item) catch @panic("oom");
        }
        expect_eq(outer.length(), 1 as usize);
        expect_eq(outer.items[0].vec.get(0).?, 777 as u32);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});

fn makeOptRaiiVec(alloc: std.mem.Allocator): (ManagedVec<u32>)? {
    let v = ManagedVec<u32>.init(alloc);
    v.push(123) catch return null;
    return v;
}

test("9. Optional RAII unwrap (`let v = v_opt.?` & `let v2 = v1`) sets __src_moved (0 double-free, 0 leaks)", () => {
    let gpa = std.heap.DebugAllocator(.{}){};
    const alloc = gpa.allocator();

    {
        let v_opt = makeOptRaiiVec(alloc);
        expect(v_opt != null).toBe(true);
        let v = v_opt.?;
        expect_eq(v.length(), 1 as usize);
        expect_eq(v.get(0).?, 123 as u32);
        // Moving `v` into `v2` must also set `__v_moved = true`.
        let v2 = v;
        expect_eq(v2.get(0).?, 123 as u32);
    }

    const leak_status = gpa.deinit();
    expect(leak_status == .ok).toBe(true);
});
