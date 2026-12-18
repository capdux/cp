import { test, expect_eq } from "cap:test";
import { JSON, JsonValue, JsonTag, json } from "cap:json";
const std = @import("std");

fn test_primitive_json(): !void {
    const allocator = std.heap.page_allocator;

    const v_null = try JSON.parse(allocator, "null");
    expect_eq(v_null.isNull(), true);

    const v_bool1 = try JSON.parse(allocator, "true");
    expect_eq(v_bool1.asBool(), true);

    const v_bool2 = try JSON.parse(allocator, "false");
    expect_eq(v_bool2.asBool(), false);

    const v_num = try JSON.parse(allocator, "123.45");
    expect_eq(v_num.tag == JsonTag.Number, true);
    if (n := v_num.asNumber()) {
        expect_eq(n > 123.0 and n < 124.0, true);
    }
}

fn test_zero_copy_string_borrow(): !void {
    const allocator = std.heap.page_allocator;
    const raw_input = "  \"hello_zero_copy_world\"  ";
    const v_str = try JSON.parse(allocator, raw_input);

    expect_eq(v_str.tag == JsonTag.String, true);
    if (s := v_str.asString()) {
        expect_eq(s.len, 21);
        // Verify that the slice points directly into raw_input (zero-copy borrow!)
        const input_ptr = unsafe { @intFromPtr(raw_input.ptr) };
        const slice_ptr = unsafe { @intFromPtr(s.ptr) };
        expect_eq(slice_ptr >= input_ptr, true);
        expect_eq(slice_ptr < input_ptr + raw_input.len, true);
    }
}

fn test_complex_object_and_array(): !void {
    const allocator = std.heap.page_allocator;
    const json_str = "{\"name\": \"agent\", \"active\": true, \"scores\": [10, 20, 30]}";
    const root = try JSON.parse(allocator, json_str);

    expect_eq(root.tag == JsonTag.Object, true);
    expect_eq(root.len(), 3);

    const name_val = root.get("name");
    expect_eq(name_val != null, true);
    if (nv := name_val) {
        expect_eq(nv.tag == JsonTag.String, true);
        if (s := nv.asString()) {
            expect_eq(std.mem.eql(u8, s, "agent"), true);
        }
    }

    const active_val = root.get("active");
    expect_eq(active_val != null, true);
    if (av := active_val) {
        expect_eq(av.asBool(), true);
    }

    const scores_val = root.get("scores");
    expect_eq(scores_val != null, true);
    if (sv := scores_val) {
        expect_eq(sv.tag == JsonTag.Array, true);
        expect_eq(sv.len(), 3);
        const item0 = sv.getIndex(0);
        expect_eq(item0 != null, true);
    }
}

fn main() {
    test("Primitive JSON tokens null, bool, number", () => {
        try test_primitive_json();
    });

    test("Zero-copy string slice borrows directly from source buffer", () => {
        try test_zero_copy_string_borrow();
    });

    test("Complex nested JSON object and array parsing with lookup", () => {
        try test_complex_object_and_array();
    });
}
