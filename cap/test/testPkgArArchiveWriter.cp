// Tests for ar-archive-writer (crates.io/ar_archive_writer@0.5.5)
const std = @import("std");
import {
    ArchiveKind,
    MachineTypes,
    ImportNameType,
    NewArchiveMember,
    COFFShortExport,
    ObjectReader,
    SymbolVisitorFn,
    DEFAULT_OBJECT_READER,
    alignTo,
    offsetToAlignment,
    getArm64ecMangledFunctionName,
    getArm64ecDemangledFunctionName,
    applyNameType,
    getNameType,
    writeArchiveToStream,
    writeImportLibrary,
    setSym64Threshold,
    resetSym64Threshold,
} from "ar-archive-writer";

fn mockGetSymbols(buf: []const u8, ctx: *anyopaque, visit: SymbolVisitorFn): !bool {
    if (std.mem.eql(u8, buf, "OBJ_A")) {
        try visit(ctx, "foo_sym");
        try visit(ctx, "bar_sym");
        return true;
    }
    if (std.mem.eql(u8, buf, "OBJ_B")) {
        try visit(ctx, "baz_sym");
        return true;
    }
    return false;
}

const MOCK_READER = ObjectReader {
    get_symbols: &mockGetSymbols,
    is_64_bit_object_file: DEFAULT_OBJECT_READER.is_64_bit_object_file,
    is_ec_object_file: DEFAULT_OBJECT_READER.is_ec_object_file,
    is_any_arm64_coff: DEFAULT_OBJECT_READER.is_any_arm64_coff,
    get_xcoff_member_alignment: DEFAULT_OBJECT_READER.get_xcoff_member_alignment,
};

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Alignment & ARM64EC mangling
    if (alignTo(13, 8) != 16) return error.AlignToFailed;
    if (offsetToAlignment(13, 8) != 3) return error.OffsetAlignFailed;

    const mangled = (try getArm64ecMangledFunctionName(alloc, "my_func")).?;
    defer alloc.free(mangled);
    if (!std.mem.eql(u8, mangled, "#my_func")) return error.MangleFailed;

    const demangled = (try getArm64ecDemangledFunctionName(alloc, "#my_func")).?;
    defer alloc.free(demangled);
    if (!std.mem.eql(u8, demangled, "my_func")) return error.DemangleFailed;

    if (!std.mem.eql(u8, applyNameType(.NameUndecorate, "_foo@8"), "foo")) return error.NameUndecorateFailed;
    if (getNameType("_bar", "_bar", .I386, false) != .NameNoprefix) return error.GetNameTypeFailed;

    // 2. GNU archive with short & long member names + symbol table
    const members: [2]NewArchiveMember = [
        NewArchiveMember.init("OBJ_A", &MOCK_READER, "short.o"),
        NewArchiveMember.init("OBJ_B", &MOCK_READER, "very_long_member_filename_exceeding_16_chars.o"),
    ];

    let gnu_out: std.ArrayList(u8) = .empty;
    defer gnu_out.deinit(alloc);
    try writeArchiveToStream(alloc, &gnu_out, &members, .Gnu, false, null);
    if (!std.mem.startsWith(u8, gnu_out.items, "!<arch>\n")) return error.GnuMagicFailed;
    if (std.mem.indexOf(u8, gnu_out.items, "foo_sym") == null) return error.GnuSymMissing;
    if (std.mem.indexOf(u8, gnu_out.items, "//") == null) return error.GnuStrtabMissing;
    if (std.mem.indexOf(u8, gnu_out.items, "OBJ_A") == null) return error.GnuPayloadAMissing;
    if (std.mem.indexOf(u8, gnu_out.items, "OBJ_B") == null) return error.GnuPayloadBMissing;

    // 3. GNU64 (SYM64) automatic switch via threshold
    setSym64Threshold(16);
    let gnu64_out: std.ArrayList(u8) = .empty;
    defer gnu64_out.deinit(alloc);
    try writeArchiveToStream(alloc, &gnu64_out, &members, .Gnu, false, null);
    resetSym64Threshold();
    if (std.mem.indexOf(u8, gnu64_out.items, "/SYM64/") == null) return error.Sym64SwitchFailed;

    // 4. BSD / Darwin archive with __.SYMDEF
    let darwin_out: std.ArrayList(u8) = .empty;
    defer darwin_out.deinit(alloc);
    try writeArchiveToStream(alloc, &darwin_out, &members, .Darwin, false, null);
    if (!std.mem.startsWith(u8, darwin_out.items, "!<arch>\n")) return error.DarwinMagicFailed;
    if (std.mem.indexOf(u8, darwin_out.items, "__.SYMDEF") == null) return error.DarwinSymdefMissing;

    // 5. Thin GNU archive
    let thin_out: std.ArrayList(u8) = .empty;
    defer thin_out.deinit(alloc);
    try writeArchiveToStream(alloc, &thin_out, &members, .Gnu, true, null);
    if (!std.mem.startsWith(u8, thin_out.items, "!<thin>\n")) return error.ThinMagicFailed;
    if (std.mem.indexOf(u8, thin_out.items, "OBJ_A") != null) return error.ThinShouldNotEmbedData;

    // 6. AIX Big Archive
    let aix_out: std.ArrayList(u8) = .empty;
    defer aix_out.deinit(alloc);
    try writeArchiveToStream(alloc, &aix_out, &members, .AixBig, false, null);
    if (!std.mem.startsWith(u8, aix_out.items, "<bigaf>\n")) return error.AixMagicFailed;
    if (std.mem.indexOf(u8, aix_out.items, "foo_sym") == null) return error.AixSymMissing;

    // 7. Windows COFF import library (.lib) generation for AMD64
    const exports: [3]COFFShortExport = [
        COFFShortExport.init("CreateFileW"),
        COFFShortExport { name: "GlobalCounter", data: true },
        COFFShortExport { name: "OrdinalOnly", ordinal: 42, noname: true },
    ];
    const empty_native: [0]COFFShortExport = [];
    let lib_out: std.ArrayList(u8) = .empty;
    defer lib_out.deinit(alloc);
    try writeImportLibrary(alloc, &lib_out, "kernel32.dll", &exports, .AMD64, false, false, &empty_native);

    if (!std.mem.startsWith(u8, lib_out.items, "!<arch>\n")) return error.CoffLibMagicFailed;
    if (std.mem.indexOf(u8, lib_out.items, "__IMPORT_DESCRIPTOR_kernel32") == null) return error.CoffImportDescMissing;
    if (std.mem.indexOf(u8, lib_out.items, "__NULL_IMPORT_DESCRIPTOR") == null) return error.CoffNullDescMissing;
    if (std.mem.indexOf(u8, lib_out.items, "__imp_CreateFileW") == null) return error.CoffImpSymMissing;
    if (std.mem.indexOf(u8, lib_out.items, "__imp_GlobalCounter") == null) return error.CoffDataImpMissing;
}
