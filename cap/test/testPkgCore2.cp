import * as core2 from "../../packages/core2/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    if (!std.mem.eql(u8, core2.VERSION, "0.0.0")) return error.VersionMismatch;
    if (!core2.io.isValidUtf8("hello")) return error.Utf8CheckFailed;
    if (core2.io.DEFAULT_BUF_SIZE == 0) return error.BufSizeZero;
    print("testPkgCore2: ALL PASSED\n");
}
