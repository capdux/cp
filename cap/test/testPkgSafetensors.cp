// cap/test/testPkgSafetensors.cp — Comprehensive tests for safetensors package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    Dtype,
    dtypeBitsize,
    dtypeSize,
    dtypeName,
    parseDtype,
    TensorView,
    NamedTensor,
    MetadataEntry,
    SafeTensors,
    serialize,
    TensorIndexer,
    SliceBound,
    sliceByteRanges,
} from "../../packages/safetensors/src/index.cp";

fn bytesEq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

test("safetensors: Dtype bitsize, size, name, parseDtype", () => {
    expect(dtypeBitsize(Dtype.F4)).toBe(4);
    expect(dtypeBitsize(Dtype.F6_E2M3)).toBe(6);
    expect(dtypeBitsize(Dtype.F6_E3M2)).toBe(6);
    expect(dtypeBitsize(Dtype.BOOL)).toBe(8);
    expect(dtypeBitsize(Dtype.F8_E4M3FNUZ)).toBe(8);
    expect(dtypeBitsize(Dtype.BF16)).toBe(16);
    expect(dtypeBitsize(Dtype.F32)).toBe(32);
    expect(dtypeBitsize(Dtype.C64)).toBe(64);
    expect(dtypeBitsize(Dtype.U64)).toBe(64);
    expect(dtypeSize(Dtype.F32)).toBe(4);
    expect(bytesEq(dtypeName(Dtype.BF16), "BF16")).toBe(true);
    expect(parseDtype("F8_E5M2FNUZ").? == Dtype.F8_E5M2FNUZ).toBe(true);
    expect(parseDtype("UNKNOWN") == null).toBe(true);
});

test("safetensors: serialize and zero-copy deserialize roundtrip", () => {
    const alloc = std.heap.page_allocator;

    const shape_a: [2]usize = [2, 2];
    const data_a: [16]u8 = [
        1, 0, 0, 0, 2, 0, 0, 0,
        3, 0, 0, 0, 4, 0, 0, 0,
    ];
    const view_a = try TensorView.new(Dtype.I32, &shape_a, &data_a);

    const shape_b: [1]usize = [4];
    const data_b: [4]u8 = [10, 20, 30, 40];
    const view_b = try TensorView.new(Dtype.U8, &shape_b, &data_b);

    const inputs: [2]NamedTensor = [
        NamedTensor { name: "small_u8", view: view_b },
        NamedTensor { name: "weights", view: view_a },
    ];
    const meta: [1]MetadataEntry = [
        MetadataEntry { key: "format", value: "pt" },
    ];

    const buf = try serialize(alloc, &inputs, &meta);
    defer alloc.free(buf);

    // Header must be 8-byte aligned
    const header_len: u64 = std.mem.readInt(u64, buf[0..8], .little);
    expect(header_len % 8).toBe(0);

    let st = try SafeTensors.deserialize(alloc, buf);
    defer st.deinit();

    expect(st.len()).toBe(2);
    expect(st.isEmpty()).toBe(false);
    expect(bytesEq(st.metadata.metadataGet("format").?, "pt")).toBe(true);

    // Descending dtype alignment: I32 ("weights") comes before U8 ("small_u8")
    const names = try st.names(alloc);
    defer alloc.free(names);
    expect(bytesEq(names[0], "weights")).toBe(true);
    expect(bytesEq(names[1], "small_u8")).toBe(true);

    const w = try st.tensor("weights");
    expect(w.dtype == Dtype.I32).toBe(true);
    expect(w.shape.len).toBe(2);
    expect(w.shape[0]).toBe(2);
    expect(w.shape[1]).toBe(2);
    expect(bytesEq(w.data, &data_a)).toBe(true);

    const u = try st.tensor("small_u8");
    expect(u.dtype == Dtype.U8).toBe(true);
    expect(bytesEq(u.data, &data_b)).toBe(true);
});

test("safetensors: lazy TensorView slicing (Select, Narrow, Strided)", () => {
    const alloc = std.heap.page_allocator;
    // 3x4 U8 tensor: rows [0,1,2,3], [4,5,6,7], [8,9,10,11]
    const shape: [2]usize = [3, 4];
    const data: [12]u8 = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11];
    const view = try TensorView.new(Dtype.U8, &shape, &data);

    // Select row 1 -> [4, 5, 6, 7], shape [4]
    const s1: [1]TensorIndexer = [TensorIndexer.select(1)];
    let it1 = try view.slicedData(alloc, &s1);
    defer it1.deinit();
    expect(it1.newshape().len).toBe(1);
    expect(it1.newshape()[0]).toBe(4);
    const out1 = try it1.collectBytes(alloc);
    defer alloc.free(out1);
    const exp1: [4]u8 = [4, 5, 6, 7];
    expect(bytesEq(out1, &exp1)).toBe(true);

    // Narrow [0..3:2, 1..4:2] -> rows 0,2 cols 1,3 -> [1, 3, 9, 11], shape [2, 2]
    const s2: [2]TensorIndexer = [
        TensorIndexer.narrow(SliceBound.included(0), SliceBound.excluded(3), 2),
        TensorIndexer.narrow(SliceBound.included(1), SliceBound.excluded(4), 2),
    ];
    let it2 = try view.slicedData(alloc, &s2);
    defer it2.deinit();
    expect(it2.newshape().len).toBe(2);
    expect(it2.newshape()[0]).toBe(2);
    expect(it2.newshape()[1]).toBe(2);
    const out2 = try it2.collectBytes(alloc);
    defer alloc.free(out2);
    const exp2: [4]u8 = [1, 3, 9, 11];
    expect(bytesEq(out2, &exp2)).toBe(true);

    // Sub-byte F4 alignment check: [2] F4 = 1 byte (valid), [3] F4 = 12 bits (MisalignedSlice)
    const f4_ok_shape: [1]usize = [2];
    const f4_ok_data: [1]u8 = [0xAB];
    const f4_view = try TensorView.new(Dtype.F4, &f4_ok_shape, &f4_ok_data);
    expect(f4_view.dataLen()).toBe(1);

    const f4_bad_shape: [1]usize = [3];
    let misaligned: bool = false;
    * = TensorView.new(Dtype.F4, &f4_bad_shape, &f4_ok_data) catch {
        misaligned = true;
    };
    expect(misaligned).toBe(true);
});
