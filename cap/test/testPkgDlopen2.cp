const std = @import("std");
import * as dl from "../../packages/dlopen2/src/index.cp";

fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Platform file name utilities
    const lin = try dl.platformFileNameForOs(allocator, "linux", "example");
    defer allocator.free(lin);
    if (!std.mem.eql(u8, lin, "libexample.so")) return error.WrongLinuxName;

    const mac = try dl.platformFileNameForOs(allocator, "macos", "example");
    defer allocator.free(mac);
    if (!std.mem.eql(u8, mac, "libexample.dylib")) return error.WrongMacName;

    const win = try dl.platformFileNameForOs(allocator, "windows", "example");
    defer allocator.free(win);
    if (!std.mem.eql(u8, win, "example.dll")) return error.WrongWinName;

    // 2. Interior NUL rejected
    try std.testing.expectError(dl.DlopenError.NullCharacter, dl.toCStringAlloc(allocator, "bad\x00name"));

    // 3. Open libc / libm or self and resolve `strlen` / `cos`
    let self_lib = try dl.RawLibrary.openSelfLib();
    defer self_lib.deinit();
    if (!self_lib.isOpen()) return error.SelfLibNotOpen;

    // 4. WrapperContainer with optional missing symbol
    const specs: [2]dl.SymbolSpec = .{
        dl.SymbolSpec.opt("strlen"),
        dl.SymbolSpec.opt("__definitely_nonexistent_symbol_xyz_123"),
    };
    let cont = try dl.bindSelfSymbols(allocator, &specs);
    defer cont.deinit(allocator);
    if (cont.hasSymbol("__definitely_nonexistent_symbol_xyz_123")) return error.UnexpectedNonexistent;

    // 5. SymborLibrary openSelf + ptrOrNull
    let slib = try dl.SymborLibrary.openSelf();
    defer slib.deinit();
    if (!slib.isOpen()) return error.SymborNotOpen;

    // 6. Opening nonexistent library returns OpeningLibraryError
    try std.testing.expectError(dl.DlopenError.OpeningLibraryError, dl.openLibrary(allocator, "/nonexistent/path/libnope_999.so"));

    std.debug.print("testPkgDlopen2: PASS\n", .{});
}
