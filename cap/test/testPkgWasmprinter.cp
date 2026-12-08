// cap/test/testPkgWasmprinter.cp — Tests for wasmprinter package
import {
    printBytes,
    printBytesWithConfig,
    Config,
    summarizeWasm,
    WasmBinaryKind,
    PrintStyle,
    PrintBuffer,
    ProducersSection,
    TargetFeaturesSection,
    printKnownCustomSection,
    simdFullOpcodeName,
    coreNumericOpcodeName,
    coreSectionName,
    SEC_CODE,
} from "wasmprinter";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

fn contains(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Minimal empty core module
    {
        const empty_mod: [8]u8 = [0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00];
        const wat = try printBytes(alloc, empty_mod[0..]);
        defer alloc.free(wat);
        assertTrue(contains(wat, "(module)"));

        let sum = try summarizeWasm(alloc, empty_mod[0..]);
        defer sum.deinit();
        assertTrue(sum.kind == WasmBinaryKind.CoreModule);
        assertTrue(sum.sectionCount() == 0);
    }

    // 2. Complete Core Module with Type, Import, Function, Memory, Global, Export, Code (add + control flow), Data, and Custom "name" section
    {
        const add_mod: [85]u8 = [
            // Header
            0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00,
            // Type section (id=1, size=7): 1 func type (i32, i32) -> (i32)
            0x01, 0x07, 0x01, 0x60, 0x02, 0x7f, 0x7f, 0x01, 0x7f,
            // Function section (id=3, size=2): 1 func of type 0
            0x03, 0x02, 0x01, 0x00,
            // Memory section (id=5, size=3): 1 memory (min=1)
            0x05, 0x03, 0x01, 0x00, 0x01,
            // Global section (id=6, size=6): 1 mut i32 = i32.const 42
            0x06, 0x06, 0x01, 0x7f, 0x01, 0x41, 0x2a, 0x0b,
            // Export section (id=7, size=7): export "add" (func 0)
            0x07, 0x07, 0x01, 0x03, 'a', 'd', 'd', 0x00, 0x00,
            // Code section (id=10, size=9): 1 body: local.get 0, local.get 1, i32.add, end
            0x0a, 0x09, 0x01, 0x07, 0x00, 0x20, 0x00, 0x20, 0x01, 0x6a, 0x0b,
            // Data section (id=11, size=11): active mem 0, offset 0, "hello"
            0x0b, 0x0b, 0x01, 0x00, 0x41, 0x00, 0x0b, 0x05, 'h', 'e', 'l', 'l', 'o',
            // Custom "name" section (id=0, size=16): func 0 -> "add_fn"
            0x00, 0x10, 0x04, 'n', 'a', 'm', 'e',
            0x01, 0x09, 0x01, 0x00, 0x06, 'a', 'd', 'd', '_', 'f', 'n',
        ];

        // Default WAT printing (with custom name section resolution!)
        const wat = try printBytes(alloc, add_mod[0..]);
        defer alloc.free(wat);
        assertTrue(contains(wat, "(module"));
        assertTrue(contains(wat, "(type (;0;) (func (param i32 i32) (result i32)))"));
        assertTrue(contains(wat, "(memory (;0;) 1)"));
        assertTrue(contains(wat, "(global (;0;) (mut i32) (i32.const 42))"));
        assertTrue(contains(wat, "(export \"add\" (func $add_fn))"));
        assertTrue(contains(wat, "(func $add_fn (type 0) (param i32 i32) (result i32)"));
        assertTrue(contains(wat, "local.get 0"));
        assertTrue(contains(wat, "local.get 1"));
        assertTrue(contains(wat, "i32.add"));
        assertTrue(contains(wat, "(data (;0;) (i32.const 0) \"hello\")"));

        // Folded S-expression printing
        let cfg_fold = Config.default();
        * = cfg_fold.foldInstructions(true);
        const folded_wat = try printBytesWithConfig(alloc, add_mod[0..], cfg_fold);
        defer alloc.free(folded_wat);
        assertTrue(contains(folded_wat, "(i32.add (local.get 0) (local.get 1))"));

        // Skeleton + byte offset + ANSI color config
        let cfg_skel = Config.default();
        * = cfg_skel.printSkeleton(true);
        * = cfg_skel.color(true);
        const skel_wat = try printBytesWithConfig(alloc, add_mod[0..], cfg_skel);
        defer alloc.free(skel_wat);
        assertTrue(contains(skel_wat, "...)"));
        assertTrue(contains(skel_wat, "\x1b["));

        // Structural summary
        let sum = try summarizeWasm(alloc, add_mod[0..]);
        defer sum.deinit();
        assertTrue(sum.type_count == 1 and sum.function_count == 1 and sum.memory_count == 1);
        assertTrue(sum.global_count == 1 and sum.export_count == 1 and sum.data_count == 1);
        assertTrue(sum.has_name_section);
        assertTrue(std.mem.eql(u8, coreSectionName(SEC_CODE), "code"));
    }

    // 3. Component Model binary printing (header + embedded core module)
    {
        const comp_bin: [18]u8 = [
            // Component header: magic + version=0x000d + layer=0x0001
            0x00, 0x61, 0x73, 0x6d, 0x0d, 0x00, 0x01, 0x00,
            // Section 1 (core module), size 8: empty core module
            0x01, 0x08,
            0x00, 0x61, 0x73, 0x6d, 0x01, 0x00, 0x00, 0x00,
        ];
        const comp_wat = try printBytes(alloc, comp_bin[0..]);
        defer alloc.free(comp_wat);
        assertTrue(contains(comp_wat, "(component"));
        assertTrue(contains(comp_wat, "(core module (;0;)"));
        assertTrue(contains(comp_wat, "(module)"));

        let csum = try summarizeWasm(alloc, comp_bin[0..]);
        defer csum.deinit();
        assertTrue(csum.kind == WasmBinaryKind.Component and csum.sectionCount() == 1);
    }

    // 4. Custom section parsers (`target_features` + `producers`) & SIMD/Core opcode tables
    {
        const tf_payload: [11]u8 = [0x01, '+', 0x08, 's', 'i', 'm', 'd', '1', '2', '8', 'x'];
        let pb = PrintBuffer.init(alloc);
        defer pb.deinit();
        try printKnownCustomSection(alloc, "target_features", tf_payload[0..], &pb);
        assertTrue(contains(pb.asSlice(), "(@target_features +\"simd128x\")"));

        assertTrue(std.mem.eql(u8, simdFullOpcodeName(0xae).?, "i32x4.add"));
        assertTrue(std.mem.eql(u8, simdFullOpcodeName(0x105).?, "f32x4.relaxed_madd"));
        assertTrue(std.mem.eql(u8, coreNumericOpcodeName(0x6a).?, "i32.add"));
    }
}
