// Type definitions for CP

export error GoblinError { Malformed, BadMagic, BadOffset, BadInput, TooBig, BufferTooShort, InvalidUtf8, InvalidHeader, InvalidSection, InvalidSegment, InvalidSymbol, InvalidRelocation, InvalidDynamic, InvalidLoadCommand, InvalidArchive, InvalidResource, InvalidExport, InvalidImport, InvalidDebug, InvalidException, InvalidTls, InvalidCertificate, InvalidClr, UnsupportedArchitecture, UnsupportedFormat, IntegerOverflow, OutOfMemory, IoError }

export enum ErrorKind {
    Malformed,
    BadMagic,
    Scroll,
    BufferTooShort,
    Io
}

export class ErrorDetail {
    kind: ErrorKind,
    code: GoblinError,
    magic: u64,
    offset: usize,
    count: usize,
    item: &[]u8,
    message: &[]u8,
    fn malformed(msg: &[]u8): ErrorDetail;
    fn badMagic(magic: u64): ErrorDetail;
    fn badOffset(offset: usize): ErrorDetail;
    fn badInput(size: usize, msg: &[]u8): ErrorDetail;
    fn bufferTooShort(n: usize, item: &[]u8): ErrorDetail;
    fn ioError(msg: &[]u8): ErrorDetail;
    fn isMalformed(): bool;
    fn isBadMagic(): bool;
    fn isBufferTooShort(): bool;
    fn isScroll(): bool;
    fn format(buf: []u8): &[]u8;
}

export fn errorName(e: GoblinError): &[]u8;
export enum Endian {
    Little,
    Big
}

export enum Container {
    Little,
    Big
}

export class Ctx {
    container: Container,
    le: Endian,
    fn init(container: Container, le: Endian): Ctx;
    fn defaultCtx(): Ctx;
    fn fromContainer(container: Container): Ctx;
    fn fromEndian(le: Endian): Ctx;
    fn isBig(): bool;
    fn isLittleEndian(): bool;
    fn size(): usize;
}

export fn checkedAdd(a: usize, b: usize): !usize;
export fn checkedMul(a: usize, b: usize): !usize;
export fn checkedAddU64(a: u64, b: u64): !u64;
export fn checkedSub(a: usize, b: usize): !usize;
export fn preadSlice(bytes: &[]u8, offset: usize, len: usize): !&[]u8;
export fn preadU8(bytes: &[]u8, offset: usize): !u8;
export fn preadI8(bytes: &[]u8, offset: usize): !i8;
export fn preadU16(bytes: &[]u8, offset: usize, endian: Endian): !u16;
export fn preadI16(bytes: &[]u8, offset: usize, endian: Endian): !i16;
export fn preadU32(bytes: &[]u8, offset: usize, endian: Endian): !u32;
export fn preadI32(bytes: &[]u8, offset: usize, endian: Endian): !i32;
export fn preadU64(bytes: &[]u8, offset: usize, endian: Endian): !u64;
export fn preadI64(bytes: &[]u8, offset: usize, endian: Endian): !i64;
export fn greadU8(bytes: &[]u8, offset: &mut usize): !u8;
export fn greadI8(bytes: &[]u8, offset: &mut usize): !i8;
export fn greadU16(bytes: &[]u8, offset: &mut usize, endian: Endian): !u16;
export fn greadI16(bytes: &[]u8, offset: &mut usize, endian: Endian): !i16;
export fn greadU32(bytes: &[]u8, offset: &mut usize, endian: Endian): !u32;
export fn greadI32(bytes: &[]u8, offset: &mut usize, endian: Endian): !i32;
export fn greadU64(bytes: &[]u8, offset: &mut usize, endian: Endian): !u64;
export fn greadI64(bytes: &[]u8, offset: &mut usize, endian: Endian): !i64;
export fn greadSlice(bytes: &[]u8, offset: &mut usize, len: usize): !&[]u8;
export fn greadUleb128(bytes: &[]u8, offset: &mut usize): !u64;
export fn greadSleb128(bytes: &[]u8, offset: &mut usize): !i64;
export fn preadDelimitedStr(bytes: &[]u8, offset: usize, delim: u8): !&[]u8;
export fn preadCStr(bytes: &[]u8, offset: usize): !&[]u8;
export fn greadCStr(bytes: &[]u8, offset: &mut usize): !&[]u8;
export fn pwriteU16(buf: []u8, offset: usize, val: u16, endian: Endian): !void;
export fn pwriteU32(buf: []u8, offset: usize, val: u32, endian: Endian): !void;
export fn pwriteU64(buf: []u8, offset: usize, val: u64, endian: Endian): !void;
export fn bytesEqual(a: &[]u8, b: &[]u8): bool;
export fn startsWith(haystack: &[]u8, prefix: &[]u8): bool;
export enum ParseMode {
    Strict,
    Permissive
}

export class ParseOptions {
    parse_mode: ParseMode,
    fn init(): ParseOptions;
    fn defaultOptions(): ParseOptions;
    fn permissive(): ParseOptions;
    fn strict(): ParseOptions;
    fn withParseMode(mode: ParseMode): ParseOptions;
    fn isPermissive(): bool;
    fn isStrict(): bool;
}

export fn orPermissiveValue(comptime T: type, res: T ! AnyErr, permissive: bool, fallback: T): T ! AnyErr;
export class StrtabEntry {
    offset: usize,
    value: &[]u8,
}

export class StrtabIter {
    bytes: &[]u8,
    delim: u8,
    pos: usize,
    fn next(_: auto): (&[]u8)?;
}

export class Strtab {
    delim: u8,
    bytes: &[]u8,
    strings: std.ArrayListUnmanaged(StrtabEntry),
    allocator: std.mem.Allocator?,
    fn empty(): Strtab;
    fn init(bytes: &[]u8, delim: u8): Strtab;
    fn fromSliceUnparsed(bytes: &[]u8, offset: usize, length: usize, delim: u8): Strtab;
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, length: usize, delim: u8): !Strtab;
    fn parseWithOpts(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, length: usize, delim: u8, opts: ParseOptions): !Strtab;
    fn newPreparsed(allocator: std.mem.Allocator, bytes: &[]u8, delim: u8): !Strtab;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn iter(): StrtabIter;
    fn getAt(offset: usize): (&[]u8)?;
    fn get(offset: usize): !(&[]u8)?;
    fn toVec(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8);
}

export class HintData {
    is_lsb: bool,
    is_64: bool?,
    fn defaultData(): HintData;
}

export union Hint {
    Elf: HintData,
    Mach: HintData,
    MachFat: usize,
    PE: void,
    TE: void,
    COFF: void,
    Archive: void,
    Unknown: u64,
}

export fn takeHintBytes(bytes: &[]u8): [16]u8?;
export fn peekMachBytes(bytes: [16]u8): !Hint;
export fn peekBytes(bytes: [16]u8): !Hint;
export fn peekSlice(bytes: &[]u8): !Hint;
export fn hintName(hint: Hint): &[]u8;
export union Object {
    Elf: Elf,
    PE: PE,
    TE: TE,
    COFF: Coff,
    Mach: Mach,
    Archive: Archive,
    Unknown: u64,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !Object;
    fn deinit(_: auto);
    fn formatName(): &[]u8;
}

export class MemberHeader {
    identifier: [16]u8,
    timestamp: [12]u8,
    owner_id: [6]u8,
    group_id: [6]u8,
    mode: [8]u8,
    file_size: [10]u8,
    terminator: [2]u8,
    fn parse(bytes: &[]u8, offset: &mut usize): !MemberHeader;
    fn name(): !&[]u8;
    fn size(): !usize;
    fn timestampVal(): !u64;
    fn modeVal(): !u32;
}

export class ArchiveHeader {
    name: &[]u8,
    size: usize,
}

export class Member {
    header: ArchiveHeader,
    header_offset: u64,
    offset: u64,
    bsd_name: (&[]u8)?,
    sysv_name: (&[]u8)?,
    fn bsdFilenameLength(name: &[]u8): usize?;
    fn parse(buffer: &[]u8, offset: &mut usize): !Member;
    fn size(): usize;
    fn extendedName(): &[]u8;
    fn rawName(): &[]u8;
}

export enum IndexType {
    None,
    SysV,
    Windows,
    BSD
}

export class ArchiveIndex {
    size: usize,
    symbol_indexes: std.ArrayListUnmanaged(u32),
    strtab: std.ArrayListUnmanaged([]const u8),
    fn empty(): ArchiveIndex;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn parseSysvIndex(allocator: std.mem.Allocator, buffer: &[]u8): !ArchiveIndex;
    fn parseBsdSymdef(allocator: std.mem.Allocator, buffer: &[]u8): !ArchiveIndex;
    fn parseWindowsLinkerMember(allocator: std.mem.Allocator, buffer: &[]u8): !ArchiveIndex;
}

export class NameIndex {
    strtab: Strtab,
    fn empty(): NameIndex;
    fn deinit(_: auto);
    fn parse(allocator: std.mem.Allocator, buffer: &[]u8, offset: &mut usize, size: usize): !NameIndex;
    fn get(name: &[]u8): !&[]u8;
}

export class NamedMemberEntry {
    name: &[]u8,
    member_index: usize,
}

export class SymbolMemberEntry {
    symbol: &[]u8,
    member_index: usize,
}

export class MemberSummary {
    name: &[]u8,
    member: Member,
    symbols: std.ArrayListUnmanaged([]const u8),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class Archive {
    member_array: std.ArrayListUnmanaged(Member),
    member_map: std.ArrayListUnmanaged(NamedMemberEntry),
    symbol_map: std.ArrayListUnmanaged(SymbolMemberEntry),
    index_type: IndexType,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, buffer: &[]u8): !Archive;
    fn deinit(_: auto);
    fn len(): usize;
    fn get(member_name: &[]u8): Member?;
    fn getAt(index: usize): Member?;
    fn extract(member_name: &[]u8, buffer: &[]u8): !&[]u8;
    fn members(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8);
    fn memberOfSymbol(symbol: &[]u8): (&[]u8)?;
    fn summarize(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(MemberSummary);
}

export class ArchiveMemberInput {
    name: &[]u8,
    data: &[]u8,
    timestamp: u64,
    uid: u32,
    gid: u32,
    mode: u32,
}

export fn formatMemberHeader(out: &mut [SIZEOF_HEADER]u8, identifier: &[]u8, timestamp: u64, uid: u32, gid: u32, mode: u32, file_size: usize): !void;
export class ArchiveBuilder {
    members: std.ArrayListUnmanaged(ArchiveMemberInput),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): ArchiveBuilder;
    fn deinit(_: auto);
    fn addMember(_: auto, name: &[]u8, data: &[]u8): !void;
    fn build(allocator: std.mem.Allocator): ![]u8;
}

export fn machineToStr(machine: u16): &[]u8;
export fn rToStr(typ: u32, machine: u16): &[]u8;
export fn etToStr(et: u16): &[]u8;
export fn classToStr(elf_class: u8): &[]u8;
export fn dataToStr(data: u8): &[]u8;
export fn osabiToStr(osabi: u8): &[]u8;
export class Header32 {
    e_ident: [SIZEOF_IDENT]u8,
    e_type: u16,
    e_machine: u16,
    e_version: u32,
    e_entry: u32,
    e_phoff: u32,
    e_shoff: u32,
    e_flags: u32,
    e_ehsize: u16,
    e_phentsize: u16,
    e_phnum: u16,
    e_shentsize: u16,
    e_shnum: u16,
    e_shstrndx: u16,
    fn parse(bytes: &[]u8, endian: Endian): !Header32;
    fn toHeader(): Header;
}

export class Header64 {
    e_ident: [SIZEOF_IDENT]u8,
    e_type: u16,
    e_machine: u16,
    e_version: u32,
    e_entry: u64,
    e_phoff: u64,
    e_shoff: u64,
    e_flags: u32,
    e_ehsize: u16,
    e_phentsize: u16,
    e_phnum: u16,
    e_shentsize: u16,
    e_shnum: u16,
    e_shstrndx: u16,
    fn parse(bytes: &[]u8, endian: Endian): !Header64;
    fn toHeader(): Header;
}

