// Regression test for task-bun-20270102-opt-type-call-arg:
// Optional type suffix `T?` inside call arguments must lower to `?T` (not `try T`)
// for local/imported/namespaced/generic/alias types, while preserving `try` for
// runtime fallible calls, ALL_CAPS constants, and local variables.

import std from "std";
import { test, expect, expect_eq } from "cap:test";

const TopAlias = u32;
const lower_top_alias = i32;

pub struct Outer {
    pub struct Inner {
        x: i32 = 0,
    }

    pub static fn makeVal(): !i32 {
        return 42;
    }

    pub fn allocSelf(alloc: std.mem.Allocator, n: usize): ![]Outer.Inner? {
        const This = @This();
        return unsafe { alloc.alloc(This.Inner?, n) }?;
    }
}

fn customAlloc(comptime T: type, alloc: std.mem.Allocator, n: usize): ![]T {
    return unsafe { alloc.alloc(T, n) }?;
}

fn getErrVal(): !i32 {
    return 7;
}

fn main()! {
    test("optional type suffix T? inside call args and comptime type params", fn()! {
        const alloc = std.heap.page_allocator;

        let s1 = unsafe { alloc.alloc(Outer.Inner?, 2) }?;
        defer unsafe { alloc.free(s1); }
        s1[0] = Outer.Inner{ x: 11 };
        s1[1] = null;
        expect_eq(s1[0].?.x, 11);
        expect(s1[1] == null);

        let s2 = unsafe { alloc.alloc(std.mem.Allocator?, 1) }?;
        defer unsafe { alloc.free(s2); }
        s2[0] = null;
        expect(s2[0] == null);

        let s3 = unsafe { alloc.alloc(TopAlias?, 1) }?;
        defer unsafe { alloc.free(s3); }
        s3[0] = 99;
        expect_eq(s3[0].?, 99);

        let s4 = unsafe { alloc.alloc(lower_top_alias?, 1) }?;
        defer unsafe { alloc.free(s4); }
        s4[0] = -5;
        expect_eq(s4[0].?, -5);

        let s5 = unsafe { alloc.alloc(std.ArrayList(u8)?, 1) }?;
        defer unsafe { alloc.free(s5); }
        s5[0] = null;
        expect(s5[0] == null);

        let s6 = customAlloc(lower_top_alias?, alloc, 1)?;
        defer unsafe { alloc.free(s6); }
        expect_eq(s6.len, 1);

        const z1 = std.mem.zeroes(Outer.Inner?);
        const z2 = std.mem.zeroes(lower_top_alias?);
        expect(z1 == null);
        expect(z2 == null);

        const fn_local_type = u16;
        let s7 = unsafe { alloc.alloc(fn_local_type?, 1) }?;
        defer unsafe { alloc.free(s7); }
        s7[0] = 77;
        expect_eq(s7[0].?, 77);

        const o = Outer{};
        let s8 = o.allocSelf(alloc, 1)?;
        defer unsafe { alloc.free(s8); }
        s8[0] = null;
        expect(s8[0] == null);

        // Negative cases: runtime fallible calls & local error unions must remain `try`
        expect_eq(Outer.makeVal()?, 42);
        expect_eq(getErrVal()?, 7);
        const LocalErr: !i32 = 10;
        expect_eq(LocalErr?, 10);
    });
}
