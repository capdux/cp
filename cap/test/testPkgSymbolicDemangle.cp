// Comprehensive tests for packages/symbolic-demangle (crates.io/symbolic-demangle@13.9.0)
const std = @import("std");
import {
    Language,
    Name,
    NameMangling,
    DemangleOptions,
    BoundedString,
    DemangleResult,
    isMaybeObjc,
    isMaybeCpp,
    isMaybeMsvc,
    isMaybeMd5,
    isMaybeSwift,
    isMaybeRust,
    stripHashSuffix,
    detectLanguage,
    demangleName,
    tryDemangleName,
    demangle,
} from "../../packages/symbolic-demangle/src/index.cp";

fn assertEqStr(actual: []const u8, expected: []const u8): !void {
    if (!std.mem.eql(u8, actual, expected)) {
        std.debug.print("ASSERT FAILED: actual='{s}' expected='{s}'\n", .{ actual, expected });
        return error.TestAssertionFailed;
    }
}

fn assertTrue(cond: bool): !void {
    if (!cond) {
        return error.TestAssertionFailed;
    }
}

fn testDetectionAndHelpers(): !void {
    try assertTrue(isMaybeObjc("-[NSObject init]"));
    try assertTrue(isMaybeObjc("+[NSString stringWithUTF8String:]"));
    try assertTrue(!isMaybeObjc("plain"));

    try assertTrue(isMaybeCpp("_ZN3foo3barEv"));
    try assertTrue(isMaybeCpp("__ZN3foo3barEv"));
    try assertTrue(isMaybeMsvc("?bar@foo@@YAXXZ"));
    try assertTrue(isMaybeMd5("??@8ba8d245c9eca390356129098dbe9f73@"));
    try assertTrue(!isMaybeMd5("??@short@"));
    try assertTrue(isMaybeSwift("$s8mangling12GenericUnionO3Foo"));
    try assertTrue(isMaybeRust("__ZN3std2io4Read11read_to_end17hb85a0f6802e14499E"));

    try assertEqStr(stripHashSuffix("hello$0123456789abcdef0123456789abcdef"), "hello");
    try assertEqStr(
        stripHashSuffix("hello_0123456789abcdef0123456789abcdef"),
        "hello_0123456789abcdef0123456789abcdef",
    );
    try assertEqStr(
        stripHashSuffix("hello$0123456789abcdef0123456789abcdxx"),
        "hello$0123456789abcdef0123456789abcdxx",
    );
}

fn testDemangling(alloc: std.mem.Allocator): !void {
    // Rust legacy
    const rust_sym = Name.fromStr("__ZN3std2io4Read11read_to_end17hb85a0f6802e14499E");
    try assertTrue(detectLanguage(rust_sym) == Language.rust);
    let r1 = tryDemangleName(alloc, rust_sym, DemangleOptions.complete());
    defer r1.deinit(alloc);
    try assertEqStr(r1.asStr(), "std::io::Read::read_to_end");

    // Itanium C++ name_only vs complete
    const cpp_sym = Name.fromStr("_ZN3foo3barEv");
    try assertTrue(detectLanguage(cpp_sym) == Language.cxx);
    let c1 = tryDemangleName(alloc, cpp_sym, DemangleOptions.nameOnly());
    defer c1.deinit(alloc);
    try assertEqStr(c1.asStr(), "foo::bar");

    let c2 = demangle(alloc, "_ZN3foo3barEv");
    defer c2.deinit(alloc);
    try assertEqStr(c2.asStr(), "foo::bar()");

    let c3 = demangle(alloc, "_ZN3foo3barEiPKc");
    defer c3.deinit(alloc);
    try assertEqStr(c3.asStr(), "foo::bar(int, char const*)");

    // MD5 mangled name returns itself
    const md5_mangled = "??@8ba8d245c9eca390356129098dbe9f73@";
    if (d := demangleName(alloc, Name.fromStr(md5_mangled), DemangleOptions.nameOnly())) {
        defer alloc.free(d);
        try assertEqStr(d, md5_mangled);
    } else {
        return error.TestAssertionFailed;
    }

    // MSVC
    let m1 = tryDemangleName(alloc, Name.fromStr("?bar@foo@@YAXXZ"), DemangleOptions.nameOnly());
    defer m1.deinit(alloc);
    try assertEqStr(m1.asStr(), "foo::bar");

    // Swift
    let s1 = tryDemangleName(alloc, Name.fromStr("$s8mangling12GenericUnionO3Foo"), DemangleOptions.nameOnly());
    defer s1.deinit(alloc);
    try assertEqStr(s1.asStr(), "mangling.GenericUnion.Foo");

    // ObjC
    let o1 = tryDemangleName(alloc, Name.fromStr("-[NSObject init]"), DemangleOptions.complete());
    defer o1.deinit(alloc);
    try assertEqStr(o1.asStr(), "-[NSObject init]");

    // Unknown fallback borrows original
    let unk1 = demangle(alloc, "unknown_symbol");
    defer unk1.deinit(alloc);
    try assertTrue(!unk1.isOwned());
    try assertEqStr(unk1.asStr(), "unknown_symbol");
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    try testDetectionAndHelpers();
    try testDemangling(alloc);
    std.debug.print("testPkgSymbolicDemangle: ALL PASSED\n", .{});
}