export class Header {
    e_ident: [SIZEOF_IDENT]u8,
    e_type: u16,
    e_machine: u16,
    e_version: u32,
    e_entry: u64,
    e_phoff: u64,
    e_shoff: u64,
    e_flags: u32,
    e_ehsize: u16,
    e_phentsize: u16,
    e_phnum: u16,
    e_shentsize: u16,
    e_shnum: u16,
    e_shstrndx: u16,
    fn init(context: Ctx): Header;
    fn size(context: Ctx): usize;
    fn parseIdent(bytes: &[]u8): !Ctx;
    fn parse(bytes: &[]u8): !Header;
    fn container(): !Container;
    fn endianness(): !Endian;
    fn ctx(): !Ctx;
    fn machineStr(): &[]u8;
    fn typeStr(): &[]u8;
    fn osabiStr(): &[]u8;
    fn write(buf: []u8): !usize;
}

export fn ptToStr(pt: u32): &[]u8;
export class ByteRange {
    start: usize,
    end: usize,
    fn len(): usize;
    fn isEmpty(): bool;
}

export class AddrRange {
    start: u64,
    end: u64,
    fn len(): u64;
}

export class ProgramHeader32 {
    p_type: u32,
    p_offset: u32,
    p_vaddr: u32,
    p_paddr: u32,
    p_filesz: u32,
    p_memsz: u32,
    p_flags: u32,
    p_align: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !ProgramHeader32;
    fn toProgramHeader(): ProgramHeader;
}

export class ProgramHeader64 {
    p_type: u32,
    p_flags: u32,
    p_offset: u64,
    p_vaddr: u64,
    p_paddr: u64,
    p_filesz: u64,
    p_memsz: u64,
    p_align: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !ProgramHeader64;
    fn toProgramHeader(): ProgramHeader;
}

export class ProgramHeader {
    p_type: u32,
    p_flags: u32,
    p_offset: u64,
    p_vaddr: u64,
    p_paddr: u64,
    p_filesz: u64,
    p_memsz: u64,
    p_align: u64,
    fn empty(): ProgramHeader;
    fn size(ctx: Ctx): usize;
    fn parseOne(bytes: &[]u8, offset: &mut usize, ctx: Ctx): !ProgramHeader;
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, count: usize, ctx: Ctx): !std.ArrayListUnmanaged(ProgramHeader);
    fn isExecutable(): bool;
    fn isRead(): bool;
    fn isWrite(): bool;
    fn typeStr(): &[]u8;
    fn fileRange(): ByteRange;
    fn vmRange(): AddrRange;
}

export fn phdrFlagsStr(flags: u32, buf: &mut [3]u8): &[]u8;
export fn findSegmentForVaddr(phdrs: &[]ProgramHeader, vaddr: u64): ProgramHeader?;
export fn findSegmentForOffset(phdrs: &[]ProgramHeader, file_off: u64): ProgramHeader?;
export fn fileOffsetToVaddr(phdrs: &[]ProgramHeader, file_off: u64): u64?;
export fn sectionInSegment(sh: SectionHeader, ph: ProgramHeader): bool;
export fn totalLoadVmSize(phdrs: &[]ProgramHeader): u64;
export fn countPhdrsByType(phdrs: &[]ProgramHeader, p_type: u32): usize;
export fn shtToStr(sht: u32): &[]u8;
export class SectionHeader32 {
    sh_name: u32,
    sh_type: u32,
    sh_flags: u32,
    sh_addr: u32,
    sh_offset: u32,
    sh_size: u32,
    sh_link: u32,
    sh_info: u32,
    sh_addralign: u32,
    sh_entsize: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !SectionHeader32;
    fn toSectionHeader(): SectionHeader;
}

export class SectionHeader64 {
    sh_name: u32,
    sh_type: u32,
    sh_flags: u64,
    sh_addr: u64,
    sh_offset: u64,
    sh_size: u64,
    sh_link: u32,
    sh_info: u32,
    sh_addralign: u64,
    sh_entsize: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !SectionHeader64;
    fn toSectionHeader(): SectionHeader;
}

export class SectionHeader {
    sh_name: usize,
    sh_type: u32,
    sh_flags: u64,
    sh_addr: u64,
    sh_offset: u64,
    sh_size: u64,
    sh_link: u32,
    sh_info: u32,
    sh_addralign: u64,
    sh_entsize: u64,
    fn empty(): SectionHeader;
    fn size(ctx: Ctx): usize;
    fn parseOne(bytes: &[]u8, offset: &mut usize, ctx: Ctx): !SectionHeader;
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, count: usize, ctx: Ctx): !std.ArrayListUnmanaged(SectionHeader);
    fn isAlloc(): bool;
    fn isExecutable(): bool;
    fn isWritable(): bool;
    fn isCompressed(): bool;
    fn typeStr(): &[]u8;
    fn fileRange(): ByteRange?;
    fn vmRange(): AddrRange;
    fn checkSize(file_len: usize): !void;
}

export fn shdrFlagsStr(flags: u64, buf: &mut [12]u8): &[]u8;
export fn findSectionByVaddr(shdrs: &[]SectionHeader, vaddr: u64): usize?;
export fn findSectionByType(shdrs: &[]SectionHeader, sh_type: u32): usize?;
export fn countSectionsByType(shdrs: &[]SectionHeader, sh_type: u32): usize;
export fn totalAllocSectionSize(shdrs: &[]SectionHeader): u64;
export fn stBind(info: u8): u8;
export fn stType(info: u8): u8;
export fn stInfo(bind: u8, typ: u8): u8;
export fn stVisibility(other: u8): u8;
export fn bindToStr(bind: u8): &[]u8;
export fn typeToStr(typ: u8): &[]u8;
export fn visibilityToStr(vis: u8): &[]u8;
export class Sym32 {
    st_name: u32,
    st_value: u32,
    st_size: u32,
    st_info: u8,
    st_other: u8,
    st_shndx: u16,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Sym32;
    fn toSym(): Sym;
}

export class Sym64 {
    st_name: u32,
    st_info: u8,
    st_other: u8,
    st_shndx: u16,
    st_value: u64,
    st_size: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Sym64;
    fn toSym(): Sym;
}

export class Sym {
    st_name: usize,
    st_info: u8,
    st_other: u8,
    st_shndx: usize,
    st_value: u64,
    st_size: u64,
    fn empty(): Sym;
    fn size(ctx: Ctx): usize;
    fn parseOne(bytes: &[]u8, offset: &mut usize, ctx: Ctx): !Sym;
    fn bind(): u8;
    fn symType(): u8;
    fn visibility(): u8;
    fn isFunction(): bool;
    fn isImport(): bool;
    fn isExport(): bool;
    fn bindStr(): &[]u8;
    fn typeStr(): &[]u8;
    fn visibilityStr(): &[]u8;
}

export class Symtab {
    bytes: &[]u8,
    count: usize,
    ctx: Ctx,
    fn empty(ctx: Ctx): Symtab;
    fn parse(bytes: &[]u8, offset: usize, count: usize, ctx: Ctx): !Symtab;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): Sym?;
    fn toVec(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(Sym);
}

export class NamedElfSym {
    index: usize,
    name: &[]u8,
    sym: Sym,
}

export fn findElfSymbolByName(symtab: Symtab, strtab: Strtab, name: &[]u8): NamedElfSym?;
export fn findElfSymbolByAddr(symtab: Symtab, strtab: Strtab, addr: u64): NamedElfSym?;
export fn countElfFunctions(symtab: Symtab): usize;
export fn countElfExports(symtab: Symtab): usize;
export fn countElfImports(symtab: Symtab): usize;
export fn collectElfExportNames(allocator: std.mem.Allocator, symtab: Symtab, strtab: Strtab): !std.ArrayListUnmanaged([]const u8);
export fn collectElfImportNames(allocator: std.mem.Allocator, symtab: Symtab, strtab: Strtab): !std.ArrayListUnmanaged([]const u8);
export fn tagToStr(tag: u64): &[]u8;
export class Dyn32 {
    d_tag: u32,
    d_val: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Dyn32;
    fn toDyn(): Dyn;
}

export class Dyn64 {
    d_tag: u64,
    d_val: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Dyn64;
    fn toDyn(): Dyn;
}

export class Dyn {
    d_tag: u64,
    d_val: u64,
    fn size(ctx: Ctx): usize;
    fn parseOne(bytes: &[]u8, offset: &mut usize, ctx: Ctx): !Dyn;
    fn tagStr(): &[]u8;
}

export fn vmToOffset(addr: u64, phdrs: &[]ProgramHeader): usize?;
export class DynamicInfo {
    rela: usize,
    relasz: usize,
    relaent: usize,
    relacount: usize,
    rel: usize,
    relsz: usize,
    relent: usize,
    relcount: usize,
    relr: usize,
    relrsz: usize,
    relrent: usize,
    gnu_hash: usize?,
    hash: usize?,
    strtab: usize,
    strsz: usize,
    symtab: usize,
    syment: usize,
    pltgot: usize,
    pltrelsz: usize,
    pltrel: u64,
    jmprel: usize,
    verneed: u64,
    verneednum: u64,
    verdef: u64,
    verdefnum: u64,
    versym: u64,
    init_addr: usize,
    fini_addr: usize,
    init_array: usize,
    init_arraysz: usize,
    fini_array: usize,
    fini_arraysz: usize,
    needed_count: usize,
    flags: u64,
    flags_1: u64,
    soname: usize,
    rpath_count: usize,
    runpath_count: usize,
    textrel: bool,
    fn empty(): DynamicInfo;
    fn init(dyns: &[]Dyn, phdrs: &[]ProgramHeader): DynamicInfo;
    fn isPie(): bool;
}

export class Dynamic {
    dyns: std.ArrayListUnmanaged(Dyn),
    info: DynamicInfo,
    allocator: std.mem.Allocator,
    fn deinit(_: auto);
    fn parseFromPhdrs(allocator: std.mem.Allocator, bytes: &[]u8, phdrs: &[]ProgramHeader, ctx: Ctx): !Dynamic?;
    fn parseFromShdrs(allocator: std.mem.Allocator, bytes: &[]u8, shdrs: &[]SectionHeader, phdrs: &[]ProgramHeader, ctx: Ctx): !Dynamic?;
    fn getLibraries(allocator: std.mem.Allocator, dynstrtab: Strtab): !std.ArrayListUnmanaged([]const u8);
    fn getRpaths(allocator: std.mem.Allocator, dynstrtab: Strtab): !std.ArrayListUnmanaged([]const u8);
    fn getRunpaths(allocator: std.mem.Allocator, dynstrtab: Strtab): !std.ArrayListUnmanaged([]const u8);
}

export fn rSym32(info: u32): u32;
export fn rType32(info: u32): u32;
export fn rInfo32(sym: u32, typ: u32): u32;
export fn rSym64(info: u64): u32;
export fn rType64(info: u64): u32;
export fn rInfo64(sym: u64, typ: u64): u64;
export class Rel32 {
    r_offset: u32,
    r_info: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Rel32;
    fn toReloc(): Reloc;
}

export class Rela32 {
    r_offset: u32,
    r_info: u32,
    r_addend: i32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Rela32;
    fn toReloc(): Reloc;
}

export class Rel64 {
    r_offset: u64,
    r_info: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Rel64;
    fn toReloc(): Reloc;
}

export class Rela64 {
    r_offset: u64,
    r_info: u64,
    r_addend: i64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Rela64;
    fn toReloc(): Reloc;
}

export class Reloc {
    r_offset: u64,
    r_addend: i64?,
    r_sym: usize,
    r_type: u32,
    fn size(is_rela: bool, ctx: Ctx): usize;
    fn parseOne(bytes: &[]u8, offset: &mut usize, is_rela: bool, ctx: Ctx): !Reloc;
    fn isRela(): bool;
    fn typeStr(machine: u16): &[]u8;
}

