// Type definitions for CP

export enum ArchiveKind {
    Gnu,
    Gnu64,
    Bsd,
    Darwin,
    Darwin64,
    Coff,
    AixBig
}

export class BigArMemHdrType {
    size: [20]u8,
    next_offset: [20]u8,
    prev_offset: [20]u8,
    last_modified: [12]u8,
    uid: [12]u8,
    gid: [12]u8,
    access_mode: [12]u8,
    name_len: [4]u8,
    terminator: [2]u8,
}

export class FixLenHdr {
    magic: [8]u8,
    mem_offset: [20]u8,
    glob_sym_offset: [20]u8,
    glob_sym64_offset: [20]u8,
    first_child_offset: [20]u8,
    last_child_offset: [20]u8,
    free_offset: [20]u8,
}

export fn alignTo(size: u64, alignment: u64): u64;
export fn offsetToAlignment(value: u64, alignment: u64): u64;
export fn isPowerOf2_64(value: u64): bool;
export fn isPowerOf2_32(value: u32): bool;
export fn isDarwin(kind: ArchiveKind): bool;
export fn isAixBigArchive(kind: ArchiveKind): bool;
export fn isCoffArchive(kind: ArchiveKind): bool;
export fn isBsdLike(kind: ArchiveKind): bool;
export fn is64BitKind(kind: ArchiveKind): bool;
export fn useStringTable(thin: bool, name: &[]u8): bool;
export enum MachineTypes {
    AMD64,
    ARMNT,
    ARM64,
    ARM64EC,
    ARM64X,
    I386
}

export fn isArm64ec(machine: MachineTypes): bool;
export fn isAnyArm64(machine: MachineTypes): bool;
export fn is64BitMachine(machine: MachineTypes): bool;
export enum ImportType {
    Code,
    Data,
    Const
}

export enum ImportNameType {
    Ordinal,
    Name,
    NameNoprefix,
    NameUndecorate,
    NameExportas
}

export fn getArm64ecMangledFunctionName(alloc: std.mem.Allocator, name: &[]u8): !([]u8)?;
export fn getArm64ecDemangledFunctionName(alloc: std.mem.Allocator, name: &[]u8): !([]u8)?;
export enum ObjectFileKind {
    Unknown,
    Elf32,
    Elf64,
    MachO32,
    MachO64,
    MachOFat32,
    MachOFat64,
    Coff,
    CoffBig,
    CoffImport,
    Xcoff32,
    Xcoff64
}

export class ObjectReader {
    get_symbols: GetSymbolsFn,
    is_64_bit_object_file: Is64BitObjectFileFn,
    is_ec_object_file: IsEcObjectFileFn,
    is_any_arm64_coff: IsAnyArm64CoffFn,
    get_xcoff_member_alignment: GetXcoffMemberAlignmentFn,
}

export fn detectObjectFileKind(buf: &[]u8): ObjectFileKind;
export fn is64BitSymbolicFile(obj: &[]u8): bool;
export fn isEcObject(obj: &[]u8): bool;
export fn isAnyArm64Coff(obj: &[]u8): bool;
export fn getMemberAlignment(obj: &[]u8): u32;
export fn getShortImportSymbols(buf: &[]u8, ctx: &mut anyopaque, visit: SymbolVisitorFn): !bool;
export fn getNativeObjectSymbols(buf: &[]u8, ctx: &mut anyopaque, visit: SymbolVisitorFn): !bool;
export fn setSym64Threshold(threshold: u64);
export fn resetSym64Threshold();
export class NewArchiveMember {
    buf: &[]u8,
    object_reader: &ObjectReader,
    member_name: &[]u8,
    mtime: u64,
    uid: u32,
    gid: u32,
    perms: u32,
    fn init(buf: &[]u8, reader: &ObjectReader, name: &[]u8): NewArchiveMember;
    fn withDefaultReader(buf: &[]u8, name: &[]u8): NewArchiveMember;
}

export class SymMapEntry {
    name: []u8,
    member_index: u16,
}

