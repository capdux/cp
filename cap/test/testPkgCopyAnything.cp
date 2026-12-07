// Tests for copy-anything (npm/copy-anything@4.1.5)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    CopyKind,
    CopyValue,
    CopyOptions,
    ObjectProp,
    isPlainObject,
    copy,
    freeCopyValue,
} from "copy-anything";

test("copy-anything: deep clones nested objects, arrays, and skips __proto__", () => {
    const alloc = std.testing.allocator;
    let v_num = CopyValue { kind: CopyKind.int_val, int_v: 42 };
    let v_str = CopyValue { kind: CopyKind.string_val, str_v: "hello" };
    let v_proto = CopyValue { kind: CopyKind.bool_val, bool_v: true };
    let v_hidden = CopyValue { kind: CopyKind.int_val, int_v: 99 };
    let v_opaque = CopyValue { kind: CopyKind.opaque_val, opaque_ptr: 0xDEAD };

    let arr = CopyValue { kind: CopyKind.array_val };
    defer arr.items.deinit(alloc);
    try arr.items.append(alloc, &v_num);
    try arr.items.append(alloc, &v_str);

    let root = CopyValue { kind: CopyKind.object_val };
    defer root.props.deinit(alloc);
    try root.props.append(alloc, ObjectProp { key: "arr", value: &arr, enumerable: true });
    try root.props.append(alloc, ObjectProp { key: "__proto__", value: &v_proto, enumerable: true });
    try root.props.append(alloc, ObjectProp { key: "secret", value: &v_hidden, enumerable: false });
    try root.props.append(alloc, ObjectProp { key: "raw", value: &v_opaque, enumerable: true });

    expect(isPlainObject(&root)).toBe(true);
    expect(isPlainObject(&arr)).toBe(false);

    const cloned = try copy(alloc, &root, CopyOptions {});
    defer freeCopyValue(alloc, cloned);

    // __proto__ and non-enumerable 'secret' should be skipped
    expect(cloned.props.items.len).toBe(2);
    expect(std.mem.eql(u8, cloned.props.items[0].key, "arr")).toBe(true);
    expect(cloned.props.items[0].value != &arr).toBe(true);
    expect(cloned.props.items[0].value.items.items[0].int_v).toBe(42);
    // opaque_val is preserved by reference
    expect(cloned.props.items[1].value == &v_opaque).toBe(true);
});

test("copy-anything: props filter, nonenumerable option, and circular references", () => {
    const alloc = std.testing.allocator;
    let v_a = CopyValue { kind: CopyKind.int_val, int_v: 1 };
    let v_b = CopyValue { kind: CopyKind.int_val, int_v: 2 };
    let root = CopyValue { kind: CopyKind.object_val };
    defer root.props.deinit(alloc);
    try root.props.append(alloc, ObjectProp { key: "a", value: &v_a, enumerable: true });
    try root.props.append(alloc, ObjectProp { key: "b", value: &v_b, enumerable: false });
    try root.props.append(alloc, ObjectProp { key: "self", value: &root, enumerable: true });

    const keep: [2][]const u8 = .{ "b", "self" };
    const cloned = try copy(alloc, &root, CopyOptions { props: &keep, nonenumerable: true });
    defer freeCopyValue(alloc, cloned);

    expect(cloned.props.items.len).toBe(2);
    expect(std.mem.eql(u8, cloned.props.items[0].key, "b")).toBe(true);
    expect(cloned.props.items[0].enumerable).toBe(false);
    expect(cloned.props.items[0].value.int_v).toBe(2);
    // circular reference points to cloned root itself!
    expect(cloned.props.items[1].value == cloned).toBe(true);
});