export class RelocSection {
    bytes: &[]u8,
    count: usize,
    is_rela: bool,
    ctx: Ctx,
    fn empty(ctx: Ctx): RelocSection;
    fn parse(bytes: &[]u8, offset: usize, size_bytes: usize, is_rela: bool, ctx: Ctx): !RelocSection;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(index: usize): Reloc?;
    fn toVec(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(Reloc);
}

export fn parseRelr(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, size_bytes: usize, ctx: Ctx): !std.ArrayListUnmanaged(u64);
export fn isRelativeReloc(r_type: u32, machine: u16): bool;
export fn isIrelativeReloc(r_type: u32, machine: u16): bool;
export fn isJumpSlotReloc(r_type: u32, machine: u16): bool;
export fn isGlobDatReloc(r_type: u32, machine: u16): bool;
export fn isCopyReloc(r_type: u32, machine: u16): bool;
export fn formatRelocSummary(r: Reloc, machine: u16, sym_name: &[]u8, buf: []u8): !&[]u8;
export fn noteTypeToStr(n_type: u32): &[]u8;
export class Nhdr32 {
    n_namesz: u32,
    n_descsz: u32,
    n_type: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Nhdr32;
}

export class Nhdr64 {
    n_namesz: u32,
    n_descsz: u32,
    n_type: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Nhdr64;
}

export class Note {
    n_type: u32,
    name: &[]u8,
    desc: &[]u8,
    fn typeStr(): &[]u8;
    fn nameWithoutNull(): &[]u8;
}

export class NoteIterator {
    data: &[]u8,
    offset: usize,
    alignment: usize,
    endian: Endian,
    fn init(data: &[]u8, alignment: usize, endian: Endian): NoteIterator;
    fn next(_: auto): !Note?;
}

export class GnuAbiTag {
    os: u32,
    major: u32,
    minor: u32,
    subminor: u32,
    fn parse(desc: &[]u8, endian: Endian): !GnuAbiTag;
}

export class GnuProperty {
    pr_type: u32,
    pr_datasz: u32,
    data: &[]u8,
}

export fn parseGnuProperties(allocator: std.mem.Allocator, desc: &[]u8, ctx: Ctx): !std.ArrayListUnmanaged(GnuProperty);
export class AuxvEntry {
    a_type: u64,
    a_val: u64,
    fn typeStr(): &[]u8;
}

export fn parseAuxv(allocator: std.mem.Allocator, desc: &[]u8, ctx: Ctx): !std.ArrayListUnmanaged(AuxvEntry);
export class MappedFileEntry {
    start: u64,
    end: u64,
    file_offset: u64,
    path: &[]u8,
}

export fn parseNtFile(allocator: std.mem.Allocator, desc: &[]u8, ctx: Ctx): !std.ArrayListUnmanaged(MappedFileEntry);
export fn gnuHash(symbol: &[]u8): u32;
export class GnuHashTable {
    nbuckets: u32,
    symindex: u32,
    bloom_size: u32,
    bloom_shift: u32,
    bytes: &[]u8,
    bloom_offset: usize,
    buckets_offset: usize,
    chains_offset: usize,
    ctx: Ctx,
    fn parse(bytes: &[]u8, offset: usize, ctx: Ctx): !GnuHashTable;
    fn checkBloom(hash_val: u32): bool;
    fn find(symbol: &[]u8, dynsyms: Symtab, dynstrtab: Strtab): Sym?;
}

export fn elfHash(symbol: &[]u8): u32;
export class SysvHashTable {
    nbucket: u32,
    nchain: u32,
    bytes: &[]u8,
    buckets_offset: usize,
    chains_offset: usize,
    endian: Endian,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !SysvHashTable;
    fn find(symbol: &[]u8, dynsyms: Symtab, dynstrtab: Strtab): Sym?;
}

export class SectionGroup {
    flags: u32,
    section_indices: std.ArrayListUnmanaged(u32),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, size_bytes: usize, endian: Endian): !SectionGroup;
    fn deinit(_: auto);
    fn isComdat(): bool;
}

export class SymtabShndxSection {
    bytes: &[]u8,
    count: usize,
    endian: Endian,
    fn parse(bytes: &[]u8, offset: usize, size_bytes: usize, endian: Endian): !SymtabShndxSection;
    fn get(sym_index: usize): u32?;
}

export class Versym {
    vs_val: u16,
    fn isLocal(): bool;
    fn isGlobal(): bool;
    fn isHidden(): bool;
    fn version(): u16;
}

export class VersymSection {
    bytes: &[]u8,
    count: usize,
    endian: Endian,
    fn parse(bytes: &[]u8, offset: usize, size_bytes: usize, ctx: Ctx): !VersymSection;
    fn len(): usize;
    fn isEmpty(): bool;
    fn getAt(index: usize): Versym?;
}

export class Verdaux {
    vda_name: u32,
    vda_next: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Verdaux;
}

export class Verdef {
    vd_version: u16,
    vd_flags: u16,
    vd_ndx: u16,
    vd_cnt: u16,
    vd_hash: u32,
    vd_aux: u32,
    vd_next: u32,
    aux_entries: std.ArrayListUnmanaged(Verdaux),
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isBase(): bool;
    fn isWeak(): bool;
}

export class VerdefSection {
    defs: std.ArrayListUnmanaged(Verdef),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, count: usize, ctx: Ctx): !VerdefSection;
    fn deinit(_: auto);
    fn len(): usize;
}

export class Vernaux {
    vna_hash: u32,
    vna_flags: u16,
    vna_other: u16,
    vna_name: u32,
    vna_next: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Vernaux;
    fn version(): u16;
    fn isHidden(): bool;
}

export class Verneed {
    vn_version: u16,
    vn_cnt: u16,
    vn_file: u32,
    vn_aux: u32,
    vn_next: u32,
    aux_entries: std.ArrayListUnmanaged(Vernaux),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class VerneedSection {
    needs: std.ArrayListUnmanaged(Verneed),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, count: usize, ctx: Ctx): !VerneedSection;
    fn deinit(_: auto);
    fn len(): usize;
}

export class CompressionHeader32 {
    ch_type: u32,
    ch_size: u32,
    ch_addralign: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !CompressionHeader32;
    fn toCompressionHeader(): CompressionHeader;
}

export class CompressionHeader64 {
    ch_type: u32,
    ch_reserved: u32,
    ch_size: u64,
    ch_addralign: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !CompressionHeader64;
    fn toCompressionHeader(): CompressionHeader;
}

export class CompressionHeader {
    ch_type: u32,
    ch_size: u64,
    ch_addralign: u64,
    fn size(ctx: Ctx): usize;
    fn parse(bytes: &[]u8, offset: usize, ctx: Ctx): !CompressionHeader;
    fn typeStr(): &[]u8;
}

export class ElfBuildAttribute {
    tag: u64,
    value: ElfAttrValue,
}

export class ElfBuildAttributes {
    vendor_name: &[]u8,
    attributes: std.ArrayListUnmanaged(ElfBuildAttribute),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, endian: Endian): !ElfBuildAttributes;
    fn deinit(_: auto);
}

export fn riscvFloatAbiStr(flags: u32): &[]u8;
export fn armEabiVersion(flags: u32): u8;
export class UserRegsX86_64 {
    r15: u64,
    r14: u64,
    r13: u64,
    r12: u64,
    rbp: u64,
    rbx: u64,
    r11: u64,
    r10: u64,
    r9: u64,
    r8: u64,
    rax: u64,
    rcx: u64,
    rdx: u64,
    rsi: u64,
    rdi: u64,
    orig_rax: u64,
    rip: u64,
    cs: u64,
    eflags: u64,
    rsp: u64,
    ss: u64,
    fs_base: u64,
    gs_base: u64,
    ds: u64,
    es: u64,
    fs: u64,
    gs: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !UserRegsX86_64;
}

export class UserRegsAArch64 {
    regs: [31]u64,
    sp: u64,
    pc: u64,
    pstate: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !UserRegsAArch64;
}

export class PrStatusX86_64 {
    pr_info: ElfSigInfo,
    pr_cursig: i16,
    pr_sigpend: u64,
    pr_sighold: u64,
    pr_pid: i32,
    pr_ppid: i32,
    pr_pgrp: i32,
    pr_sid: i32,
    pr_utime: TimeVal64,
    pr_stime: TimeVal64,
    pr_cutime: TimeVal64,
    pr_cstime: TimeVal64,
    pr_reg: UserRegsX86_64,
    pr_fpvalid: i32,
    fn parse(bytes: &[]u8, endian: Endian): !PrStatusX86_64;
}

export class PrPsInfo64 {
    pr_state: u8,
    pr_sname: u8,
    pr_zomb: u8,
    pr_nice: i8,
    pr_flag: u64,
    pr_uid: u32,
    pr_gid: u32,
    pr_pid: i32,
    pr_ppid: i32,
    pr_pgrp: i32,
    pr_sid: i32,
    pr_fname: [16]u8,
    pr_psargs: [80]u8,
    fn parse(bytes: &[]u8, endian: Endian): !PrPsInfo64;
    fn fnameStr(_: auto): &[]u8;
    fn psargsStr(_: auto): &[]u8;
}

export fn readEhPointer(bytes: &[]u8, offset: &mut usize, enc: u8, base_addr: u64, is_64: bool, endian: Endian): !u64?;
export class GnuDebugLink {
    filename: &[]u8,
    crc32: u32,
    fn parse(bytes: &[]u8, endian: Endian): !GnuDebugLink;
}

export class GnuDebugAltLink {
    filename: &[]u8,
    build_id: &[]u8,
    fn parse(bytes: &[]u8): !GnuDebugAltLink;
}

export class EhFrameHdr {
    version: u8,
    eh_frame_ptr_enc: u8,
    fde_count_enc: u8,
    table_enc: u8,
    eh_frame_ptr: u64?,
    fde_count: u64?,
    table_offset: usize,
    fn parse(bytes: &[]u8, hdr_vaddr: u64, is_64: bool, endian: Endian): !EhFrameHdr;
}

export fn pwriteProgramHeader(buf: []u8, offset: usize, ph: ProgramHeader, ctx: Ctx): !usize;
export fn pwriteSectionHeader(buf: []u8, offset: usize, sh: SectionHeader, ctx: Ctx): !usize;
export fn pwriteSym(buf: []u8, offset: usize, sym: Sym, ctx: Ctx): !usize;
export fn pwriteDyn(buf: []u8, offset: usize, d: Dyn, ctx: Ctx): !usize;
export fn pwriteReloc(buf: []u8, offset: usize, r: Reloc, ctx: Ctx): !usize;
export fn formatElfHeaderSummary(hdr: Header, buf: []u8): !&[]u8;
export fn formatPhdrSummary(ph: ProgramHeader, buf: []u8): !&[]u8;
export fn formatShdrSummary(sh: SectionHeader, name: &[]u8, buf: []u8): !&[]u8;
export fn formatSymSummary(sym: Sym, name: &[]u8, buf: []u8): !&[]u8;
export fn formatDynSummary(d: Dyn, buf: []u8): !&[]u8;
export class ElfSectionSpec {
    name: &[]u8,
    sh_type: u32,
    sh_flags: u64,
    sh_addr: u64,
    sh_link: u32,
    sh_info: u32,
    sh_addralign: u64,
    sh_entsize: u64,
    data: &[]u8,
}

export class ElfBuilder {
    ctx: Ctx,
    e_type: u16,
    e_machine: u16,
    e_entry: u64,
    e_flags: u32,
    phdrs: std.ArrayListUnmanaged(ProgramHeader),
    sections: std.ArrayListUnmanaged(ElfSectionSpec),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, ctx: Ctx, e_type: u16, e_machine: u16): ElfBuilder;
    fn deinit(_: auto);
    fn setEntry(_: auto, entry: u64);
    fn setFlags(_: auto, flags: u32);
    fn addPhdr(_: auto, ph: ProgramHeader): !void;
    fn addSection(_: auto, spec: ElfSectionSpec): !void;
    fn build(allocator: std.mem.Allocator): ![]u8;
}

export class ShdrRelocEntry {
    shdr_index: usize,
    relocs: RelocSection,
}

export class Elf {
    header: Header,
    program_headers: std.ArrayListUnmanaged(ProgramHeader),
    section_headers: std.ArrayListUnmanaged(SectionHeader),
    shdr_strtab: Strtab,
    dynamic: Dynamic?,
    dynsyms: Symtab,
    dynstrtab: Strtab,
    syms: Symtab,
    strtab: Strtab,
    dynrelas: RelocSection,
    dynrels: RelocSection,
    pltrelocs: RelocSection,
    shdr_relocs: std.ArrayListUnmanaged(ShdrRelocEntry),
    relr_addrs: std.ArrayListUnmanaged(u64),
    soname: (&[]u8)?,
    interpreter: (&[]u8)?,
    libraries: std.ArrayListUnmanaged([]const u8),
    is_64: bool,
    is_lib: bool,
    entry: u64,
    little_endian: bool,
    versym: VersymSection?,
    verdef: VerdefSection?,
    verneed: VerneedSection?,
    rpaths: std.ArrayListUnmanaged([]const u8),
    runpaths: std.ArrayListUnmanaged([]const u8),
    allocator: std.mem.Allocator,
    fn parseHeader(bytes: &[]u8): !Header;
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !Elf;
    fn parseWithOpts(allocator: std.mem.Allocator, bytes: &[]u8, opts: ParseOptions): !Elf;
    fn parseFromHeader(allocator: std.mem.Allocator, header: Header, bytes: &[]u8, opts: ParseOptions): !Elf;
    fn deinit(_: auto);
    fn iterNotes(bytes: &[]u8): NoteIterator?;
    fn sectionByName(name: &[]u8): SectionHeader?;
}

