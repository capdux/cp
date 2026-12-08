import * as dlib from "../../packages/dlib/src/index.cp";
import { print } from "cap:io";

const std = @import("std");

pub fn main() !void {
    const alloc = std.heap.page_allocator;

    const fname = try dlib.libraryFilename(alloc, "z");
    defer alloc.free(fname);
    if (!std.mem.eql(u8, fname, "libz.so")) return error.LibNameMismatch;

    if (!dlib.isValidSymbolName("strlen") or dlib.isValidSymbolName("123bad")) return error.SymValidFailed;

    let self_lib = try dlib.DynLib.openSelf();
    defer self_lib.close();
    if (!self_lib.isOpen()) return error.NotOpen;

    // Missing symbol must return error
    const bad: (*anyopaque)? = self_lib.symbolRaw(alloc, "__definitely_nonexistent_cp_sym__") catch null;
    if (bad != null) return error.ExpectedMissingSymbol;

    // Nonexistent library must fail to open
    if (dlib.isLibraryAvailable(alloc, "lib_nonexistent_cp_xyz_999.so")) return error.UnexpectedLib;

    print("testPkgDlib: ALL PASSED\n");
}
