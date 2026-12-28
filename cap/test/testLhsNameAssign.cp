// Regression test for task-bun-20261229-lhs-name-assign:
// `.name` / `.value` in lvalue contexts (assignment LHS, compound assignment LHS,
// nested field/index LHS, address-of `&dst.name` / `*dst.name`) must emit plain
// field projection instead of the non-lvalue `@tagName`/`@intFromEnum` `if`-expression,
// while RHS and index subexpressions still preserve enum `.name` / `.value` lowering.
const std = @import("std");
import { test, expect_eq } from "cap:test";

enum Color {
    Red,
    Blue,
    Green,
}

struct Blob {
    name: []const u8,
    value: i32,
}

struct Wrapper {
    blob: Blob,
}

fn copyNamePtr(dst: *Blob, src: *const Blob) {
    dst.name = src.name;
    dst.value = src.value;
}

fn copyNameAny(dst: anytype, src: anytype) {
    dst.name = src.name;
}

fn copyNameAndValueAny(dst: anytype, src: anytype) {
    dst.name = src.name;
    dst.value = src.value;
    dst.value += 5;
}

fn setNameViaPtrAny(dst: anytype, next_name: []const u8) {
    let name_ptr = *dst.name;
    name_ptr.* = next_name;
}

fn readNameAddrAny(dst: anytype): []const u8 {
    const p = &dst.name;
    return p.*;
}

fn setIndexedWithEnumIdx(items: []Blob, idx: anytype, label: []const u8) {
    items[idx.value].name = label;
}

fn main()! {
    test("lhs .name/.value assignment & address-of", () => {
        // 1. Pointer to struct + value struct assignment
        let src = Blob { name: "alpha", value: 10 };
        let dst = Blob { name: "init", value: 0 };
        copyNamePtr(*dst, &src);
        expect_eq(std.mem.eql(u8, dst.name, "alpha"), true);
        expect_eq(dst.value, 10);

        dst.name = "direct";
        dst.value = 20;
        dst.value += 7;
        expect_eq(std.mem.eql(u8, dst.name, "direct"), true);
        expect_eq(dst.value, 27);

        // 2. Nested struct field `wrapper.blob.name = ...`
        let wrapper = Wrapper { blob: Blob { name: "old", value: 1 } };
        wrapper.blob.name = "nested";
        wrapper.blob.value = 42;
        expect_eq(std.mem.eql(u8, wrapper.blob.name, "nested"), true);
        expect_eq(wrapper.blob.value, 42);

        // 3. Array element `items[0].name = ...` & enum index `items[c.value].name = ...`
        let items: [3]Blob = [
            Blob { name: "i0", value: 0 },
            Blob { name: "i1", value: 1 },
            Blob { name: "i2", value: 2 },
        ];
        items[0].name = "first";
        expect_eq(std.mem.eql(u8, items[0].name, "first"), true);
        setIndexedWithEnumIdx(items[0..3], Color.Blue, "second");
        expect_eq(std.mem.eql(u8, items[1].name, "second"), true);

        // 4. Generic `anytype` LHS `.name` / `.value` + compound assignment
        let any_dst = Blob { name: "before", value: 1 };
        const any_src = Blob { name: "after", value: 30 };
        copyNameAndValueAny(*any_dst, &any_src);
        expect_eq(std.mem.eql(u8, any_dst.name, "after"), true);
        expect_eq(any_dst.value, 35);

        // 5. Address-of `&dst.name` and mutable address-of `*dst.name`
        const direct_ptr = &any_dst.name;
        expect_eq(std.mem.eql(u8, direct_ptr.*, "after"), true);
        expect_eq(std.mem.eql(u8, readNameAddrAny(&any_dst), "after"), true);
        setNameViaPtrAny(*any_dst, "mutated_via_ptr");
        expect_eq(std.mem.eql(u8, any_dst.name, "mutated_via_ptr"), true);

        // 6. Enum `.name` on RHS STILL lowers to `@tagName` (both typed and `anytype`)
        const color = Color.Green;
        dst.name = color.name;
        expect_eq(std.mem.eql(u8, dst.name, "Green"), true);
        copyNameAny(*dst, Color.Red);
        expect_eq(std.mem.eql(u8, dst.name, "Red"), true);
    });
}