export fn platformToStr(platform: u32): &[]u8;
export fn sectionTypeToStr(flags: u32): &[]u8;
export class CpuArchPair {
    cputype: CpuType,
    cpusubtype: CpuSubType,
}

export fn getArchFromFlag(name: &[]u8): CpuArchPair?;
export fn getArchNameFromTypes(cputype: CpuType, cpusubtype: CpuSubType): (&[]u8)?;
export fn filetypeToStr(filetype: u32): &[]u8;
export fn flagToStr(flag: u32): &[]u8;
export class MachHeader32 {
    magic: u32,
    cputype: CpuType,
    cpusubtype: CpuSubType,
    filetype: u32,
    ncmds: u32,
    sizeofcmds: u32,
    flags: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !MachHeader32;
    fn toHeader(): MachHeader;
}

export class MachHeader64 {
    magic: u32,
    cputype: CpuType,
    cpusubtype: CpuSubType,
    filetype: u32,
    ncmds: u32,
    sizeofcmds: u32,
    flags: u32,
    reserved: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !MachHeader64;
    fn toHeader(): MachHeader;
}

export class MachHeader {
    magic: u32,
    cputype: CpuType,
    cpusubtype: CpuSubType,
    filetype: u32,
    ncmds: u32,
    sizeofcmds: u32,
    flags: u32,
    reserved: u32,
    fn parseCtx(bytes: &[]u8, offset: usize): !Ctx;
    fn parse(bytes: &[]u8, offset: usize): !MachHeader;
    fn size(context: Ctx): usize;
    fn is64(): bool;
    fn isLittleEndian(): bool;
    fn cpuType(): CpuType;
    fn cpuSubType(): CpuSubType;
    fn cpuCaps(): u32;
    fn filetypeStr(): &[]u8;
    fn isPie(): bool;
}

export fn cmdToStr(cmd: u32): &[]u8;
export class SegmentCommand32 {
    cmd: u32,
    cmdsize: u32,
    segname: [16]u8,
    vmaddr: u32,
    vmsize: u32,
    fileoff: u32,
    filesize: u32,
    maxprot: u32,
    initprot: u32,
    nsects: u32,
    flags: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !SegmentCommand32;
}

export class SegmentCommand64 {
    cmd: u32,
    cmdsize: u32,
    segname: [16]u8,
    vmaddr: u64,
    vmsize: u64,
    fileoff: u64,
    filesize: u64,
    maxprot: u32,
    initprot: u32,
    nsects: u32,
    flags: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !SegmentCommand64;
}

export class Dylib {
    name: u32,
    timestamp: u32,
    current_version: u32,
    compatibility_version: u32,
}

export class DylibCommand {
    cmd: u32,
    cmdsize: u32,
    dylib: Dylib,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !DylibCommand;
}

export class SymtabCommand {
    cmd: u32,
    cmdsize: u32,
    symoff: u32,
    nsyms: u32,
    stroff: u32,
    strsize: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !SymtabCommand;
}

export class DysymtabCommand {
    cmd: u32,
    cmdsize: u32,
    ilocalsym: u32,
    nlocalsym: u32,
    iextdefsym: u32,
    nextdefsym: u32,
    iundefsym: u32,
    nundefsym: u32,
    tocoff: u32,
    ntoc: u32,
    modtaboff: u32,
    nmodtab: u32,
    extrefsymoff: u32,
    nextrefsyms: u32,
    indirectsymoff: u32,
    nindirectsyms: u32,
    extreloff: u32,
    nextrel: u32,
    locreloff: u32,
    nlocrel: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !DysymtabCommand;
}

export class UuidCommand {
    cmd: u32,
    cmdsize: u32,
    uuid: [16]u8,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !UuidCommand;
}

export class RpathCommand {
    cmd: u32,
    cmdsize: u32,
    path: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !RpathCommand;
}

export class BuildVersionCommand {
    cmd: u32,
    cmdsize: u32,
    platform: u32,
    minos: u32,
    sdk: u32,
    ntools: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !BuildVersionCommand;
}

export class EntryPointCommand {
    cmd: u32,
    cmdsize: u32,
    entryoff: u64,
    stacksize: u64,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !EntryPointCommand;
}

export class DyldInfoCommand {
    cmd: u32,
    cmdsize: u32,
    rebase_off: u32,
    rebase_size: u32,
    bind_off: u32,
    bind_size: u32,
    weak_bind_off: u32,
    weak_bind_size: u32,
    lazy_bind_off: u32,
    lazy_bind_size: u32,
    export_off: u32,
    export_size: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !DyldInfoCommand;
}

export class LinkeditDataCommand {
    cmd: u32,
    cmdsize: u32,
    dataoff: u32,
    datasize: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !LinkeditDataCommand;
}

export union CommandVariant {
    Segment32: SegmentCommand32,
    Segment64: SegmentCommand64,
    Symtab: SymtabCommand,
    Dysymtab: DysymtabCommand,
    LoadDylib: DylibCommand,
    IdDylib: DylibCommand,
    LoadWeakDylib: DylibCommand,
    ReexportDylib: DylibCommand,
    LoadUpwardDylib: DylibCommand,
    LazyLoadDylib: DylibCommand,
    LoadDylinker: DylinkerCommand,
    IdDylinker: DylinkerCommand,
    DyldEnvironment: DylinkerCommand,
    Uuid: UuidCommand,
    Rpath: RpathCommand,
    VersionMinMacosx: VersionMinCommand,
    VersionMinIphoneos: VersionMinCommand,
    VersionMinTvos: VersionMinCommand,
    VersionMinWatchos: VersionMinCommand,
    BuildVersion: BuildVersionCommand,
    SourceVersion: SourceVersionCommand,
    Main: EntryPointCommand,
    DyldInfo: DyldInfoCommand,
    DyldInfoOnly: DyldInfoCommand,
    CodeSignature: LinkeditDataCommand,
    SegmentSplitInfo: LinkeditDataCommand,
    FunctionStarts: LinkeditDataCommand,
    DataInCode: LinkeditDataCommand,
    DylibCodeSignDrs: LinkeditDataCommand,
    LinkerOptimizationHint: LinkeditDataCommand,
    DyldExportsTrie: LinkeditDataCommand,
    DyldChainedFixups: LinkeditDataCommand,
    EncryptionInfo32: EncryptionInfoCommand32,
    EncryptionInfo64: EncryptionInfoCommand64,
    Note: NoteCommand,
    Unimplemented: UnimplementedCommand,
}

export class LoadCommand {
    offset: usize,
    command: CommandVariant,
    cmd: u32,
    cmdsize: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !LoadCommand;
    fn nameStr(): &[]u8;
    fn readString(bytes: &[]u8, str_offset: u32): !&[]u8;
}

export class Section32 {
    sectname: [16]u8,
    segname: [16]u8,
    addr: u32,
    size: u32,
    offset: u32,
    align_val: u32,
    reloff: u32,
    nreloc: u32,
    flags: u32,
    reserved1: u32,
    reserved2: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Section32;
    fn toSection(): MachSection;
}

export class Section64 {
    sectname: [16]u8,
    segname: [16]u8,
    addr: u64,
    size: u64,
    offset: u32,
    align_val: u32,
    reloff: u32,
    nreloc: u32,
    flags: u32,
    reserved1: u32,
    reserved2: u32,
    reserved3: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Section64;
    fn toSection(): MachSection;
}

export class MachSection {
    sectname: [16]u8,
    segname: [16]u8,
    addr: u64,
    size: u64,
    offset: u32,
    align_val: u32,
    reloff: u32,
    nreloc: u32,
    flags: u32,
    reserved1: u32,
    reserved2: u32,
    reserved3: u32,
    fn name(_: auto): &[]u8;
    fn segName(_: auto): &[]u8;
    fn data(bytes: &[]u8): !&[]u8;
}

export class MachSegment {
    cmd: u32,
    cmdsize: u32,
    segname: [16]u8,
    vmaddr: u64,
    vmsize: u64,
    fileoff: u64,
    filesize: u64,
    maxprot: u32,
    initprot: u32,
    nsects: u32,
    flags: u32,
    sections_offset: usize,
    ctx: Ctx,
    fn from32(cmd: SegmentCommand32, cmd_offset: usize, ctx: Ctx): MachSegment;
    fn from64(cmd: SegmentCommand64, cmd_offset: usize, ctx: Ctx): MachSegment;
    fn name(_: auto): &[]u8;
    fn data(bytes: &[]u8): !&[]u8;
    fn sections(allocator: std.mem.Allocator, bytes: &[]u8): !std.ArrayListUnmanaged(MachSection);
}

export fn vmProtStr(prot: u32, buf: &mut [3]u8): &[]u8;
export fn machVmToFileOffset(segments: &[]MachSegment, vaddr: u64): usize?;
export fn machFileOffsetToVm(segments: &[]MachSegment, file_offset: u64): u64?;
export fn findMachSegmentByName(segments: []MachSegment, seg_name: &[]u8): MachSegment?;
export fn findMachSectionByName(allocator: std.mem.Allocator, bytes: &[]u8, segments: []MachSegment, seg_name: &[]u8, sect_name: &[]u8): !MachSection?;
export fn findMachSymbolByName(symbols: MachSymbols, name: &[]u8): NamedNlist?;
export fn countExternalMachSymbols(symbols: MachSymbols): usize;
export fn countUndefinedMachSymbols(symbols: MachSymbols): usize;
export class Nlist32 {
    n_strx: u32,
    n_type: u8,
    n_sect: u8,
    n_desc: u16,
    n_value: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Nlist32;
    fn toNlist(): Nlist;
}

export class Nlist64 {
    n_strx: u32,
    n_type: u8,
    n_sect: u8,
    n_desc: u16,
    n_value: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !Nlist64;
    fn toNlist(): Nlist;
}

export class Nlist {
    n_strx: usize,
    n_type: u8,
    n_sect: usize,
    n_desc: u16,
    n_value: u64,
    fn size(ctx: Ctx): usize;
    fn parseOne(bytes: &[]u8, offset: &mut usize, ctx: Ctx): !Nlist;
    fn isGlobal(): bool;
    fn isStab(): bool;
    fn isUndefined(): bool;
    fn getType(): u8;
    fn typeStr(): &[]u8;
    fn isWeak(): bool;
}

export class NamedNlist {
    name: &[]u8,
    nlist: Nlist,
}

export class MachSymbols {
    data: &[]u8,
    strtab: Strtab,
    nsyms: usize,
    ctx: Ctx,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, symoff: usize, nsyms: usize, stroff: usize, strsize: usize, ctx: Ctx): !MachSymbols;
    fn deinit(_: auto);
    fn len(): usize;
    fn get(index: usize): NamedNlist?;
}

export class RelocationInfo {
    r_address: i32,
    r_info: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !RelocationInfo;
    fn isScattered(): bool;
    fn rSymbolnum(): usize;
    fn rPcrel(): u8;
    fn rLength(): u8;
    fn rExtern(): u8;
    fn rType(): u8;
    fn isExtern(): bool;
    fn isPic(): bool;
}

export class MachRelocationIterator {
    data: &[]u8,
    count: usize,
    index: usize,
    endian: Endian,
    fn init(bytes: &[]u8, reloff: usize, nreloc: usize, endian: Endian): !MachRelocationIterator;
    fn next(_: auto): !RelocationInfo?;
}

export fn machRelocToStr(r_type: u8, cputype: CpuType): &[]u8;
export class FatHeader {
    magic: u32,
    nfat_arch: u32,
    fn parse(bytes: &[]u8): !FatHeader;
    fn is64(): bool;
}

