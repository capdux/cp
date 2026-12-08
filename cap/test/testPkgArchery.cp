// cap/test/testPkgArchery.cp — Tests for archery package
import {
    PointerKindTag,
    ErasedPtr,
    RcK,
    ArcK,
    ArcTK,
    SharedPointer,
    CrossKind,
} from "archery";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

struct KindTest<P> {
    pub static fn run(alloc: std.mem.Allocator) {
    // 1. new / deref / strongCount / isUnique
    let p1 = SharedPointer<i64, P>.new(alloc, 42) catch @panic("oom");
    assertTrue(p1.deref() == 42);
    assertTrue(p1.strongCount() == 1);
    assertTrue(p1.isUnique());

    // 2. getMut succeeds when unique
    if (m := p1.getMut()) {
        m.* = 100;
    } else {
        @panic("expected getMut to succeed");
    }
    assertTrue(p1.deref() == 100);

    // 3. clone increments strongCount, getMut returns null, ptrEq is true
    let p2 = p1.clone();
    assertTrue(p1.strongCount() == 2);
    assertTrue(p2.strongCount() == 2);
    assertTrue(!p1.isUnique());
    assertTrue(p1.ptrEq(p2));
    assertTrue(p1.eq(p2));
    assertTrue(p1.getMut() == null);

    // 4. tryUnwrap fails while shared
    const u_fail = p2.tryUnwrap();
    assertTrue(u_fail.isErr());
    assertTrue(p1.strongCount() == 2);

    // 5. makeMut performs copy-on-write
    const cow = p2.makeMut() catch @panic("makeMut oom");
    cow.* = 999;
    assertTrue(p1.deref() == 100);
    assertTrue(p2.deref() == 999);
    assertTrue(p1.strongCount() == 1);
    assertTrue(p2.strongCount() == 1);
    assertTrue(!p1.ptrEq(p2));
    assertTrue(p1.ne(p2));

    // 6. tryUnwrap succeeds when unique
    const u_ok = p2.tryUnwrap();
    assertTrue(u_ok.isOk());
    assertTrue(u_ok.value == 999);
    assertTrue(p2.strongCount() == 0);

    // 7. deinit drops cleanly
    p1.deinit();
    p2.deinit();
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // Test all 3 pointer kinds: RcK, ArcK, ArcTK
    KindTest<RcK>.run(alloc);
    KindTest<ArcK>.run(alloc);
    KindTest<ArcTK>.run(alloc);

    // Kind metadata checks
    assertTrue(RcK.kindTag() == PointerKindTag.Rc);
    assertTrue(!RcK.IS_THREAD_SAFE);
    assertTrue(ArcK.IS_THREAD_SAFE && ArcK.SUPPORTS_WEAK);
    assertTrue(ArcTK.IS_THREAD_SAFE && !ArcTK.SUPPORTS_WEAK);

    // Cross-kind eqAny / ptrEqAny
    let a = try SharedPointer<i32, RcK>.new(alloc, 77);
    defer a.deinit();
    let b = try SharedPointer<i32, ArcK>.new(alloc, 77);
    defer b.deinit();
    let c = try SharedPointer<i32, ArcTK>.new(alloc, 77);
    defer c.deinit();
    const eq_ab = CrossKind<i32, RcK, ArcK>.eq(a, b);
    const eq_bc = CrossKind<i32, ArcK, ArcTK>.eq(b, c);
    const peq_ab = CrossKind<i32, RcK, ArcK>.ptrEq(a, b);
    assertTrue(eq_ab);
    assertTrue(eq_bc);
    assertTrue(!peq_ab);

    // fromBox & default
    let boxed = try alloc.create(i32);
    boxed.* = 555;
    let from_b = try SharedPointer<i32, ArcK>.fromBox(alloc, boxed);
    defer from_b.deinit();
    assertTrue(from_b.deref() == 555);

    let def_p = try SharedPointer<i32, RcK>.default(alloc);
    defer def_p.deinit();
    assertTrue(def_p.deref() == 0);

    // ErasedPtr formatting
    let hex_buf: [32]u8 = undefined;
    const hex = def_p.formatPointer(hex_buf[0..]);
    assertTrue(std.mem.startsWith(u8, hex, "0x"));
}
