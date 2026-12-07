// Tests for field-offset (crates.io/field-offset@0.3.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    AllowPin,
    NotPinned,
    Pin,
    FieldOffset,
    UnpinnedOffset,
    PinnedOffset,
    offsetOf,
    offsetOfPinned,
    offsetOfNested,
    offsetOfNestedPinned,
    validateFieldBounds,
    isPinAllowed,
} from "field-offset";

const Foo = struct {
    a: u32,
    b: f64,
    c: bool,
};

const Bar = struct {
    x: u32,
    y: Foo,
};

const Pair = struct {
    first: i32,
    second: f64,
};

fn fooPtrToB(ptr: *const Foo): *const f64 {
    return &ptr.b;
}

test("field-offset: simple apply and applyMut", () => {
    const foo_b = offsetOf(Foo, "b");
    let x = Foo { a: 1, b: 2.0, c: false };

    let b_ptr = foo_b.applyMut(&x);
    b_ptr.* = 42.0;
    expect(x.b == 42.0).toBe(true);

    const b_const = foo_b.apply(&x);
    expect(b_const.* == 42.0).toBe(true);
    expect(foo_b.getByteOffset() == @offsetOf(Foo, "b")).toBe(true);
});

test("field-offset: unapply and unapplyMut reverse projection", () => {
    const foo_b = offsetOf(Foo, "b");
    let x = Foo { a: 7, b: 3.5, c: true };

    const b_const = foo_b.apply(&x);
    const x_back = foo_b.unapply(b_const);
    expect(x_back.a == 7).toBe(true);
    expect(x_back.c).toBe(true);

    let b_mut = foo_b.applyMut(&x);
    let x_mut_back = foo_b.unapplyMut(b_mut);
    x_mut_back.a = 99;
    expect(x.a == 99).toBe(true);
});

test("field-offset: chaining via add and offsetOfNested", () => {
    const bar_y = offsetOf(Bar, "y");
    const foo_b = offsetOf(Foo, "b");
    const bar_y_b = bar_y.add(f64, NotPinned, foo_b);
    const nested = offsetOfNested(Bar, "y", "b");

    expect(bar_y_b.eql(nested)).toBe(true);
    expect(bar_y_b.getByteOffset() == @offsetOf(Bar, "y") + @offsetOf(Foo, "b")).toBe(true);

    let bar = Bar {
        x: 10,
        y: Foo { a: 1, b: 2.5, c: false },
    };

    let b_ptr = bar_y_b.applyMut(&bar);
    b_ptr.* = 123.5;
    expect(bar.y.b == 123.5).toBe(true);
    expect(nested.apply(&bar).* == 123.5).toBe(true);
});

test("field-offset: pinned projection and flag composition", () => {
    expect(isPinAllowed(AllowPin)).toBe(true);
    expect(isPinAllowed(NotPinned)).toBe(false);

    const bar_y_pin = offsetOfPinned(Bar, "y");
    const foo_b_pin = offsetOfPinned(Foo, "b");
    const composed_pin = bar_y_pin.add(f64, AllowPin, foo_b_pin);
    const nested_pin = offsetOfNestedPinned(Bar, "y", "b");
    expect(composed_pin.eql(nested_pin)).toBe(true);

    let bar = Bar {
        x: 5,
        y: Foo { a: 2, b: 8.0, c: true },
    };

    const pinned_mut = Pin(*Bar).newUnchecked(&bar);
    const b_pinned_mut = composed_pin.applyPinMut(pinned_mut);
    let raw_b = b_pinned_mut.intoInnerUnchecked();
    raw_b.* = 64.0;
    expect(bar.y.b == 64.0).toBe(true);

    const pinned_const = Pin(*const Bar).newUnchecked(&bar);
    const b_pinned = composed_pin.applyPin(pinned_const);
    expect(b_pinned.getRef().* == 64.0).toBe(true);

    // Downgrade and upgrade
    const unpinned = composed_pin.asUnpinnedProjection();
    expect(unpinned.getByteOffset() == composed_pin.getByteOffset()).toBe(true);
    const repinned = unpinned.asPinnedProjection();
    expect(repinned.getByteOffset() == composed_pin.getByteOffset()).toBe(true);

    // Mixed pin + unpinned produces NotPinned
    const mixed = bar_y_pin.add(f64, NotPinned, offsetOf(Foo, "b"));
    expect(@TypeOf(mixed) == UnpinnedOffset(Bar, f64)).toBe(true);
    expect(@TypeOf(composed_pin) == PinnedOffset(Bar, f64)).toBe(true);
});

test("field-offset: fromPointerFn, tryNewFromOffset, formatDebug", () => {
    const via_fn = FieldOffset(Foo, f64, NotPinned).fromPointerFn(fooPtrToB);
    expect(via_fn.getByteOffset() == @offsetOf(Foo, "b")).toBe(true);

    const pair_second = FieldOffset(Pair, f64, NotPinned).ofField("second");
    expect(pair_second.getByteOffset() == @offsetOf(Pair, "second")).toBe(true);

    expect(validateFieldBounds(Foo, f64, @offsetOf(Foo, "b"))).toBe(true);
    expect(validateFieldBounds(Foo, f64, 1024)).toBe(false);
    const bad = FieldOffset(Foo, f64, NotPinned).tryNewFromOffset(1024);
    expect(bad == null).toBe(true);

    let buf: [64]u8 = undefined;
    const text = try via_fn.formatDebug(&buf);
    expect(std.mem.startsWith(u8, text, "FieldOffset(0x")).toBe(true);
});