export class FatArch32 {
    cputype: CpuType,
    cpusubtype: CpuSubType,
    offset: u32,
    size: u32,
    align_val: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !FatArch32;
    fn toFatArch(): FatArch;
}

export class FatArch64 {
    cputype: CpuType,
    cpusubtype: CpuSubType,
    offset: u64,
    size: u64,
    align_val: u32,
    reserved: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !FatArch64;
    fn toFatArch(): FatArch;
}

export class FatArch {
    cputype: CpuType,
    cpusubtype: CpuSubType,
    offset: u64,
    size: u64,
    align_val: u32,
    fn slice(bytes: &[]u8): !&[]u8;
}

export class MultiArch {
    data: &[]u8,
    header: FatHeader,
    arches: std.ArrayListUnmanaged(FatArch),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !MultiArch;
    fn deinit(_: auto);
    fn len(): usize;
    fn findCputype(cputype: CpuType): FatArch?;
}

export fn opcodeToStr(opcode: Opcode): &[]u8;
export enum ExportKind {
    Regular,
    ThreadLocal,
    Absolute
}

export class MachExport {
    name: []u8,
    offset: u64,
    flags: u64,
    kind: ExportKind,
    is_weak: bool,
    is_reexport: bool,
    reexport_dylib_ordinal: u64,
    stub_resolver: u64,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn parseExports(allocator: std.mem.Allocator, bytes: &[]u8, export_off: usize, export_size: usize): !std.ArrayListUnmanaged(MachExport);
export class MachImport {
    name: &[]u8,
    dylib: &[]u8,
    is_lazy: bool,
    offset: u64,
    size: usize,
    address: u64,
    addend: i64,
    is_weak: bool,
}

export fn parseBindOpcodes(allocator: std.mem.Allocator, bytes: &[]u8, bind_off: usize, bind_size: usize, segments: &[]MachSegment, libs: &[]&[]u8, is_lazy: bool, is_64: bool): !std.ArrayListUnmanaged(MachImport);
export class DyldChainedFixupsHeader {
    fixups_version: u32,
    starts_offset: u32,
    imports_offset: u32,
    symbols_offset: u32,
    imports_count: u32,
    imports_format: u32,
    symbols_format: u32,
    fn parse(bytes: &[]u8, offset: usize, endian: Endian): !DyldChainedFixupsHeader;
}

export class DyldChainedImport {
    lib_ordinal: i32,
    weak_import: bool,
    name_offset: u32,
    addend: i64,
    name: &[]u8,
}

export fn parseChainedImports(allocator: std.mem.Allocator, bytes: &[]u8, base_offset: usize, endian: Endian): !std.ArrayListUnmanaged(DyldChainedImport);
export fn parseFunctionStarts(allocator: std.mem.Allocator, bytes: &[]u8, dataoff: usize, datasize: usize, text_vmaddr: u64): !std.ArrayListUnmanaged(u64);
export class DataInCodeEntry {
    offset: u32,
    length: u16,
    kind: u16,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !DataInCodeEntry;
}

export fn parseDataInCode(allocator: std.mem.Allocator, bytes: &[]u8, dataoff: usize, datasize: usize, endian: Endian): !std.ArrayListUnmanaged(DataInCodeEntry);
export fn formatPackedVersion(ver: u32, buf: []u8): !&[]u8;
export fn parseUnixThreadEntry(bytes: &[]u8, cmd_offset: usize, cmdsize: usize, endian: Endian): !u64?;
export class RebaseEntry {
    segment_index: usize,
    segment_offset: u64,
    address: u64,
    file_offset: u64,
    rebase_type: u8,
}

export fn parseRebaseOpcodes(allocator: std.mem.Allocator, bytes: &[]u8, rebase_off: usize, rebase_size: usize, segments: &[]MachSegment, is_64: bool): !std.ArrayListUnmanaged(RebaseEntry);
export fn pwriteMachHeader(buf: []u8, offset: usize, hdr: MachHeader, endian: Endian): !usize;
export fn pwriteFatHeader(buf: []u8, offset: usize, hdr: FatHeader): !usize;
export fn stabToStr(stab: u8): &[]u8;
export class CodeSignatureSuperBlob {
    magic: u32,
    length: u32,
    count: u32,
    blobs: std.ArrayListUnmanaged(BlobIndex),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): !CodeSignatureSuperBlob;
    fn deinit(_: auto);
}

export class CodeDirectoryHeader {
    magic: u32,
    length: u32,
    version: u32,
    flags: u32,
    hash_offset: u32,
    ident_offset: u32,
    n_special_slots: u32,
    n_code_slots: u32,
    code_limit: u32,
    hash_size: u8,
    hash_type: u8,
    platform: u8,
    page_size: u8,
    spare2: u32,
    identifier: &[]u8,
    fn parse(bytes: &[]u8, offset: usize): !CodeDirectoryHeader;
}

export class IndirectSymbolTable {
    bytes: &[]u8,
    count: usize,
    endian: Endian,
    fn parse(bytes: &[]u8, offset: usize, count: usize, endian: Endian): !IndirectSymbolTable;
    fn get(index: usize): u32?;
}

export class DyldCacheHeader {
    magic: [16]u8,
    mapping_offset: u32,
    mapping_count: u32,
    images_offset: u32,
    images_count: u32,
    dyld_base_address: u64,
    code_signature_offset: u64,
    code_signature_size: u64,
    slide_info_offset_unused: u64,
    slide_info_size_unused: u64,
    local_symbols_offset: u64,
    local_symbols_size: u64,
    uuid: [16]u8,
    fn parse(bytes: &[]u8): !DyldCacheHeader;
    fn archStr(_: auto): &[]u8;
}

export class DyldCacheMappingInfo {
    address: u64,
    size: u64,
    file_offset: u64,
    max_prot: u32,
    init_prot: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !DyldCacheMappingInfo;
    fn containsAddress(addr: u64): bool;
}

export class DyldCacheImageInfo {
    address: u64,
    mod_time: u64,
    inode: u64,
    path_file_offset: u32,
    pad: u32,
    path: &[]u8,
    fn parse(bytes: &[]u8, offset: &mut usize): !DyldCacheImageInfo;
}

export fn parseDyldCacheMappings(allocator: std.mem.Allocator, bytes: &[]u8, hdr: DyldCacheHeader): !std.ArrayListUnmanaged(DyldCacheMappingInfo);
export fn parseDyldCacheImages(allocator: std.mem.Allocator, bytes: &[]u8, hdr: DyldCacheHeader): !std.ArrayListUnmanaged(DyldCacheImageInfo);
export class MachX86ThreadState32 {
    eax: u32,
    ebx: u32,
    ecx: u32,
    edx: u32,
    edi: u32,
    esi: u32,
    ebp: u32,
    esp: u32,
    ss: u32,
    eflags: u32,
    eip: u32,
    cs: u32,
    ds: u32,
    es: u32,
    fs: u32,
    gs: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !MachX86ThreadState32;
}

export class MachX86ThreadState64 {
    rax: u64,
    rbx: u64,
    rcx: u64,
    rdx: u64,
    rdi: u64,
    rsi: u64,
    rbp: u64,
    rsp: u64,
    r8: u64,
    r9: u64,
    r10: u64,
    r11: u64,
    r12: u64,
    r13: u64,
    r14: u64,
    r15: u64,
    rip: u64,
    rflags: u64,
    cs: u64,
    fs: u64,
    gs: u64,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !MachX86ThreadState64;
}

export class MachArmThreadState64 {
    x: [29]u64,
    fp: u64,
    lr: u64,
    sp: u64,
    pc: u64,
    cpsr: u32,
    pad: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, endian: Endian): !MachArmThreadState64;
}

export union MachThreadState {
    X86_32: MachX86ThreadState32,
    X86_64: MachX86ThreadState64,
    Arm64: MachArmThreadState64,
    Unknown: u32,
}

export fn parseMachThreadState(bytes: &[]u8, offset: usize, endian: Endian): !MachThreadState;
export class MachSegmentSpec {
    name: &[]u8,
    vmaddr: u64,
    vmsize: u64,
    fileoff: u64,
    filesize: u64,
    maxprot: u32,
    initprot: u32,
}

export class MachOBuilder {
    is_64: bool,
    endian: Endian,
    cputype: CpuType,
    cpusubtype: CpuSubType,
    filetype: u32,
    flags: u32,
    segments: std.ArrayListUnmanaged(MachSegmentSpec),
    dylibs: std.ArrayListUnmanaged([]const u8),
    uuid: [16]u8?,
    entry_offset: u64?,
    allocator: std.mem.Allocator,
    fn init64(allocator: std.mem.Allocator): MachOBuilder;
    fn init32(allocator: std.mem.Allocator): MachOBuilder;
    fn deinit(_: auto);
    fn addSegment(_: auto, spec: MachSegmentSpec): !void;
    fn addDylib(_: auto, path: &[]u8): !void;
    fn setUuid(_: auto, uuid: [16]u8);
    fn setEntryOffset(_: auto, entryoff: u64);
    fn build(allocator: std.mem.Allocator): ![]u8;
}

export class FatSliceSpec {
    cputype: CpuType,
    cpusubtype: CpuSubType,
    data: &[]u8,
}

export fn buildFatMachO(allocator: std.mem.Allocator, slices: &[]FatSliceSpec): ![]u8;
export class MachO {
    header: MachHeader,
    load_commands: std.ArrayListUnmanaged(LoadCommand),
    segments: std.ArrayListUnmanaged(MachSegment),
    symbols: MachSymbols?,
    libs: std.ArrayListUnmanaged([]const u8),
    rpaths: std.ArrayListUnmanaged([]const u8),
    name: (&[]u8)?,
    is_64: bool,
    little_endian: bool,
    entry: u64,
    dyld_info: DyldInfoCommand?,
    exports_trie_off: u32,
    exports_trie_size: u32,
    uuid: [16]u8?,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): !MachO;
    fn parseWithOpts(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, opts: ParseOptions): !MachO;
    fn deinit(_: auto);
    fn exports(allocator: std.mem.Allocator, bytes: &[]u8): !std.ArrayListUnmanaged(MachExport);
    fn imports(allocator: std.mem.Allocator, bytes: &[]u8): !std.ArrayListUnmanaged(MachImport);
}

export union Mach {
    Fat: MultiArch,
    Binary: MachO,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !Mach;
    fn deinit(_: auto);
}

export fn isDll(characteristics: u16): bool;
export fn isExe(characteristics: u16): bool;
export fn characteristicToStr(flag: u16): &[]u8;
export fn hasAslr(dll_chars: u16): bool;
export fn hasNxCompat(dll_chars: u16): bool;
export fn hasGuardCf(dll_chars: u16): bool;
export fn dllCharacteristicToStr(flag: u16): &[]u8;
export fn subsystemToStr(sub: u16): &[]u8;
export class PeOptions {
    resolve_rva: bool,
    parse_attribute_certificates: bool,
    parse_tls_data: bool,
    parse_mode: ParseMode,
    fn defaultOptions(): PeOptions;
    fn permissive(): PeOptions;
    fn withResolveRva(resolve: bool): PeOptions;
    fn withParseMode(mode: ParseMode): PeOptions;
    fn isPermissive(): bool;
}

