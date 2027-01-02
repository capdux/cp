import std from "std";
import { test, expect_eq } from "cap:test";
import { RemoteAlloc, remoteMakeObj } from "./fixtures/comptime_ret_mod.cp";

struct Foo {
    x: u32,
}

struct LocalAlloc {
    alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): LocalAlloc {
        return LocalAlloc{ alloc: alloc };
    }

    pub static fn createObj(comptime T: type, alloc: std.mem.Allocator): (*T)! {
        return unsafe { alloc.create(T) };
    }

    pub static fn destroyObj(alloc: std.mem.Allocator, ptr: anytype) {
        unsafe { alloc.destroy(ptr); }
    }

    pub fn createInst(*_, comptime T: type): (*T)! {
        return unsafe { _.alloc.create(T) };
    }
}

pub fn main()! {
    test("same-file static & instance comptime T: type return substitution", fn()! {
        const alloc = std.heap.page_allocator;
        let f = LocalAlloc.createObj(Foo, alloc)?;
        defer LocalAlloc.destroyObj(alloc, f);
        f.* = Foo{ x: 42 };
        expect_eq(f.x, 42 as u32);

        let la = LocalAlloc.init(alloc);
        let f2 = la.createInst(Foo)?;
        defer LocalAlloc.destroyObj(alloc, f2);
        f2.* = Foo{ x: 99 };
        expect_eq(f2.x, 99 as u32);
    });

    test("cross-module static, instance & free-fn comptime T: type return substitution", fn()! {
        const alloc = std.heap.page_allocator;

        let f = RemoteAlloc.createObj(Foo, alloc)?;
        defer RemoteAlloc.destroyObj(alloc, f);
        f.* = Foo{ x: 42 };
        expect_eq(f.x, 42 as u32);

        let ra = RemoteAlloc.init(alloc);
        let f2 = ra.createViaInst(Foo)?;
        defer RemoteAlloc.destroyObj(alloc, f2);
        f2.* = Foo{ x: 77 };
        expect_eq(f2.x, 77 as u32);

        let f3 = remoteMakeObj(Foo, alloc)?;
        defer RemoteAlloc.destroyObj(alloc, f3);
        f3.* = Foo{ x: 123 };
        expect_eq(f3.x, 123 as u32);

        let slice = RemoteAlloc.allocTyped(Foo, alloc, 2)?;
        defer RemoteAlloc.freeTyped(Foo, alloc, slice);
        slice[0] = Foo{ x: 7 };
        slice[1] = Foo{ x: 8 };
        expect_eq(slice[0].x + slice[1].x, 15 as u32);

        let opt_slots = RemoteAlloc.allocTyped(Foo?, alloc, 2)?;
        defer RemoteAlloc.freeTyped(Foo?, alloc, opt_slots);
        opt_slots[0] = null;
        opt_slots[1] = Foo{ x: 9 };
        expect_eq(opt_slots[0] == null, true);
        if (v := opt_slots[1]) {
            expect_eq(v.x, 9 as u32);
        } else {
            expect_eq(1 as u32, 0 as u32);
        }

        if (m := RemoteAlloc.maybeDefault(Foo, true, Foo{ x: 55 })) {
            expect_eq(m.x, 55 as u32);
        } else {
            expect_eq(1 as u32, 0 as u32);
        }
    });
}
