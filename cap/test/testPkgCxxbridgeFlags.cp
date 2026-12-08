import * as flags from "../../packages/cxxbridge-flags/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    if (!std.mem.eql(u8, flags.STD, "c++11")) return error.DefaultMismatch;
    if (!std.mem.eql(u8, flags.selectStd(false, false, false), "c++11")) return error.Cpp11Mismatch;
    if (!std.mem.eql(u8, flags.selectStd(true, false, false), "c++14")) return error.Cpp14Mismatch;
    if (!std.mem.eql(u8, flags.selectStd(true, true, false), "c++17")) return error.Cpp17Mismatch;
    if (!std.mem.eql(u8, flags.selectStd(true, true, true), "c++20")) return error.Cpp20Mismatch;
    print("testPkgCxxbridgeFlags: ALL PASSED\n");
}