export fn isInRange(rva: usize, r1: usize, r2: usize): bool;
export fn alignDown(value: usize, alignment: usize): usize;
export fn alignUp(value: usize, alignment: usize): usize;
export fn findOffset(rva: usize, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): usize?;
export fn tryFindOffset(rva: usize, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !usize;
export fn parseRvaCStr(bytes: &[]u8, rva: usize, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !&[]u8;
export fn getDataAtRva(bytes: &[]u8, rva: usize, length: usize, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !&[]u8;
export fn machineToStr(machine: u16): &[]u8;
export class DosHeader {
    signature: u16,
    bytes_on_last_page: u16,
    pages_in_file: u16,
    relocations: u16,
    size_of_header_in_paragraphs: u16,
    minimum_extra_paragraphs_needed: u16,
    maximum_extra_paragraphs_needed: u16,
    initial_relative_ss: u16,
    initial_sp: u16,
    checksum: u16,
    initial_ip: u16,
    initial_relative_cs: u16,
    file_address_of_relocation_table: u16,
    overlay_number: u16,
    reserved: [4]u16,
    oem_id: u16,
    oem_information: u16,
    reserved2: [10]u16,
    pe_pointer: u32,
    fn parse(bytes: &[]u8): !DosHeader;
}

export class CoffHeader {
    machine: u16,
    number_of_sections: u16,
    time_date_stamp: u32,
    pointer_to_symbol_table: u32,
    number_of_symbols: u32,
    size_of_optional_header: u16,
    characteristics: u16,
    fn parse(bytes: &[]u8, offset: &mut usize): !CoffHeader;
    fn machineStr(): &[]u8;
}

export class PeHeader {
    dos_header: DosHeader,
    signature: u32,
    coff_header: CoffHeader,
    optional_header: OptionalHeader?,
    sections_offset: usize,
    fn parse(bytes: &[]u8): !PeHeader;
}

export class StandardFields {
    magic: u16,
    major_linker_version: u8,
    minor_linker_version: u8,
    size_of_code: u64,
    size_of_initialized_data: u64,
    size_of_uninitialized_data: u64,
    address_of_entry_point: u64,
    base_of_code: u64,
    base_of_data: u32,
    fn parse32(bytes: &[]u8, offset: &mut usize): !StandardFields;
    fn parse64(bytes: &[]u8, offset: &mut usize): !StandardFields;
}

export class WindowsFields {
    image_base: u64,
    section_alignment: u32,
    file_alignment: u32,
    major_operating_system_version: u16,
    minor_operating_system_version: u16,
    major_image_version: u16,
    minor_image_version: u16,
    major_subsystem_version: u16,
    minor_subsystem_version: u16,
    win32_version_value: u32,
    size_of_image: u32,
    size_of_headers: u32,
    check_sum: u32,
    subsystem: u16,
    dll_characteristics: u16,
    size_of_stack_reserve: u64,
    size_of_stack_commit: u64,
    size_of_heap_reserve: u64,
    size_of_heap_commit: u64,
    loader_flags: u32,
    number_of_rva_and_sizes: u32,
    fn parse32(bytes: &[]u8, offset: &mut usize): !WindowsFields;
    fn parse64(bytes: &[]u8, offset: &mut usize): !WindowsFields;
}

export class OptionalHeader {
    standard_fields: StandardFields,
    windows_fields: WindowsFields,
    data_directories: DataDirectories,
    fn parse(bytes: &[]u8, offset: &mut usize): !OptionalHeader;
    fn is64(): bool;
}

export class DataDirectory {
    virtual_address: u32,
    size: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !DataDirectory;
    fn isEmpty(): bool;
}

export class DataDirectories {
    data_directories: [NUM_DATA_DIRECTORIES]DataDirectory?,
    fn empty(): DataDirectories;
    fn parse(bytes: &[]u8, count: u32, offset: &mut usize): !DataDirectories;
    fn getExportTable(): DataDirectory?;
    fn getImportTable(): DataDirectory?;
    fn getResourceTable(): DataDirectory?;
    fn getExceptionTable(): DataDirectory?;
    fn getCertificateTable(): DataDirectory?;
    fn getBaseRelocationTable(): DataDirectory?;
    fn getDebugTable(): DataDirectory?;
    fn getTlsTable(): DataDirectory?;
    fn getLoadConfigTable(): DataDirectory?;
    fn getBoundImportTable(): DataDirectory?;
    fn getImportAddressTable(): DataDirectory?;
    fn getDelayImportDescriptor(): DataDirectory?;
    fn getClrRuntimeHeader(): DataDirectory?;
}

export class SectionTable {
    name: [8]u8,
    real_name: (&[]u8)?,
    virtual_size: u32,
    virtual_address: u32,
    size_of_raw_data: u32,
    pointer_to_raw_data: u32,
    pointer_to_relocations: u32,
    pointer_to_linenumbers: u32,
    number_of_relocations: u16,
    number_of_linenumbers: u16,
    characteristics: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, strtab: Strtab?): !SectionTable;
    fn parseAll(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, count: usize, strtab: Strtab?): !std.ArrayListUnmanaged(SectionTable);
    fn nameStr(_: auto): &[]u8;
    fn isExecutable(): bool;
    fn isReadable(): bool;
    fn isWritable(): bool;
    fn isDiscardable(): bool;
    fn data(bytes: &[]u8): !&[]u8;
}

export class ExportDirectoryTable {
    export_flags: u32,
    time_date_stamp: u32,
    major_version: u16,
    minor_version: u16,
    name_rva: u32,
    ordinal_base: u32,
    address_table_entries: u32,
    number_of_name_pointers: u32,
    export_address_table_rva: u32,
    name_pointer_rva: u32,
    ordinal_table_rva: u32,
    fn parse(bytes: &[]u8, offset: usize): !ExportDirectoryTable;
}

export union Reexport {
    DllName: struct { export_name: []const u8, lib: []const u8 },
    DllOrdinal: struct { ordinal: usize, lib: []const u8 },
    fn parse(forwarder: &[]u8): Reexport;
}

export class PeExport {
    name: (&[]u8)?,
    offset: usize?,
    rva: usize,
    size: usize,
    ordinal: u32,
    reexport: Reexport?,
}

export class ExportData {
    name: &[]u8,
    export_directory_table: ExportDirectoryTable,
    export_address_table: std.ArrayListUnmanaged(u32),
    export_name_pointer_table: std.ArrayListUnmanaged(u32),
    export_ordinal_table: std.ArrayListUnmanaged(u16),
    exports: std.ArrayListUnmanaged(PeExport),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !ExportData;
    fn deinit(_: auto);
}

export class ImportDirectoryEntry {
    import_lookup_table_rva: u32,
    date_time_stamp: u32,
    forwarder_chain: u32,
    name_rva: u32,
    import_address_table_rva: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !ImportDirectoryEntry;
    fn isNull(): bool;
}

export class HintNameTableEntry {
    hint: u16,
    name: &[]u8,
    fn parse(bytes: &[]u8, offset: usize): !HintNameTableEntry;
}

export union ImportLookupTableEntry {
    OrdinalNumber: u16,
    HintName: HintNameTableEntry,
}

export class PeImport {
    name: &[]u8,
    dll: &[]u8,
    ordinal: u16,
    offset: usize,
    rva: usize,
    size: usize,
    is_ordinal: bool,
}

export class SyntheticImportDirectoryEntry {
    import_directory_entry: ImportDirectoryEntry,
    name: &[]u8,
    lookup_table: std.ArrayListUnmanaged(ImportLookupTableEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class DelayLoadImportDirectoryEntry {
    attributes: u32,
    dll_name_rva: u32,
    module_handle_rva: u32,
    import_address_table_rva: u32,
    import_name_table_rva: u32,
    bound_import_address_table_rva: u32,
    unload_information_table_rva: u32,
    time_date_stamp: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !DelayLoadImportDirectoryEntry;
    fn isNull(): bool;
}

export class ImportData {
    import_data: std.ArrayListUnmanaged(SyntheticImportDirectoryEntry),
    imports: std.ArrayListUnmanaged(PeImport),
    libraries: std.ArrayListUnmanaged([]const u8),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, is_64: bool, opts: PeOptions): !ImportData;
    fn deinit(_: auto);
}

export fn vaToRva(va: u64, image_base: u64): usize?;
export fn rvaToVa(rva: usize, image_base: u64): u64;
export fn rvaToSectionIndex(rva: usize, sections: &[]SectionTable): usize?;
export fn offsetToRva(file_offset: usize, sections: &[]SectionTable): usize?;
export fn findExportByName(ed: ExportData, name: &[]u8): PeExport?;
export fn findExportByOrdinal(ed: ExportData, ordinal: u32): PeExport?;
export fn findImportByName(imp: ImportData, name: &[]u8): PeImport?;
export fn countImportsByDll(imp: ImportData, dll_name: &[]u8): usize;
export fn baseRelocTypeToStr(typ: u16): &[]u8;
export class CoffRelocation {
    virtual_address: u32,
    symbol_table_index: u32,
    typ: u16,
    fn parse(bytes: &[]u8, offset: &mut usize): !CoffRelocation;
}

export class BaseRelocationEntry {
    typ: u16,
    offset: u16,
    fn fromWord(word: u16): BaseRelocationEntry;
    fn typeStr(): &[]u8;
}

export class BaseRelocationBlock {
    page_rva: u32,
    block_size: u32,
    entries: std.ArrayListUnmanaged(BaseRelocationEntry),
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class BaseRelocations {
    blocks: std.ArrayListUnmanaged(BaseRelocationBlock),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !BaseRelocations;
    fn deinit(_: auto);
}

export fn coffRelocTypeToStr(machine: u16, typ: u16): &[]u8;
export class CoffRelocationIterator {
    data: &[]u8,
    count: usize,
    index: usize,
    fn parse(bytes: &[]u8, section: SectionTable): !CoffRelocationIterator;
    fn len(): usize;
    fn next(_: auto): !CoffRelocation?;
}

export fn debugTypeToStr(data_type: u32): &[]u8;
export class ImageDebugDirectory {
    characteristics: u32,
    time_date_stamp: u32,
    major_version: u16,
    minor_version: u16,
    data_type: u32,
    size_of_data: u32,
    address_of_raw_data: u32,
    pointer_to_raw_data: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !ImageDebugDirectory;
    fn typeStr(): &[]u8;
}

export class CodeviewPDB70DebugInfo {
    codeview_signature: u32,
    signature: [16]u8,
    age: u32,
    filename: &[]u8,
    fn parse(bytes: &[]u8, offset: usize, size: usize): !CodeviewPDB70DebugInfo;
}

export class CodeviewPDB20DebugInfo {
    codeview_signature: u32,
    codeview_offset: u32,
    signature: u32,
    age: u32,
    filename: &[]u8,
    fn parse(bytes: &[]u8, offset: usize, size: usize): !CodeviewPDB20DebugInfo;
}

export class ReproInfo {
    hash: &[]u8,
}

export class DebugData {
    image_debug_directory: ImageDebugDirectory,
    codeview_pdb70_debug_info: CodeviewPDB70DebugInfo?,
    codeview_pdb20_debug_info: CodeviewPDB20DebugInfo?,
    repro_info: ReproInfo?,
    ex_dll_characteristics: u32?,
    fn parse(bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !DebugData;
}

export class FpoData {
    ul_off_start: u32,
    cb_proc_size: u32,
    cdw_locals: u32,
    cdw_params: u16,
    bitfield: u16,
    fn parse(bytes: &[]u8, offset: &mut usize): !FpoData;
    fn cbProlog(): u8;
    fn cbRegs(): u8;
    fn hasSeh(): bool;
    fn useBp(): bool;
    fn cbFrame(): u8;
}

export class ImageDebugMisc {
    data_type: u32,
    length: u32,
    unicode: bool,
    data: &[]u8,
    fn parse(bytes: &[]u8, offset: usize, size: usize): !ImageDebugMisc;
}

export class VcFeatureInfo {
    pre_vc_plus_plus_11_count: u32,
    c_and_cpp_count: u32,
    gs_count: u32,
    sdl_count: u32,
    guard_n_count: u32,
    fn parse(bytes: &[]u8, offset: usize): !VcFeatureInfo;
}

export class OmapEntry {
    rva: u32,
    rva_to: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !OmapEntry;
}

export class PogoSection {
    start_rva: u32,
    size: u32,
    name: &[]u8,
}

export class PogoInfo {
    signature: u32,
    sections: std.ArrayListUnmanaged(PogoSection),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize, size: usize): !PogoInfo;
    fn deinit(_: auto);
}

export fn formatGuid(guid: [16]u8, buf: []u8): !&[]u8;
export fn x64RegisterName(reg: u8): &[]u8;
export fn unwindOpToStr(op: u8): &[]u8;
export class RuntimeFunction {
    begin_address: u32,
    end_address: u32,
    unwind_info_address: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !RuntimeFunction;
    fn contains(rva: u32): bool;
    fn codeSize(): u32;
}

export union UnwindOperation {
    PushNonVolatile: u8,
    AllocLarge: u32,
    AllocSmall: u32,
    SetFPRegister: void,
    SaveNonVolatile: struct { register: u8, stack_offset: u32 },
    SaveXMM128: struct { register: u8, stack_offset: u32 },
    Epilog: struct { flags: u8, offset: u8 },
    PushMachineFrame: bool,
    Unknown: u8,
}

export class UnwindCode {
    code_offset: u8,
    operation: UnwindOperation,
}

export class UnwindInfo {
    version: u8,
    flags: u8,
    size_of_prolog: u8,
    count_of_codes: u8,
    frame_register: u8,
    frame_offset: u8,
    unwind_codes: std.ArrayListUnmanaged(UnwindCode),
    exception_handler_rva: u32?,
    chained_function: RuntimeFunction?,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): !UnwindInfo;
    fn deinit(_: auto);
}

export class ExceptionData {
    functions: std.ArrayListUnmanaged(RuntimeFunction),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !ExceptionData;
    fn deinit(_: auto);
    fn len(): usize;
    fn findFunction(rva: u32): RuntimeFunction?;
}

export class ScopeRecord {
    begin_address: u32,
    end_address: u32,
    handler_address: u32,
    jump_target: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !ScopeRecord;
    fn isFinally(): bool;
}

export class ScopeTable {
    count: u32,
    records: std.ArrayListUnmanaged(ScopeRecord),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): !ScopeTable;
    fn deinit(_: auto);
}

export class Arm64RuntimeFunction {
    begin_address: u32,
    unwind_data: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !Arm64RuntimeFunction;
    fn flag(): u32;
    fn isPacked(): bool;
    fn xdataRva(): u32?;
    fn packedUnwindData(): Arm64PackedUnwindData?;
}

export class Arm64PackedUnwindData {
    flag: u8,
    function_length: u32,
    reg_f: u8,
    reg_i: u8,
    h: bool,
    cr: u8,
    frame_size: u32,
    fn decode(word: u32): Arm64PackedUnwindData;
    fn usesFramePointer(): bool;
    fn savesLinkRegister(): bool;
}

export class Arm64EpilogScope {
    epilog_start_offset: u32,
    epilog_start_index: u16,
    fn parse(bytes: &[]u8, offset: &mut usize): !Arm64EpilogScope;
}

export union Arm64UnwindCode {
    AllocS: u32,
    SaveR19R20X: u32,
    SaveFpLr: u32,
    SaveFpLrX: u32,
    AllocM: u32,
    SaveRegP: struct { reg: u8, offset: u32 },
    SaveRegPX: struct { reg: u8, offset: u32 },
    SaveReg: struct { reg: u8, offset: u32 },
    SaveRegX: struct { reg: u8, offset: u32 },
    SaveLrPair: struct { reg: u8, offset: u32 },
    SaveFRegP: struct { reg: u8, offset: u32 },
    SaveFRegPX: struct { reg: u8, offset: u32 },
    SaveFReg: struct { reg: u8, offset: u32 },
    SaveFRegX: struct { reg: u8, offset: u32 },
    AllocL: u32,
    SetFp: void,
    AddFp: u32,
    Nop: void,
    End: void,
    EndC: void,
    SaveNext: void,
    PacSignLr: void,
    Unknown: u8,
}

export class Arm64UnwindInfo {
    function_length: u32,
    version: u8,
    has_exception_data: bool,
    single_epilog_packed: bool,
    epilog_count: u16,
    code_words: u8,
    epilog_scopes: std.ArrayListUnmanaged(Arm64EpilogScope),
    unwind_codes: std.ArrayListUnmanaged(Arm64UnwindCode),
    exception_handler_rva: u32?,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): !Arm64UnwindInfo;
    fn deinit(_: auto);
}

export class X64FrameSummary {
    total_stack_alloc: u32,
    saved_nonvol_mask: u16,
    saved_xmm_mask: u16,
    uses_frame_pointer: bool,
    frame_register: u8,
    frame_offset: u8,
    has_exception_handler: bool,
    is_chained: bool,
    fn analyze(info: UnwindInfo): X64FrameSummary;
    fn savedRegisterCount(): u32;
}

export fn findRuntimeFunctionBinary(functions: &[]RuntimeFunction, rva: u32): RuntimeFunction?;
export class Arm32RuntimeFunction {
    begin_address: u32,
    unwind_data: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !Arm32RuntimeFunction;
    fn flag(): u32;
    fn isPacked(): bool;
    fn functionLength(): u32;
    fn retCode(): u8;
    fn homesParams(): bool;
    fn savedIntRegs(): u8;
    fn savedFloatRegs(): u8;
    fn stackAdjust(): u32;
}

export fn formatX64UnwindCode(code: UnwindCode, buf: []u8): !&[]u8;
export fn formatArm64UnwindCode(code: Arm64UnwindCode, buf: []u8): !&[]u8;
export fn pwriteRuntimeFunction(buf: []u8, offset: usize, rf: RuntimeFunction): !usize;
export fn pwriteArm64RuntimeFunction(buf: []u8, offset: usize, rf: Arm64RuntimeFunction): !usize;
export fn resourceTypeToStr(rt: u32): &[]u8;
export class ResourceDirectoryTable {
    characteristics: u32,
    time_date_stamp: u32,
    major_version: u16,
    minor_version: u16,
    number_of_name_entries: u16,
    number_of_id_entries: u16,
    fn parse(bytes: &[]u8, offset: &mut usize): !ResourceDirectoryTable;
    fn totalEntries(): usize;
}

export class ResourceDirectoryEntry {
    name_or_id: u32,
    offset_to_data_or_subdir: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !ResourceDirectoryEntry;
    fn isNamed(): bool;
    fn id(): u32;
    fn nameOffset(): usize;
    fn isSubdirectory(): bool;
    fn dataOffset(): usize;
}

export class ResourceDataEntry {
    data_rva: u32,
    size: u32,
    codepage: u32,
    reserved: u32,
    fn parse(bytes: &[]u8, offset: usize): !ResourceDataEntry;
}

export class ResourceLeaf {
    type_id: u32,
    name_id: u32,
    lang_id: u32,
    data_entry: ResourceDataEntry,
}

export class ResourceData {
    root_table: ResourceDirectoryTable,
    root_entries: std.ArrayListUnmanaged(ResourceDirectoryEntry),
    leaves: std.ArrayListUnmanaged(ResourceLeaf),
    base_offset: usize,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !ResourceData;
    fn deinit(_: auto);
}

export fn decodeUtf16LeZ(allocator: std.mem.Allocator, bytes: &[]u8, offset: &mut usize): ![]u8;
export fn decodeResourceDirString(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): ![]u8;
export class VsFixedFileInfo {
    signature: u32,
    struct_version: u32,
    file_version_ms: u32,
    file_version_ls: u32,
    product_version_ms: u32,
    product_version_ls: u32,
    file_flags_mask: u32,
    file_flags: u32,
    file_os: u32,
    file_type: u32,
    file_subtype: u32,
    file_date_ms: u32,
    file_date_ls: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !VsFixedFileInfo;
    fn fileVersionMajor(): u16;
    fn fileVersionMinor(): u16;
    fn fileVersionBuild(): u16;
    fn fileVersionRevision(): u16;
    fn isDebug(): bool;
    fn isPrerelease(): bool;
}

export class VsVersionInfo {
    length: u16,
    value_length: u16,
    typ: u16,
    key: []u8,
    fixed_file_info: VsFixedFileInfo?,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !VsVersionInfo;
    fn deinit(_: auto);
}

export fn langIdToStr(lang_id: u32): &[]u8;
export class GrpIconDirEntry {
    width: u8,
    height: u8,
    color_count: u8,
    reserved: u8,
    planes: u16,
    bit_count: u16,
    bytes_in_res: u32,
    id: u16,
    fn parse(bytes: &[]u8, offset: &mut usize): !GrpIconDirEntry;
}

export class GrpIconDir {
    reserved: u16,
    typ: u16,
    count: u16,
    entries: std.ArrayListUnmanaged(GrpIconDirEntry),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !GrpIconDir;
    fn deinit(_: auto);
}

export fn parseStringTableBundle(allocator: std.mem.Allocator, bytes: &[]u8): !std.ArrayListUnmanaged([]u8);
export class DialogTemplateHeader {
    style: u32,
    dw_extended_style: u32,
    cdit: u16,
    x: i16,
    y: i16,
    cx: i16,
    cy: i16,
    fn parse(bytes: &[]u8): !DialogTemplateHeader;
}

export fn vosToStr(vos: u32): &[]u8;
export fn vftToStr(vft: u32): &[]u8;
export class VersionStringEntry {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export class VersionStringTable {
    lang_codepage: []u8,
    entries: std.ArrayListUnmanaged(VersionStringEntry),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): !VersionStringTable;
    fn deinit(_: auto);
    fn get(key_name: &[]u8): (&[]u8)?;
}

export fn storageClassToStr(sc: u8): &[]u8;
export class CoffSymbol {
    name: [8]u8,
    value: u32,
    section_number: i16,
    typ: u16,
    storage_class: u8,
    number_of_aux_symbols: u8,
    fn parse(bytes: &[]u8, offset: &mut usize): !CoffSymbol;
    fn isFunctionDefinition(): bool;
    fn isSectionDefinition(): bool;
    fn isFile(): bool;
    fn stringTableOffset(): usize?;
    fn resolveName(_: auto, strtab: Strtab): &[]u8;
    fn storageClassStr(): &[]u8;
}

export class CoffSymbolTable {
    bytes: &[]u8,
    count: usize,
    fn parse(bytes: &[]u8, offset: usize, count: usize): !CoffSymbolTable;
    fn len(): usize;
    fn get(index: usize): CoffSymbol?;
}

export fn baseTypeToStr(typ: u16): &[]u8;
export fn derivedTypeToStr(typ: u16): &[]u8;
export fn comdatSelectToStr(sel: u8): &[]u8;
export class AuxFunctionDefinition {
    tag_index: u32,
    total_size: u32,
    pointer_to_linenumber: u32,
    pointer_to_next_function: u32,
    unused: u16,
    fn parse(bytes: &[]u8, offset: usize): !AuxFunctionDefinition;
}

export class AuxBfAndEfSymbol {
    unused1: u32,
    linenumber: u16,
    unused2: [6]u8,
    pointer_to_next_function: u32,
    unused3: u16,
    fn parse(bytes: &[]u8, offset: usize): !AuxBfAndEfSymbol;
}

export class AuxWeakExternal {
    tag_index: u32,
    characteristics: u32,
    fn parse(bytes: &[]u8, offset: usize): !AuxWeakExternal;
}

export class AuxSectionDefinition {
    length: u32,
    number_of_relocations: u16,
    number_of_linenumbers: u16,
    check_sum: u32,
    number: u16,
    selection: u8,
    unused: u8,
    high_number: u16,
    fn parse(bytes: &[]u8, offset: usize): !AuxSectionDefinition;
    fn associativeSectionNumber(): u32;
    fn selectionStr(): &[]u8;
}

export class AuxClrToken {
    aux_type: u8,
    reserved1: u8,
    symbol_table_index: u32,
    fn parse(bytes: &[]u8, offset: usize): !AuxClrToken;
}

export class ImageTlsDirectory {
    start_address_of_raw_data: u64,
    end_address_of_raw_data: u64,
    address_of_index: u64,
    address_of_callbacks: u64,
    size_of_zero_fill: u32,
    characteristics: u32,
    fn parse32(bytes: &[]u8, offset: usize): !ImageTlsDirectory;
    fn parse64(bytes: &[]u8, offset: usize): !ImageTlsDirectory;
}

export class TlsData {
    image_tls_directory: ImageTlsDirectory,
    raw_data: (&[]u8)?,
    callbacks: std.ArrayListUnmanaged(u64),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, image_base: u64, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, is_64: bool, opts: PeOptions): !TlsData;
    fn deinit(_: auto);
}