export class SymMap {
    use_ec_map: bool,
    map: std.ArrayList(SymMapEntry),
    ec_map: std.ArrayList(SymMapEntry),
    fn init(): SymMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn insert(_: auto, alloc: std.mem.Allocator, sym_name: &[]u8, member_index: u16, is_ec: bool): !void;
    fn sortAll(_: auto);
}

export fn printRestOfMemberHeader(alloc: std.mem.Allocator, w: &mut std.ArrayList(u8), mtime: u64, uid: u32, gid: u32, perms: u32, size: u64): !void;
export fn printGnuSmallMemberHeader(alloc: std.mem.Allocator, w: &mut std.ArrayList(u8), name: &[]u8, mtime: u64, uid: u32, gid: u32, perms: u32, size: u64): !void;
export fn printBsdMemberHeader(alloc: std.mem.Allocator, w: &mut std.ArrayList(u8), pos: u64, name: &[]u8, mtime: u64, uid: u32, gid: u32, perms: u32, size: u64): !void;
export fn printBigArchiveMemberHeader(alloc: std.mem.Allocator, w: &mut std.ArrayList(u8), name: &[]u8, mtime: u64, uid: u32, gid: u32, perms: u32, size: u64, prev_offset: u64, next_offset: u64): !void;
export fn isImportDescriptor(name: &[]u8): bool;
export fn writeArchiveToStream(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), new_members: &[]NewArchiveMember, initial_kind: ArchiveKind, thin: bool, is_ec: bool?): !void;
export class COFFShortExport {
    name: &[]u8,
    ext_name: (&[]u8)?,
    symbol_name: (&[]u8)?,
    import_name: (&[]u8)?,
    export_as: (&[]u8)?,
    ordinal: u16,
    noname: bool,
    data: bool,
    is_private: bool,
    constant: bool,
    fn init(name: &[]u8): COFFShortExport;
}

export fn applyNameType(import_type: ImportNameType, name: &[]u8): &[]u8;
export fn getImgRelRelocation(machine: MachineTypes): u16;
export fn writeStringTable(alloc: std.mem.Allocator, b: &mut std.ArrayList(u8), strings: &[]&[]u8): !void;
export fn getNameType(sym: &[]u8, ext_name: &[]u8, machine: MachineTypes, mingw: bool): ImportNameType;
export fn replaceSymbol(alloc: std.mem.Allocator, s: &[]u8, from_in: &[]u8, to_in: &[]u8): ![]u8;
export class OwnedImportMember {
    buf: []u8,
    member_name: &[]u8,
    object_reader: &ObjectReader,
    fn deinit(alloc: std.mem.Allocator);
    fn asNewArchiveMember(): NewArchiveMember;
}

export class ObjectFactory {
    native_machine: MachineTypes,
    import_name: &[]u8,
    import_descriptor_symbol_name: []u8,
    null_thunk_symbol_name: []u8,
    null_import_descriptor_symbol_name: []u8,
    fn init(alloc: std.mem.Allocator, import_name: &[]u8, native_machine: MachineTypes, whole_archive_compat: bool): !ObjectFactory;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn createImportDescriptor(alloc: std.mem.Allocator): !OwnedImportMember;
    fn createNullImportDescriptor(alloc: std.mem.Allocator): !OwnedImportMember;
    fn createNullThunk(alloc: std.mem.Allocator): !OwnedImportMember;
    fn createShortImport(alloc: std.mem.Allocator, sym: &[]u8, ordinal: u16, import_type: ImportType, name_type: ImportNameType, export_name: (&[]u8)?, machine: MachineTypes): !OwnedImportMember;
    fn createWeakExternal(alloc: std.mem.Allocator, target_sym: &[]u8, alias_sym: &[]u8, is_imp: bool, machine: MachineTypes): !OwnedImportMember;
}

export fn writeImportLibrary(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), import_name: &[]u8, exports: &[]COFFShortExport, initial_machine: MachineTypes, mingw: bool, whole_archive_compat: bool, native_exports: &[]COFFShortExport): !void;
