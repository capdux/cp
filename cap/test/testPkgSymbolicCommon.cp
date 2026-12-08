import {
    Arch,
    CpuFamily,
    Language,
    Name,
    NameMangling,
    ObjectClass,
    ObjectKind,
    DebugId,
    CodeId,
    joinPath,
    cleanPath,
    splitPath,
    shortenPath,
    basename,
    fileExtension,
    InstructionInfo,
    SIGSEGV,
    ByteView,
    ByteViewCell,
    SourceLinkMappings,
    registerByDwarfId,
    registerByName,
    RegisterSet,
} from "../../packages/symbolic-common/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Arch, CpuFamily, Language, Name
    const a64 = Arch.fromName("aarch64") orelse Arch.unknown;
    try std.testing.expectEqual(Arch.arm64, a64);
    try std.testing.expectEqual(CpuFamily.arm64, a64.cpuFamily());
    try std.testing.expectEqual(@as(usize, 8), a64.pointerSize() orelse 0);
    try std.testing.expectEqual(@as(u64, 4), a64.cpuFamily().instructionAlignment() orelse 0);
    try std.testing.expect(a64.wellKnown());
    try std.testing.expect(std.mem.eql(u8, a64.name(), "arm64"));

    const x64 = Arch.fromName("x86_64") orelse Arch.unknown;
    try std.testing.expectEqual(Arch.amd64, x64);
    try std.testing.expect(std.mem.eql(u8, x64.cpuFamily().ipRegisterName() orelse "", "rip"));

    const lang = Language.fromName("rust") orelse Language.unknown;
    try std.testing.expectEqual(Language.rust, lang);
    try std.testing.expect(std.mem.eql(u8, lang.name(), "rust"));

    let sym = Name.init("_ZN4core3fmt5write17h1234E", NameMangling.mangled, Language.rust);
    try std.testing.expectEqual(Language.rust, sym.language());
    sym.setMangling(NameMangling.unmangled);
    try std.testing.expectEqual(NameMangling.unmangled, sym.mangling());
    try std.testing.expect(std.mem.eql(u8, ObjectClass.executable.name(), "executable"));
    try std.testing.expect(std.mem.eql(u8, ObjectKind.elf.name(), "elf"));

    // 2. DebugId & CodeId
    const did = try DebugId.parseBreakpad("DFB8E43AF2423D73A453AEB6A777EF751");
    try std.testing.expect(!did.isNil());
    try std.testing.expectEqual(@as(u32, 1), did.appendix);
    const bp_str = try did.formatBreakpad(alloc);
    defer alloc.free(bp_str);
    try std.testing.expect(std.mem.eql(u8, bp_str, "DFB8E43AF2423D73A453AEB6A777EF751"));

    const did2 = try DebugId.parse("dfb8e43a-f242-3d73-a453-aeb6a777ef75-1");
    try std.testing.expect(did.eql(did2));

    let cid = try CodeId.parse("deadbeef01020304");
    const cid_hex = try cid.toHex(alloc);
    defer alloc.free(cid_hex);
    try std.testing.expect(std.mem.eql(u8, cid_hex, "deadbeef01020304"));

    // 3. Path utilities (join, clean, split, shorten)
    const jp1 = try joinPath(alloc, "/usr/local", "bin/app");
    defer alloc.free(jp1);
    try std.testing.expect(std.mem.eql(u8, jp1, "/usr/local/bin/app"));

    const jp2 = try joinPath(alloc, "C:\\src", "foo/bar.rs");
    defer alloc.free(jp2);
    try std.testing.expect(std.mem.eql(u8, jp2, "C:\\src\\foo\\bar.rs"));

    const cp1 = try cleanPath(alloc, "/a/b/../c/./d//e");
    defer alloc.free(cp1);
    try std.testing.expect(std.mem.eql(u8, cp1, "/a/c/d/e"));

    const sp = splitPath("/foo/bar/baz.rs");
    try std.testing.expect(std.mem.eql(u8, sp.dir orelse "", "/foo/bar"));
    try std.testing.expect(std.mem.eql(u8, sp.file, "baz.rs"));
    try std.testing.expect(std.mem.eql(u8, basename("/a/b.txt"), "b.txt"));
    try std.testing.expect(std.mem.eql(u8, fileExtension("/a/b.txt") orelse "", "txt"));

    const short = try shortenPath(alloc, "/very/long/directory/path/to/source/main.rs", 20);
    defer alloc.free(short);
    try std.testing.expect(short.len <= 20);
    try std.testing.expect(std.mem.startsWith(u8, short, ".../"));

    // 4. InstructionInfo heuristics (exact upstream doc-test examples)
    const info_arm = InstructionInfo.init(Arch.arm64, 0x1337);
    try std.testing.expectEqual(@as(u64, 0x1334), info_arm.alignedAddress());
    try std.testing.expectEqual(@as(u64, 0x1330), info_arm.previousAddress());
    try std.testing.expectEqual(@as(u64, 0x1330), info_arm.callerAddress());
    try std.testing.expectEqual(@as(u64, 0x1334), info_arm.withCrashingFrame(true).callerAddress());

    const info_x86 = InstructionInfo.init(Arch.x86, 0x1337)
        .withCrashingFrame(true)
        .withSignal(SIGSEGV)
        .withIpRegisterValue(0x2000);
    try std.testing.expect(info_x86.isCrashSignal());
    try std.testing.expect(info_x86.shouldAdjustCaller());
    try std.testing.expectEqual(@as(u64, 0x1336), info_x86.callerAddress());

    // 5. ByteView & ByteViewCell
    let bv = try ByteView.copyFromSlice(alloc, "ELFMAGIC_DATA");
    try std.testing.expectEqual(@as(usize, 13), bv.len());
    try std.testing.expect(bv.hasPrefix("ELF"));
    let cell = ByteViewCell.init(bv);
    defer cell.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 13), cell.get().size);
    try std.testing.expectEqual(@as(u8, 'E'), cell.get().magic[0]);

    // 6. SourceLinkMappings (exact upstream doc-test example!)
    let sl = SourceLinkMappings.init();
    defer sl.deinit(alloc);
    try sl.add(alloc, "C:\\src\\*", "http://MyDefaultDomain.com/src/*");
    try sl.add(alloc, "C:\\src\\fOO\\*", "http://MyFooDomain.com/src/*");
    try sl.add(alloc, "C:\\src\\foo\\specific.txt", "http://MySpecificFooDomain.com/src/specific.txt");
    try sl.add(alloc, "C:\\src\\bar\\*", "http://MyBarDomain.com/src/*");

    let r1_res = try sl.resolve(alloc, "c:\\src\\bAr\\foo\\FiLe.txt");
    defer r1_res.deinit(alloc);
    try std.testing.expect(r1_res.isMatched());
    try std.testing.expect(std.mem.eql(u8, r1_res.value orelse "", "http://MyBarDomain.com/src/foo/FiLe.txt"));

    let r2_res = try sl.resolve(alloc, "C:\\SRC\\FOO\\SPECIFIC.TXT");
    defer r2_res.deinit(alloc);
    try std.testing.expect(r2_res.isMatched());
    try std.testing.expect(std.mem.eql(u8, r2_res.value orelse "", "http://MySpecificFooDomain.com/src/specific.txt"));

    // 7. CPU Register lookup & RegisterSet
    const rip_opt = registerByDwarfId(Arch.amd64, 16);
    try std.testing.expect(rip_opt != null);
    if (rip_info := rip_opt) {
        try std.testing.expect(std.mem.eql(u8, rip_info.name, "rip"));
    }
    const lr_opt = registerByName(Arch.arm64, "x30");
    try std.testing.expect(lr_opt != null);
    if (lr_info := lr_opt) {
        try std.testing.expectEqual(@as(u16, 30), lr_info.dwarf_id);
    }

    let regs = RegisterSet.init(Arch.amd64);
    try std.testing.expect(regs.set("rip", 0x401000));
    try std.testing.expect(regs.set("rsp", 0x7fff0000));
    try std.testing.expectEqual(@as(u64, 0x401000), regs.ipValue() orelse 0);
    try std.testing.expectEqual(@as(u64, 0x7fff0000), regs.spValue() orelse 0);
}