export class CodeIntegrity {
    flags: u16,
    catalog: u16,
    catalog_offset: u32,
    reserved: u32,
}

export class LoadConfigData {
    size: u32,
    time_date_stamp: u32,
    major_version: u16,
    minor_version: u16,
    global_flags_clear: u32,
    global_flags_set: u32,
    critical_section_default_timeout: u32,
    decommit_free_block_threshold: u64,
    decommit_total_free_threshold: u64,
    lock_prefix_table: u64,
    maximum_allocation_size: u64,
    virtual_memory_threshold: u64,
    process_affinity_mask: u64,
    process_heap_flags: u32,
    csd_version: u16,
    dependent_load_flags: u16,
    edit_list: u64,
    security_cookie: u64,
    se_handler_table: u64,
    se_handler_count: u64,
    guard_cf_check_function_pointer: u64,
    guard_cf_dispatch_function_pointer: u64,
    guard_cf_function_table: u64,
    guard_cf_function_count: u64,
    guard_flags: u32,
    code_integrity: CodeIntegrity,
    fn parse(bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, is_64: bool, opts: PeOptions): !LoadConfigData;
    fn isCfgEnabled(): bool;
}

export class DynamicRelocationTableHeader {
    version: u32,
    size: u32,
    fn parse(bytes: &[]u8, offset: &mut usize): !DynamicRelocationTableHeader;
}

