// Regression test for Pure-CP self-hosted cpc_cp fixes:
// 1. task-capchat-20270101-selfhost-cp-eq-int / task-capeda-20270101-selfhost-cp-eq-int:
//    cp_eq / cp_eq_impl cross-type int/comptime_int, float/comptime_float, optional, error_set.
// 2. task-capeda-20270101-selfhost-comptime-float-if:
//    untyped & typed runtime `if` expressions returning float/int literals emit @as(f64/i32/T, ...).
// 3. task-capcode-20270101-cpc-selfhost-regressions:
//    optional LHS reassignment inside `while (cur != null)` emits `cur = ...` instead of `(cur.?) = ...`.

import { test, expect, expect_eq } from "cap:test";
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

struct WalkNode {
    val: i32,
    next: (*WalkNode)?,
}

fn walkNodes(head: (*WalkNode)?): i32 {
    let sum: i32 = 0;
    let cur: (*WalkNode)? = head;
    while (cur != null) {
        const n = cur.?;
        sum += n.val;
        cur = n.next;
    }
    return sum;
}

fn clearNarrowedOpt(initial: i32?): bool {
    let cur: i32? = initial;
    if (cur != null) {
        cur = null;
        return cur == null;
    }
    return true;
}

struct ScopeBox {
    val: i32,
}

fn borrowSameScopeAfterDefer(flag: bool): i32 {
    let owned = ScopeBox{ val: 99 };
    defer { * = &owned; }
    let ptr: (*const ScopeBox)? = null;
    if (flag) {
        ptr = &owned;
    }
    if (p := ptr) return p.val;
    return 0;
}

const ContainerStruct = struct {
    n: u32,
    fn bump(*_): u32! {
        _.n += 1;
        return _.n;
    }
    fn run(*_)! {
        * = _.bump()?;
    }
};

pub const ZigStyleErr = error{
    TooSmall,
    AuthFailed,
};

fn checkZigStyleErr(n: usize): ZigStyleErr!u32 {
    if (n < 4) {
        return ZigStyleErr.TooSmall;
    }
    return 42;
}

struct SliceItem {
    id: u32,
}

fn firstSliceItemPtr(arr: []const SliceItem): (*const SliceItem)? {
    const items = arr;
    if (items.len == 0) return null;
    return *items[0];
}

struct DummyStore {
    v: u32 = 0,
}

struct DummyAlloc {}

struct StaticUnnamedParam {
    pub static fn createWithCtx(_: DummyAlloc, store: *DummyStore): u32 {
        store.v += 1;
        return store.v;
    }
    pub static fn create(allocator: DummyAlloc, store: *DummyStore): u32 {
        return StaticUnnamedParam.createWithCtx(allocator, store);
    }
}

const HashErr = error { Fail };

fn makeFailHash(): HashErr![64]u8 {
    return HashErr.Fail;
}

struct PublicRule {
    pub prefix: []const u8 = "",
}

struct StoredRule {
    pub prefix: []const u8 = "",
    pub fn asPublic(): PublicRule {
        return PublicRule{ prefix: _.prefix };
    }
}

fn findPublicRule(rules: []const StoredRule): PublicRule? {
    let i: usize = 0;
    while (i < rules.len) : (i += 1) {
        const entry = rules[i];
        return entry.asPublic();
    }
    return null;
}

const PROTO_VER: u32 = 1;

fn price(): u32 {
    return 19900;
}

fn calcSleepMw(typ_mw: f64): f64 {
    const sleep_mw = if (typ_mw >= 2000.0) 180.0 else 4.5;
    return sleep_mw * 2.0;
}

fn calcNestedFloatIf(level: i32): f64 {
    const factor = if (level >= 3) 4.5 else if (level == 2) 2.25 else 1.0;
    return factor;
}

fn calcTypedF32If(flag: bool): f32 {
    const v: f32 = if (flag) 1.5 else 0.5;
    return v;
}

fn calcIntIf(flag: bool): i32 {
    const n = if (flag) 10 else 20;
    return n;
}

fn calcMixedNumIf(flag: bool): f64 {
    const m = if (flag) 1 else 2.5;
    return m;
}

const MatcherStruct = struct {
    pub static fn match(s: []const u8): u8 {
        return if (s.len > 0) 1 else 0;
    }
};

