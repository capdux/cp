const std = @import("std");
import * as lcpp from "../../packages/link-cplusplus/src/index.cp";

pub fn main(): !void {
    if (lcpp.resolveSelection(true, false, false) != lcpp.CppStdlib.LibStdCpp) return error.BadStdCpp;
    if (lcpp.resolveSelection(false, true, false) != lcpp.CppStdlib.LibCpp) return error.BadLibCpp;
    if (lcpp.resolveSelection(true, true, false) != lcpp.CppStdlib.PlatformDefault) return error.BadBoth;
    if (lcpp.resolveSelection(true, false, true) != lcpp.CppStdlib.Nothing) return error.BadNothing;
    if (!lcpp.isConflictingRequest(true, true, false)) return error.BadConflict;

    if (flag := lcpp.CppStdlib.LibStdCpp.linkerFlag()) {
        if (!std.mem.eql(u8, flag, "-lstdc++")) return error.BadFlag1;
    } else return error.MissingFlag1;

    if (dir := lcpp.CppStdlib.LibCpp.cargoDirective()) {
        if (!std.mem.eql(u8, dir, "cargo:rustc-link-lib=c++")) return error.BadDir;
    } else return error.MissingDir;

    if (lcpp.CppStdlib.Nothing.linkLibName() != null) return error.ExpectedNull;
    if (lcpp.defaultForHost().len == 0) return error.EmptyDefault;
}