export class DynamicRelocationEntry {
    symbol: u64,
    base_reloc_size: u32,
    fn parse(bytes: &[]u8, offset: &mut usize, is_64: bool): !DynamicRelocationEntry;
}

export class ChpeMetadata {
    version: u32,
    chpe_code_address_range_offset: u32,
    chpe_code_address_range_count: u32,
    wow_a64_exception_handler_function_pointer: u32,
    wow_a64_dispatch_call_function_pointer: u32,
    wow_a64_dispatch_indirect_call_function_pointer: u32,
    wow_a64_dispatch_indirect_call_cfg_function_pointer: u32,
    wow_a64_dispatch_ret_function_pointer: u32,
    wow_a64_dispatch_ret_leaf_function_pointer: u32,
    wow_a64_dispatch_jump_function_pointer: u32,
    fn parse(bytes: &[]u8, offset: usize): !ChpeMetadata;
}

export class ImageEnclaveConfig {
    size: u32,
    minimum_required_config_size: u32,
    policy_flags: u32,
    number_of_imports: u32,
    import_list: u32,
    import_entry_size: u32,
    family_id: [16]u8,
    image_id: [16]u8,
    image_version: u32,
    security_version: u32,
    enclave_size: u64,
    number_of_threads: u32,
    enclave_flags: u32,
    fn parse(bytes: &[]u8, offset: usize, is_64: bool): !ImageEnclaveConfig;
    fn isDebuggable(): bool;
    fn isPrimaryImage(): bool;
}

export class AttributeCertificate {
    length: u32,
    revision: u16,
    certificate_type: u16,
    certificate: &[]u8,
    fn isPkcsSignedData(): bool;
    fn isX509(): bool;
}

export fn parseCertificates(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory): !std.ArrayListUnmanaged(AttributeCertificate);
export class Cor20Header {
    cb: u32,
    major_runtime_version: u16,
    minor_runtime_version: u16,
    meta_data: DataDirectory,
    flags: u32,
    entry_point_token_or_rva: u32,
    resources: DataDirectory,
    strong_name_signature: DataDirectory,
    code_manager_table: DataDirectory,
    vtable_fixups: DataDirectory,
    export_address_table_jumps: DataDirectory,
    managed_native_header: DataDirectory,
    fn parse(bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !Cor20Header;
    fn isIlOnly(): bool;
    fn isStrongNameSigned(): bool;
    fn is32BitRequired(): bool;
}

export fn metadataTableName(id: u8): &[]u8;
export class MetadataStreamHeader {
    offset: u32,
    size: u32,
    name: &[]u8,
}

export class MetadataRoot {
    signature: u32,
    major_version: u16,
    minor_version: u16,
    reserved: u32,
    version: &[]u8,
    flags: u16,
    streams: std.ArrayListUnmanaged(MetadataStreamHeader),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, offset: usize): !MetadataRoot;
    fn deinit(_: auto);
    fn findStream(name: &[]u8): MetadataStreamHeader?;
}

export class MetadataTablesHeader {
    reserved0: u32,
    major_version: u8,
    minor_version: u8,
    heap_sizes: u8,
    reserved1: u8,
    valid: u64,
    sorted: u64,
    row_counts: [64]u32,
    fn parse(bytes: &[]u8, offset: usize): !MetadataTablesHeader;
    fn stringIndexSize(): usize;
    fn guidIndexSize(): usize;
    fn blobIndexSize(): usize;
    fn tableRowCount(table_id: u8): u32;
}

export class VTableFixup {
    rva: u32,
    count: u16,
    typ: u16,
    fn parse(bytes: &[]u8, offset: &mut usize): !VTableFixup;
}

export fn elementTypeToStr(et: u8): &[]u8;
export fn greadCliCompressedUint(bytes: &[]u8, offset: &mut usize): !u32;
export fn greadCliCompressedInt(bytes: &[]u8, offset: &mut usize): !i32;
export fn productIdToStr(prod_id: u16): &[]u8;
export class RichHeaderEntry {
    product_id: u16,
    build_number: u16,
    count: u32,
    fn compId(): u32;
    fn productStr(): &[]u8;
}

export class RichHeader {
    offset: usize,
    length: usize,
    xor_key: u32,
    entries: std.ArrayListUnmanaged(RichHeaderEntry),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !RichHeader?;
    fn deinit(_: auto);
    fn computeChecksum(bytes: &[]u8): u32;
    fn verifyChecksum(bytes: &[]u8): bool;
}

export class ByteSpan {
    start: usize,
    end: usize,
    fn len(): usize;
    fn slice(bytes: &[]u8): !&[]u8;
}

export class AuthenticodeRanges {
    spans: std.ArrayListUnmanaged(ByteSpan),
    checksum_offset: usize,
    cert_table_entry_offset: usize,
    allocator: std.mem.Allocator,
    fn compute(allocator: std.mem.Allocator, bytes: &[]u8, header: PeHeader, sections: &[]SectionTable): !AuthenticodeRanges;
    fn deinit(_: auto);
    fn totalBytes(): usize;
}

export class Asn1Tlv {
    tag: u8,
    value: &[]u8,
    total_len: usize,
    fn parse(bytes: &[]u8, offset: &mut usize): !Asn1Tlv;
    fn isConstructed(): bool;
    fn isOid(oid_bytes: &[]u8): bool;
}

export fn isPkcs7SignedDataBlob(der: &[]u8): bool;
export fn findManifestXml(bytes: &[]u8, resources: ResourceData, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): (&[]u8)?;
export fn peOverlayOffset(sections: &[]SectionTable, size_of_headers: usize): usize;
export fn peOverlaySlice(bytes: &[]u8, sections: &[]SectionTable, size_of_headers: usize): (&[]u8)?;
export class AnonObjectHeaderBigObj {
    sig1: u16,
    sig2: u16,
    version: u16,
    machine: u16,
    time_date_stamp: u32,
    class_id: [16]u8,
    size_of_data: u32,
    flags: u32,
    meta_data_size: u32,
    meta_data_offset: u32,
    number_of_sections: u32,
    pointer_to_symbol_table: u32,
    number_of_symbols: u32,
    fn parse(bytes: &[]u8): !AnonObjectHeaderBigObj;
}

export class BigObjSymbol {
    name: [8]u8,
    value: u32,
    section_number: i32,
    typ: u16,
    storage_class: u8,
    number_of_aux_symbols: u8,
    fn parse(bytes: &[]u8, offset: &mut usize): !BigObjSymbol;
}

export class ImportObjectHeader {
    sig1: u16,
    sig2: u16,
    version: u16,
    machine: u16,
    time_date_stamp: u32,
    size_of_data: u32,
    ordinal_or_hint: u16,
    type_flags: u16,
    symbol_name: &[]u8,
    dll_name: &[]u8,
    fn parse(bytes: &[]u8): !ImportObjectHeader;
    fn importType(): u16;
    fn nameType(): u16;
    fn isByOrdinal(): bool;
}

export fn computePeChecksum(bytes: &[]u8, checksum_offset: usize): u32;
export fn pwriteDosHeader(buf: []u8, offset: usize, hdr: DosHeader): !usize;
export fn pwriteCoffHeader(buf: []u8, offset: usize, hdr: CoffHeader): !usize;
export fn pwriteSectionTable(buf: []u8, offset: usize, sec: SectionTable): !usize;
export class BoundImportDescriptor {
    time_date_stamp: u32,
    offset_module_name: u16,
    number_of_module_forwarder_refs: u16,
    module_name: &[]u8,
}

export class BoundImportData {
    descriptors: std.ArrayListUnmanaged(BoundImportDescriptor),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, opts: PeOptions): !BoundImportData;
    fn deinit(_: auto);
}

export class DelayImportSymbol {
    dll: &[]u8,
    name: &[]u8,
    ordinal: u16,
    is_ordinal: bool,
}

export class DelayImportData {
    descriptors: std.ArrayListUnmanaged(DelayLoadImportDirectoryEntry),
    symbols: std.ArrayListUnmanaged(DelayImportSymbol),
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8, dd: DataDirectory, sections: &[]SectionTable, file_alignment: u32, is_64: bool, opts: PeOptions): !DelayImportData;
    fn deinit(_: auto);
}

export fn pwriteOptionalHeader(buf: []u8, offset: usize, opt: OptionalHeader): !usize;
export fn dataDirectoryName(index: usize): &[]u8;
export fn sectionPermStr(characteristics: u32, buf: &mut [3]u8): &[]u8;
export class PeSectionSpec {
    name: &[]u8,
    virtual_address: u32,
    virtual_size: u32,
    characteristics: u32,
    data: &[]u8,
}

export fn formatPeSummary(machine: u16, is_64: bool, is_dll: bool, subsystem: u16, entry: usize, buf: []u8): !&[]u8;
export class PeBuilder {
    is_64: bool,
    is_dll: bool,
    machine: u16,
    subsystem: u16,
    image_base: u64,
    entry_point: u32,
    section_alignment: u32,
    file_alignment: u32,
    dll_characteristics: u16,
    data_directories: DataDirectories,
    sections: std.ArrayListUnmanaged(PeSectionSpec),
    allocator: std.mem.Allocator,
    fn init64(allocator: std.mem.Allocator): PeBuilder;
    fn init32(allocator: std.mem.Allocator): PeBuilder;
    fn deinit(_: auto);
    fn setDll(_: auto, is_dll: bool);
    fn setEntryPoint(_: auto, rva: u32);
    fn setDataDirectory(_: auto, index: usize, dd: DataDirectory);
    fn addSection(_: auto, spec: PeSectionSpec): !void;
    fn build(allocator: std.mem.Allocator): ![]u8;
}

export class PE {
    header: PeHeader,
    sections: std.ArrayListUnmanaged(SectionTable),
    size: usize,
    name: (&[]u8)?,
    is_lib: bool,
    is_64: bool,
    entry: usize,
    image_base: u64,
    export_data: ExportData?,
    import_data: ImportData?,
    base_relocations: BaseRelocations?,
    debug_data: DebugData?,
    exception_data: ExceptionData?,
    resource_data: ResourceData?,
    tls_data: TlsData?,
    load_config: LoadConfigData?,
    certificates: std.ArrayListUnmanaged(AttributeCertificate),
    clr_header: Cor20Header?,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !PE;
    fn parseWithOpts(allocator: std.mem.Allocator, bytes: &[]u8, opts: PeOptions): !PE;
    fn deinit(_: auto);
}

export class Coff {
    header: CoffHeader,
    sections: std.ArrayListUnmanaged(SectionTable),
    symbols: CoffSymbolTable?,
    strings: Strtab,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !Coff;
    fn deinit(_: auto);
}

export class TeHeader {
    signature: u16,
    machine: u16,
    number_of_sections: u8,
    subsystem: u8,
    stripped_size: u16,
    address_of_entry_point: u32,
    base_of_code: u32,
    image_base: u64,
    relocation_directory: DataDirectory,
    debug_directory: DataDirectory,
    fn parse(bytes: &[]u8): !TeHeader;
    fn fixupDelta(): usize;
    fn machineStr(): &[]u8;
}

export fn pwriteTeHeader(buf: []u8, offset: usize, hdr: TeHeader): !usize;
export fn formatTeHeaderSummary(hdr: TeHeader, buf: []u8): !&[]u8;
export fn buildTeBinary(allocator: std.mem.Allocator, machine: u16, subsystem: u8, entry_point: u32, image_base: u64, sections: &[]SectionTable): ![]u8;
export class TE {
    header: TeHeader,
    sections: std.ArrayListUnmanaged(SectionTable),
    debug_data: DebugData?,
    base_relocations: BaseRelocations?,
    entry: usize,
    image_base: u64,
    allocator: std.mem.Allocator,
    fn parse(allocator: std.mem.Allocator, bytes: &[]u8): !TE;
    fn deinit(_: auto);
}