fn main() {
    test("cp_eq: cross-type int and comptime_int", () => {
        expect_eq(PROTO_VER, 1);
        expect_eq(price(), 19900);
        const a: u8 = 42;
        const b: i64 = 42;
        expect_eq(a, b);
        expect_eq(b, 42);
    });

    test("cp_eq: cross-type float and comptime_float", () => {
        const x: f64 = 360.0;
        const y: f32 = 1.5;
        expect_eq(x, 360.0);
        expect_eq(y, 1.5);
        expect_eq(calcSleepMw(3000.0), 360.0);
        expect_eq(calcSleepMw(500.0), 9.0);
    });

    test("cp_eq: optional equality with value and null", () => {
        const opt_v: u32? = 7;
        const opt_n: u32? = null;
        expect(opt_v == 7);
        expect(opt_n == null);
        expect_eq(opt_v, 7);
    });

    test("runtime if with float and int literals", () => {
        expect_eq(calcNestedFloatIf(3), 4.5);
        expect_eq(calcNestedFloatIf(2), 2.25);
        expect_eq(calcNestedFloatIf(0), 1.0);
        expect_eq(calcTypedF32If(true), 1.5);
        expect_eq(calcTypedF32If(false), 0.5);
        expect_eq(calcIntIf(true), 10);
        expect_eq(calcIntIf(false), 20);
        expect_eq(calcMixedNumIf(true), 1.0);
        expect_eq(calcMixedNumIf(false), 2.5);
    });

    test("optional LHS narrowing reassignment inside while/if != null", () => {
        let n3 = WalkNode{ val: 30, next: null };
        let n2 = WalkNode{ val: 20, next: *n3 };
        let n1 = WalkNode{ val: 10, next: *n2 };
        expect_eq(walkNodes(*n1), 60);
        expect_eq(walkNodes(null), 0);
        expect(clearNarrowedOpt(42));
    });

    test("same-scope borrow after defer does not trigger false lifetime escape", () => {
        expect_eq(borrowSameScopeAfterDefer(true), 99);
        expect_eq(borrowSameScopeAfterDefer(false), 0);
    });

    test("star-assign try inside const X = struct method emits try not prefix ?", () => {
        let s = ContainerStruct{ n: 41 };
        s.run() catch {};
        expect_eq(s.n, 42);
    });

    test("pub const MyErr = error{...} lowers MyErr!T as native Zig error union", () => {
        const ok = checkZigStyleErr(8) catch 0;
        const bad = checkZigStyleErr(1) catch 99;
        expect_eq(ok, 42);
        expect_eq(bad, 99);
    });

    test("const slice element address-of *items[0] is allowed", () => {
        const arr = [SliceItem{ id: 77 }];
        const p = firstSliceItemPtr(arr[0..1]);
        expect(p != null);
        expect_eq(p.?.id, 77);
    });

    test("non-owning ManagedVec.get / ManagedStringMap.valueAt do not double-free RAII values", () => {
        const alloc = std.heap.c_allocator;
        let v = ManagedVec<OwnedBytes>.init(alloc);
        defer {
            if (p := v.atMut(0)) p.deinit();
            v.deinit();
        }
        let b = OwnedBytes.fromSlice(alloc, "hello") catch unreachable;
        v.push(move b) catch unreachable;
        if (w := v.get(0)) {
            expect_eq(w.asSlice(), "hello");
        }

        let m = ManagedStringMap<OwnedBytes>.init(alloc);
        defer {
            let si: usize = 0;
            while (si < m.slotCount()) : (si += 1) {
                if (m.isOccupied(si)) {
                    let mv = m.valueAt(si);
                    mv.deinit();
                }
            }
            m.deinit();
        }
        let b2 = OwnedBytes.fromSlice(alloc, "world") catch unreachable;
        m.put("k", move b2) catch unreachable;
        let si: usize = 0;
        while (si < m.slotCount()) : (si += 1) {
            if (m.isOccupied(si)) {
                const got = m.valueAt(si);
                expect_eq(got.asSlice(), "world");
            }
        }
    });

    test("static fn with unnamed _: T first param keeps exact param index alignment", () => {
        const a = DummyAlloc{};
        let st = DummyStore{ v: 10 };
        expect_eq(StaticUnnamedParam.create(a, *st), 11);
    });

    test("repeat array [0; 64] inside labeled catch block inherits [64]u8 element type", () => {
        let hit = false;
        * = makeFailHash() catch |e| blk: {
            hit = (e == HashErr.Fail);
            break :blk [0; 64];
        };
        expect(hit);
    });

    test("value struct containing []const u8 is not misclassified as stack-bound ref struct", () => {
        const rs = [StoredRule{ prefix: "rpc." }];
        const found = findPublicRule(rs[0..1]);
        expect(found != null);
        expect_eq(found.?.prefix, "rpc.");
    });

    test("untyped std.AutoHashMap(u32, void).init lowers put(k, {}) to void {}", () => {
        let visited = std.AutoHashMap(u32, void).init(std.heap.c_allocator);
        defer visited.deinit();
        visited.put(7, {}) catch unreachable;
        expect(visited.contains(7));
    });

    test("Type.match(s) emits full call expression instead of empty RHS", () => {
        const x = MatcherStruct.match("abc");
        expect_eq(x, 1);
    });
}
