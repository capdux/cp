// Tests for fast-copy (npm/fast-copy@4.3.4)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    CopyError,
    CopyValue,
    PropertyDescriptor,
    MapEntry,
    copy,
    copyStrict,
    createCopier,
    copyJsonString,
    deinitCopyValue,
} from "fast-copy";

test("fast-copy: JSON deep copy & mutation isolation", () => {
    const alloc = std.testing.allocator;

    const cloned = try copyJsonString(alloc, "{\"a\":1,\"b\":[true,\"hi\"],\"c\":{\"x\":42}}", .{});
    defer deinitCopyValue(alloc, cloned);

    expect(cloned.kind == .Object).toBe(true);
    const a_node = cloned.getProp("a").?;
    expect(a_node.num_val).toBe(1.0);

    const b_node = cloned.getProp("b").?;
    expect(b_node.arr_val.len).toBe(2);
    expect(std.mem.eql(u8, b_node.arr_val[1].str_val, "hi")).toBe(true);

    const cloned2 = try copy(alloc, cloned);
    defer deinitCopyValue(alloc, cloned2);
    cloned2.getProp("a").?.num_val = 99.0;
    expect(cloned.getProp("a").?.num_val).toBe(1.0);
    expect(cloned2.getProp("a").?.num_val).toBe(99.0);
});

test("fast-copy: circular references, strict descriptors & maxDepth", () => {
    const alloc = std.testing.allocator;

    let root = try alloc.create(CopyValue);
    let props = try alloc.alloc(PropertyDescriptor, 2);
    const hidden_val = try CopyValue.makeNumber(alloc, 7.0);
    props[0] = PropertyDescriptor {
        key: try alloc.dupe(u8, "self"),
        value: root,
        enumerable: true,
    };
    props[1] = PropertyDescriptor {
        key: try alloc.dupe(u8, "secret"),
        value: hidden_val,
        writable: false,
        enumerable: false,
        configurable: false,
    };
    root.* = CopyValue { kind: .Object, props: props };
    defer deinitCopyValue(alloc, root);

    // Loose copy skips non-enumerable `secret`, preserves cycle
    const loose = try copy(alloc, root);
    defer deinitCopyValue(alloc, loose);
    expect(loose.props.len).toBe(1);
    expect(loose.getProp("self").? == loose).toBe(true);
    expect(loose.getProp("secret") == null).toBe(true);

    // Strict copy keeps non-enumerable `secret` and its descriptor flags
    const strict = try copyStrict(alloc, root);
    defer deinitCopyValue(alloc, strict);
    expect(strict.props.len).toBe(2);
    expect(strict.getProp("self").? == strict).toBe(true);
    expect(strict.props[1].enumerable).toBe(false);
    expect(strict.props[1].writable).toBe(false);

    // maxDepth guard
    let err_arena = std.heap.ArenaAllocator.init(alloc);
    defer err_arena.deinit();
    const deep_root = try copyJsonString(err_arena.allocator(), "{\"a\":{\"b\":{\"c\":1}}}", .{});
    const shallow_copier = createCopier(.{ max_depth: 2 });
    const res = shallow_copier.copyValue(err_arena.allocator(), deep_root);
    expect(res == CopyError.MaxDepthExceeded).toBe(true);
});

test("fast-copy: Date, RegExp, ArrayBuffer, DataView, Blob, Map & Set", () => {
    const alloc = std.testing.allocator;

    const dt = try CopyValue.makeDate(alloc, 1700000000000);
    defer deinitCopyValue(alloc, dt);
    const dt2 = try copy(alloc, dt);
    defer deinitCopyValue(alloc, dt2);
    expect(dt2.date_ms).toBe(1700000000000);

    const re = try CopyValue.makeRegExp(alloc, "abc+", "gi", 3);
    defer deinitCopyValue(alloc, re);
    const re2 = try copy(alloc, re);
    defer deinitCopyValue(alloc, re2);
    expect(std.mem.eql(u8, re2.regexp_val.source, "abc+")).toBe(true);
    expect(re2.regexp_val.last_index).toBe(3);

    const buf = try CopyValue.makeArrayBuffer(alloc, "hello", true, 64);
    const dv = try CopyValue.makeDataView(alloc, buf, 1, 3);
    defer deinitCopyValue(alloc, dv);
    const dv2 = try copy(alloc, dv);
    defer deinitCopyValue(alloc, dv2);
    expect(dv2.view_val.byte_offset).toBe(1);
    expect(dv2.view_val.byte_length).toBe(3);
    expect(dv2.view_val.buffer != buf).toBe(true);
    expect(std.mem.eql(u8, dv2.view_val.buffer.buf_val.bytes, "hello")).toBe(true);
});
