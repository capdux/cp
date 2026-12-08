import * as as_slice from "../../packages/as-slice/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    if (!as_slice.isSliceable([]const u8)) return error.SliceableCheckFailed;
    if (!as_slice.isSliceable(*const [4]u8)) return error.ArrayPtrCheckFailed;
    if (as_slice.isMutSliceable([]const u8)) return error.ConstNotMut;
    if (!as_slice.isMutSliceable([]u8)) return error.MutSliceCheckFailed;
    if (!as_slice.isMutSliceable(*[4]u8)) return error.MutArrayPtrCheckFailed;

    let buf: [4]u8 = .{ @as(u8, 1), @as(u8, 2), @as(u8, 3), @as(u8, 4) };
    const s1 = as_slice.asSlice(&buf);
    if (s1.len != 4 or s1[0] != 1 or s1[3] != 4) return error.AsSliceArrayFailed;

    let m1 = as_slice.asMutSlice(&buf);
    m1[1] = 42;
    if (buf[1] != 42) return error.AsMutSliceFailed;

    const ro: []const u8 = "hello";
    const s2 = as_slice.asSlice(ro);
    if (!std.mem.eql(u8, s2, "hello")) return error.AsSliceStrFailed;

    print("testPkgAsSlice: ALL PASSED\n");
}
