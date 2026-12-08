// cap/test/testPkgGoblin.cp — Comprehensive unit tests for pure-CP `goblin` binary parser package

import { test, expect } from "cap:test";
import {
    // Core & Hint
    LE,
    BE,
    Container,
    Ctx,
    ParseOptions,
    Strtab,
    Hint,
    peekBytes,
    peekSlice,
    hintName,
    Object,
    bytesEqual,
    greadUleb128,
    greadSleb128,
    // Archive
    Archive,
    ArchiveBuilder,
    Member,
    // ELF
    Elf,
    ElfHeader,
    ElfBuilder,
    ElfSectionSpec,
    ELF64_CTX_LE,
    ELF32_CTX_LE,
    ET_EXEC,
    ET_DYN,
    EM_X86_64,
    EM_386,
    EM_AARCH64,
    PT_LOAD,
    PT_NOTE,
    PF_R,
    PF_X,
    SHT_PROGBITS,
    SHT_SYMTAB,
    SHT_STRTAB,
    SHT_RELA,
    SHT_NOTE,
    SHF_ALLOC,
    SHF_EXECINSTR,
    ProgramHeader,
    SectionHeader,
    Sym,
    stInfo,
    STB_GLOBAL,
    STT_FUNC,
    Reloc,
    rInfo64,
    NoteIterator,
    NT_GNU_BUILD_ID,
    gnuHash,
    elfHash,
    elfMachineToStr,
    elfRelocToStr,
    pwriteSym,
    pwriteReloc,
    findElfSymbolByName,
    countElfFunctions,
    // Mach-O
    Mach,
    MachO,
    MachOBuilder,
    MachSegmentSpec,
    FatSliceSpec,
    buildFatMachO,
    CPU_TYPE_X86_64,
    CPU_TYPE_ARM64,
    CPU_SUBTYPE_X86_64_ALL,
    CPU_SUBTYPE_ARM64_ALL,
    VM_PROT_READ,
    VM_PROT_EXECUTE,
    getArchFromFlag,
    getArchNameFromTypes,
    machRelocToStr,
    X86_64_RELOC_BRANCH,
    ARM64_RELOC_BRANCH26,
    parseExports,
    // PE & COFF
    PE,
    PeBuilder,
    PeSectionSpec,
    SectionTable,
    COFF_MACHINE_X86_64,
    COFF_MACHINE_X86,
    IMAGE_SCN_CNT_CODE,
    IMAGE_SCN_MEM_EXECUTE,
    IMAGE_SCN_MEM_READ,
    IMAGE_SUBSYSTEM_WINDOWS_CUI,
    peMachineToStr,
    AuthenticodeRanges,
    computePeChecksum,
    BaseRelocationEntry,
    IMAGE_REL_BASED_DIR64,
    RuntimeFunction,
    Arm64PackedUnwindData,
    findRuntimeFunctionBinary,
    formatGuid,
    greadCliCompressedUint,
    // TE
    TE,
    buildTeBinary,
} from "goblin";

