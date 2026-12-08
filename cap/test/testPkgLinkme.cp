import * as linkme from "../../packages/linkme/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

fn isEven(unused: u8, v: i32): bool {
    * = unused;
    return @mod(v, 2) == 0;
}

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. DistributedSlice
    let slice = linkme.DistributedSlice(i32).init(alloc, "BENCHMARKS");
    defer slice.deinit();
    try slice.register(10);
    try slice.register(15);
    try slice.register(20);
    if (slice.len() != 3 or slice.first().? != 10 or slice.last().? != 20) return error.SliceBasicFailed;

    const evens = try slice.filterAlloc(alloc, @as(u8, 0), &isEven);
    defer alloc.free(evens);
    if (evens.len != 2 or evens[0] != 10 or evens[1] != 20) return error.FilterFailed;

    const sec_name = try slice.sectionName(alloc);
    defer alloc.free(sec_name);
    if (!std.mem.eql(u8, sec_name, "linkme_BENCHMARKS")) return error.SectionNameMismatch;

    // 2. StaticDistributedSlice
    let st = linkme.StaticDistributedSlice(u32, 4).init("HANDLERS");
    try st.register(1);
    try st.register(2);
    if (st.len() != 2 or st.capacity() != 4) return error.StaticSliceFailed;

    // 3. SectionRegistry
    let reg = linkme.SectionRegistry.init(alloc);
    defer reg.deinit();
    try reg.registerSection("BENCHMARKS", @sizeOf(i32), @alignOf(i32), 3);
    try reg.updateCount("BENCHMARKS", 5);
    if (reg.totalElements() != 5) return error.RegistryCountFailed;
    if (!linkme.isValidSectionName("MY_SLICE_1") or linkme.isValidSectionName("bad-name")) return error.NameValidationFailed;

    print("testPkgLinkme: ALL PASSED\n");
}