test("goblin: Hint magic detection for ELF, PE, TE, COFF, Mach-O, Fat, Archive, Unknown", () => {
    const elf64_le: [16]u8 = [0x7f, 'E', 'L', 'F', 2, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const h_elf = try peekBytes(elf64_le);
    expect(bytesEqual(hintName(h_elf), "ELF")).toBe(true);
    switch (h_elf) {
        Hint.Elf => |d| {
            expect(d.is_lsb).toBe(true);
            expect(d.is_64.?).toBe(true);
        },
        else => expect(false).toBe(true),
    }

    const pe_magic: [16]u8 = ['M', 'Z', 0x90, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    expect(bytesEqual(hintName(try peekBytes(pe_magic)), "PE")).toBe(true);

    const te_magic: [16]u8 = ['V', 'Z', 0x64, 0x86, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    expect(bytesEqual(hintName(try peekBytes(te_magic)), "TE")).toBe(true);

    const coff_magic: [16]u8 = [0x64, 0x86, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    expect(bytesEqual(hintName(try peekBytes(coff_magic)), "COFF")).toBe(true);

    const ar_magic: [16]u8 = ['!', '<', 'a', 'r', 'c', 'h', '>', 0x0a, 0, 0, 0, 0, 0, 0, 0, 0];
    expect(bytesEqual(hintName(try peekBytes(ar_magic)), "Archive")).toBe(true);

    // Mach-O 64-bit little-endian (0xcffaedfe in BE)
    const mach64_le: [16]u8 = [0xcf, 0xfa, 0xed, 0xfe, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const h_mach = try peekBytes(mach64_le);
    expect(bytesEqual(hintName(h_mach), "Mach-O")).toBe(true);
    switch (h_mach) {
        Hint.Mach => |d| {
            expect(d.is_lsb).toBe(true);
            expect(d.is_64.?).toBe(true);
        },
        else => expect(false).toBe(true),
    }

    // Fat Mach-O with 2 architectures (0xcafebabe BE, nfat_arch = 2 BE)
    const fat_magic: [16]u8 = [0xca, 0xfe, 0xba, 0xbe, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0];
    const h_fat = try peekBytes(fat_magic);
    expect(bytesEqual(hintName(h_fat), "Mach-O Fat")).toBe(true);
    switch (h_fat) {
        Hint.MachFat => |n| expect(n == 2).toBe(true),
        else => expect(false).toBe(true),
    }

    // Unknown magic
    const unk: [16]u8 = [0x11, 0x22, 0x33, 0x44, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    expect(bytesEqual(hintName(try peekBytes(unk)), "Unknown")).toBe(true);
});

test("goblin: Strtab preparsing, getAt, toVec, and permissive truncation", () => {
    const alloc = std.heap.page_allocator;
    const raw = "\x00printf\x00memmove\x00goblin\x00";
    let st = try Strtab.newPreparsed(alloc, raw, 0);
    defer st.deinit();

    expect(bytesEqual(st.getAt(0).?, "")).toBe(true);
    expect(bytesEqual(st.getAt(1).?, "printf")).toBe(true);
    expect(bytesEqual(st.getAt(4).?, "ntf")).toBe(true);
    expect(bytesEqual(st.getAt(8).?, "memmove")).toBe(true);
    expect(bytesEqual(st.getAt(16).?, "goblin")).toBe(true);
    expect(st.getAt(100) == null).toBe(true);

    let vec = try st.toVec(alloc);
    defer vec.deinit(alloc);
    expect(vec.items.len == 4).toBe(true);
    expect(bytesEqual(vec.items[1], "printf")).toBe(true);
    expect(bytesEqual(vec.items[3], "goblin")).toBe(true);

    // Permissive mode truncates out-of-bounds length instead of erroring
    let perm = try Strtab.parseWithOpts(alloc, raw, 1, 9999, 0, ParseOptions.permissive());
    defer perm.deinit();
    expect(bytesEqual(perm.getAt(0).?, "printf")).toBe(true);
});

test("goblin: ULEB128, SLEB128, and CLI compressed integer decoding", () => {
    const uleb_bytes: [3]u8 = [0xe5, 0x8e, 0x26];
    let off1: usize = 0;
    expect((try greadUleb128(uleb_bytes[0..3], *off1)) == 624485).toBe(true);
    expect(off1 == 3).toBe(true);

    const sleb_bytes: [3]u8 = [0xc0, 0xbb, 0x78];
    let off2: usize = 0;
    expect((try greadSleb128(sleb_bytes[0..3], *off2)) == -123456).toBe(true);

    const cli_bytes: [2]u8 = [0x80, 0x80];
    let off3: usize = 0;
    expect((try greadCliCompressedUint(cli_bytes[0..2], *off3)) == 0x80).toBe(true);
});

test("goblin: Unix Archive builder & parser (short names, GNU // long names, extract, Object.parse)", () => {
    const alloc = std.heap.page_allocator;
    expect(Member.bsdFilenameLength("#1/24").? == 24).toBe(true);
    expect(Member.bsdFilenameLength("normal.o") == null).toBe(true);

    let builder = ArchiveBuilder.init(alloc);
    defer builder.deinit();
    try builder.addMember("hello.o", "OBJECT_ONE");
    try builder.addMember("very_long_member_filename_exceeding_16_chars.o", "LONG_PAYLOAD!");

    const ar_bytes = try builder.build(alloc);
    defer alloc.free(ar_bytes);

    let ar = try Archive.parse(alloc, ar_bytes);
    defer ar.deinit();
    expect(ar.len() == 2).toBe(true);

    const d1 = try ar.extract("hello.o", ar_bytes);
    expect(bytesEqual(d1, "OBJECT_ONE")).toBe(true);
    const d2 = try ar.extract("very_long_member_filename_exceeding_16_chars.o", ar_bytes);
    expect(bytesEqual(d2, "LONG_PAYLOAD!")).toBe(true);

    let obj = try Object.parse(alloc, ar_bytes);
    defer obj.deinit();
    expect(bytesEqual(obj.formatName(), "Archive")).toBe(true);
});

test("goblin: ELF64 and ELF32 parsing (headers, phdrs, shdrs, symtab, relocs, notes, hashes, Object.parse)", () => {
    const alloc = std.heap.page_allocator;

    // Build a realistic ELF64 binary with PT_LOAD, .text, .strtab, .symtab, .rela.text, .note.gnu.build-id
    let b64 = ElfBuilder.init(alloc, ELF64_CTX_LE, ET_EXEC, EM_X86_64);
    defer b64.deinit();
    b64.setEntry(0x401000);

    try b64.addPhdr(ProgramHeader{
        p_type: PT_LOAD,
        p_flags: PF_R | PF_X,
        p_offset: 0,
        p_vaddr: 0x400000,
        p_paddr: 0x400000,
        p_filesz: 0x200,
        p_memsz: 0x200,
        p_align: 0x1000,
    });

    const code_bytes: [4]u8 = [0x90, 0x90, 0x90, 0xc3];
    try b64.addSection(ElfSectionSpec{
        name: ".text",
        sh_type: SHT_PROGBITS,
        sh_flags: SHF_ALLOC | SHF_EXECINSTR,
        sh_addr: 0x401000,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 16,
        sh_entsize: 0,
        data: code_bytes[0..4],
    });

    // Section 2: .strtab
    const strtab_bytes = "\x00main\x00helper\x00";
    try b64.addSection(ElfSectionSpec{
        name: ".strtab",
        sh_type: SHT_STRTAB,
        sh_flags: 0,
        sh_addr: 0,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 1,
        sh_entsize: 0,
        data: strtab_bytes,
    });

    // Section 3: .symtab (2 symbols: null + main) linking to section 2 (.strtab)
    let sym_buf: [48]u8 = [0; 48];
    * = try pwriteSym(sym_buf[0..48], 0, Sym.empty(), ELF64_CTX_LE);
    * = try pwriteSym(sym_buf[0..48], 24, Sym{
        st_name: 1,
        st_info: stInfo(STB_GLOBAL, STT_FUNC),
        st_other: 0,
        st_shndx: 1,
        st_value: 0x401000,
        st_size: 4,
    }, ELF64_CTX_LE);
    try b64.addSection(ElfSectionSpec{
        name: ".symtab",
        sh_type: SHT_SYMTAB,
        sh_flags: 0,
        sh_addr: 0,
        sh_link: 2,
        sh_info: 1,
        sh_addralign: 8,
        sh_entsize: 24,
        data: sym_buf[0..48],
    });

    // Section 4: .rela.text (1 RELA64 entry)
    let rel_buf: [24]u8 = [0; 24];
    * = try pwriteReloc(rel_buf[0..24], 0, Reloc{
        r_offset: 0x401001,
        r_addend: -4,
        r_sym: 1,
        r_type: 4, // R_X86_64_PLT32
    }, ELF64_CTX_LE);
    try b64.addSection(ElfSectionSpec{
        name: ".rela.text",
        sh_type: SHT_RELA,
        sh_flags: 0,
        sh_addr: 0,
        sh_link: 3,
        sh_info: 1,
        sh_addralign: 8,
        sh_entsize: 24,
        data: rel_buf[0..24],
    });

    // Section 5: .note.gnu.build-id
    const note_bytes: [20]u8 = [
        4, 0, 0, 0, // n_namesz = 4
        4, 0, 0, 0, // n_descsz = 4
        3, 0, 0, 0, // NT_GNU_BUILD_ID = 3
        'G', 'N', 'U', 0,
        0xde, 0xad, 0xbe, 0xef,
    ];
    try b64.addSection(ElfSectionSpec{
        name: ".note.gnu.build-id",
        sh_type: SHT_NOTE,
        sh_flags: SHF_ALLOC,
        sh_addr: 0x401100,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 4,
        sh_entsize: 0,
        data: note_bytes[0..20],
    });

    const elf_bytes = try b64.build(alloc);
    defer alloc.free(elf_bytes);

    let elf = try Elf.parse(alloc, elf_bytes);
    defer elf.deinit();
    expect(elf.is_64).toBe(true);
    expect(elf.little_endian).toBe(true);
    expect(elf.entry == 0x401000).toBe(true);
    expect(elf.header.e_machine == EM_X86_64).toBe(true);
    expect(bytesEqual(elfMachineToStr(EM_X86_64), "X86_64")).toBe(true);
    expect(elf.program_headers.items.len == 1).toBe(true);
    expect(elf.section_headers.items.len == 7).toBe(true);
    expect(elf.sectionByName(".text") != null).toBe(true);

    // Symtab checks
    expect(elf.syms.len() == 2).toBe(true);
    expect(countElfFunctions(elf.syms) == 1).toBe(true);
    const main_sym = findElfSymbolByName(elf.syms, elf.strtab, "main").?;
    expect(main_sym.sym.st_value == 0x401000).toBe(true);
    expect(main_sym.sym.isFunction()).toBe(true);

    // Relocs check
    expect(elf.shdr_relocs.items.len == 1).toBe(true);
    const r0 = elf.shdr_relocs.items[0].relocs.get(0).?;
    expect(r0.r_offset == 0x401001).toBe(true);
    expect(r0.r_addend.? == -4).toBe(true);
    expect(bytesEqual(elfRelocToStr(r0.r_type, EM_X86_64), "X86_64_PLT32")).toBe(true);

    // NoteIterator check
    let niter = elf.iterNotes(elf_bytes).?;
    const note = (try niter.next()).?;
    expect(note.n_type == NT_GNU_BUILD_ID).toBe(true);
    expect(bytesEqual(note.nameWithoutNull(), "GNU")).toBe(true);
    expect(note.desc.len == 4 and note.desc[0] == 0xde).toBe(true);

    // Hash functions
    expect(gnuHash("") == 5381).toBe(true);
    expect(gnuHash("printf") == 0x156b2bb8).toBe(true);
    expect(elfHash("printf") == 0x077905a6).toBe(true);

    // ELF32 roundtrip via Object.parse
    let b32 = ElfBuilder.init(alloc, ELF32_CTX_LE, ET_DYN, EM_386);
    defer b32.deinit();
    b32.setEntry(0x8048000);
    const elf32_bytes = try b32.build(alloc);
    defer alloc.free(elf32_bytes);
    let obj32 = try Object.parse(alloc, elf32_bytes);
    defer obj32.deinit();
    expect(bytesEqual(obj32.formatName(), "ELF")).toBe(true);
    switch (obj32) {
        Object.Elf => |e| {
            expect(!e.is_64).toBe(true);
            expect(e.is_lib).toBe(true);
            expect(e.header.e_machine == EM_386).toBe(true);
        },
        else => expect(false).toBe(true),
    }
});

test("goblin: Mach-O 64, Fat MultiArch, cputype mapping, exports trie, and Object.parse", () => {
    const alloc = std.heap.page_allocator;

    const arch = getArchFromFlag("arm64").?;
    expect(arch.cputype == CPU_TYPE_ARM64).toBe(true);
    expect(bytesEqual(getArchNameFromTypes(CPU_TYPE_X86_64, CPU_SUBTYPE_X86_64_ALL).?, "x86_64")).toBe(true);
    expect(bytesEqual(machRelocToStr(X86_64_RELOC_BRANCH, CPU_TYPE_X86_64), "X86_64_RELOC_BRANCH")).toBe(true);
    expect(bytesEqual(machRelocToStr(ARM64_RELOC_BRANCH26, CPU_TYPE_ARM64), "ARM64_RELOC_BRANCH26")).toBe(true);

    let mb64 = MachOBuilder.init64(alloc);
    defer mb64.deinit();
    try mb64.addSegment(MachSegmentSpec{
        name: "__TEXT",
        vmaddr: 0x100000000,
        vmsize: 0x4000,
        fileoff: 0,
        filesize: 0x4000,
        maxprot: VM_PROT_READ | VM_PROT_EXECUTE,
        initprot: VM_PROT_READ | VM_PROT_EXECUTE,
    });
    try mb64.addDylib("/usr/lib/libSystem.B.dylib");
    const test_uuid: [16]u8 = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16];
    mb64.setUuid(test_uuid);
    mb64.setEntryOffset(0x1234);

    const mach_bytes = try mb64.build(alloc);
    defer alloc.free(mach_bytes);

    let m = try MachO.parse(alloc, mach_bytes, 0);
    defer m.deinit();
    expect(m.is_64).toBe(true);
    expect(m.little_endian).toBe(true);
    expect(m.entry == 0x1234).toBe(true);
    expect(m.segments.items.len == 1).toBe(true);
    expect(bytesEqual(m.segments.items[0].name(), "__TEXT")).toBe(true);
    expect(m.libs.items.len == 2).toBe(true);
    expect(bytesEqual(m.libs.items[1], "/usr/lib/libSystem.B.dylib")).toBe(true);
    expect(m.uuid.?[0] == 1 and m.uuid.?[15] == 16).toBe(true);

    // Build Universal Fat binary containing x86_64 + arm64 slices
    let mb_arm = MachOBuilder.init64(alloc);
    defer mb_arm.deinit();
    mb_arm.cputype = CPU_TYPE_ARM64;
    mb_arm.cpusubtype = CPU_SUBTYPE_ARM64_ALL;
    const arm_bytes = try mb_arm.build(alloc);
    defer alloc.free(arm_bytes);

    const slices: [2]FatSliceSpec = [
        FatSliceSpec{ cputype: CPU_TYPE_X86_64, cpusubtype: CPU_SUBTYPE_X86_64_ALL, data: mach_bytes },
        FatSliceSpec{ cputype: CPU_TYPE_ARM64, cpusubtype: CPU_SUBTYPE_ARM64_ALL, data: arm_bytes },
    ];
    const fat_bytes = try buildFatMachO(alloc, slices[0..2]);
    defer alloc.free(fat_bytes);

    let obj_fat = try Object.parse(alloc, fat_bytes);
    defer obj_fat.deinit();
    expect(bytesEqual(obj_fat.formatName(), "Mach-O")).toBe(true);
    switch (obj_fat) {
        Object.Mach => |mach_val| {
            switch (mach_val) {
                Mach.Fat => |fat| {
                    expect(fat.len() == 2).toBe(true);
                    expect(fat.findCputype(CPU_TYPE_ARM64) != null).toBe(true);
                },
                else => expect(false).toBe(true),
            }
        },
        else => expect(false).toBe(true),
    }

    // Minimal Mach-O Export Trie: root -> "_foo" -> terminal (flags=0, offset=0x40)
    const trie: [12]u8 = [
        0, // root terminal_size = 0
        1, // 1 child
        '_', 'f', 'o', 'o', 0, // edge "_foo\0"
        8, // child node at offset 8
        2, // terminal_size = 2
        0, // flags = 0 (regular)
        0x40, // offset = 0x40
        0, // 0 children
    ];
    let exps = try parseExports(alloc, trie[0..12], 0, 12);
    defer {
        let i: usize = 0;
        while (i < exps.items.len) {
            exps.items[i].deinit(alloc);
            i += 1;
        }
        exps.deinit(alloc);
    }
    expect(exps.items.len == 1).toBe(true);
    expect(bytesEqual(exps.items[0].name, "_foo")).toBe(true);
    expect(exps.items[0].offset == 0x40).toBe(true);
});

test("goblin: PE32+ / PE32 builder & parser, Authenticode, CheckSum, Unwind, GUID, and TE", () => {
    const alloc = std.heap.page_allocator;

    // Build PE32+ executable with .text section
    let pb = PeBuilder.init64(alloc);
    defer pb.deinit();
    const text_code: [8]u8 = [0x48, 0x31, 0xc0, 0xc3, 0x90, 0x90, 0x90, 0x90];
    try pb.addSection(PeSectionSpec{
        name: ".text",
        virtual_address: 0x1000,
        virtual_size: 8,
        characteristics: IMAGE_SCN_CNT_CODE | IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_READ,
        data: text_code[0..8],
    });
    const pe_bytes = try pb.build(alloc);
    defer alloc.free(pe_bytes);

    let pe = try PE.parse(alloc, pe_bytes);
    defer pe.deinit();
    expect(pe.is_64).toBe(true);
    expect(!pe.is_lib).toBe(true);
    expect(pe.entry == 0x1000).toBe(true);
    expect(pe.header.coff_header.machine == COFF_MACHINE_X86_64).toBe(true);
    expect(bytesEqual(peMachineToStr(COFF_MACHINE_X86_64), "X86_64")).toBe(true);
    expect(pe.sections.items.len == 1).toBe(true);
    expect(bytesEqual(pe.sections.items[0].nameStr(), ".text")).toBe(true);
    expect(pe.sections.items[0].isExecutable()).toBe(true);

    // Authenticode ranges & CheckSum verification
    let auth = try AuthenticodeRanges.compute(alloc, pe_bytes, pe.header, pe.sections.items);
    defer auth.deinit();
    expect(auth.spans.items.len >= 4).toBe(true);
    const expected_csum = computePeChecksum(pe_bytes, auth.checksum_offset);
    expect(pe.header.optional_header.?.windows_fields.check_sum == expected_csum).toBe(true);

    // PE32 DLL via Object.parse
    let pb32 = PeBuilder.init32(alloc);
    defer pb32.deinit();
    pb32.setDll(true);
    const pe32_bytes = try pb32.build(alloc);
    defer alloc.free(pe32_bytes);
    let obj_pe = try Object.parse(alloc, pe32_bytes);
    defer obj_pe.deinit();
    expect(bytesEqual(obj_pe.formatName(), "PE")).toBe(true);
    switch (obj_pe) {
        Object.PE => |p| {
            expect(!p.is_64).toBe(true);
            expect(p.is_lib).toBe(true);
            expect(p.header.coff_header.machine == COFF_MACHINE_X86).toBe(true);
        },
        else => expect(false).toBe(true),
    }

    // Base relocation entry, x64 RuntimeFunction binary search, ARM64 packed unwind, GUID formatting
    const bre = BaseRelocationEntry.fromWord((IMAGE_REL_BASED_DIR64 << 12) | 0x0abc);
    expect(bre.typ == IMAGE_REL_BASED_DIR64 and bre.offset == 0x0abc).toBe(true);

    const rfs: [2]RuntimeFunction = [
        RuntimeFunction{ begin_address: 0x1000, end_address: 0x1050, unwind_info_address: 0x2000 },
        RuntimeFunction{ begin_address: 0x1100, end_address: 0x1200, unwind_info_address: 0x2040 },
    ];
    const found_rf = findRuntimeFunctionBinary(rfs[0..2], 0x1120).?;
    expect(found_rf.begin_address == 0x1100 and found_rf.codeSize() == 0x100).toBe(true);

    const packed_arm = Arm64PackedUnwindData.decode(1 | (16 << 2) | (3 << 21) | (4 << 23));
    expect(packed_arm.function_length == 64).toBe(true);
    expect(packed_arm.usesFramePointer()).toBe(true);
    expect(packed_arm.frame_size == 64).toBe(true);

    const guid: [16]u8 = [0x78, 0x56, 0x34, 0x12, 0xbc, 0x9a, 0xf0, 0xde, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88];
    let guid_buf: [64]u8 = [0; 64];
    const guid_str = try formatGuid(guid, guid_buf[0..64]);
    expect(bytesEqual(guid_str, "12345678-9ABC-DEF0-1122-334455667788")).toBe(true);

    // UEFI TE binary builder & Object.parse
    const empty_secs: [0]SectionTable = [];
    const te_bytes = try buildTeBinary(alloc, COFF_MACHINE_X86_64, 10, 0x1080, 0x100000, empty_secs[0..0]);
    defer alloc.free(te_bytes);
    let obj_te = try Object.parse(alloc, te_bytes);
    defer obj_te.deinit();
    expect(bytesEqual(obj_te.formatName(), "TE")).toBe(true);
    switch (obj_te) {
        Object.TE => |t| {
            expect(t.entry == 0x1080).toBe(true);
            expect(t.image_base == 0x100000).toBe(true);
            expect(t.header.fixupDelta() == 0x200 - 40).toBe(true);
        },
        else => expect(false).toBe(true),
    }
});
