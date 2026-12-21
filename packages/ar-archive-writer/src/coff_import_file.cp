// Full 1:1 port of crates.io/ar_archive_writer@0.5.5 src/coff_import_file.rs
// Generates Windows COFF import libraries (.lib) with import descriptors, null thunks, short imports, and weak externals.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { writeU16LE, writeU32LE } from "cap:bin";
import { ArchiveKind } from "./archive.cp";
import {
    MachineTypes,
    ImportType,
    ImportNameType,
    isArm64ec,
    is64BitMachine,
    getArm64ecMangledFunctionName,
    getArm64ecDemangledFunctionName,
} from "./coff.cp";
import { ObjectReader, DEFAULT_OBJECT_READER, getShortImportSymbols } from "./object_reader.cp";
import {
    IMPORT_DESCRIPTOR_PREFIX,
    NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME,
    NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME_PREFIX,
    NULL_THUNK_DATA_PREFIX,
    NULL_THUNK_DATA_SUFFIX,
    NewArchiveMember,
    writeArchiveToStream,
} from "./archive_writer.cp";

// PE/COFF section & symbol constants
const IMAGE_SCN_CNT_INITIALIZED_DATA: u32 = 0x0000_0040;
const IMAGE_SCN_MEM_READ: u32 = 0x4000_0000;
const IMAGE_SCN_MEM_WRITE: u32 = 0x8000_0000;
const IMAGE_SCN_ALIGN_2BYTES: u32 = 0x0020_0000;
const IMAGE_SCN_ALIGN_4BYTES: u32 = 0x0030_0000;
const IMAGE_SCN_ALIGN_8BYTES: u32 = 0x0040_0000;
const IMAGE_SCN_LNK_COMDAT: u32 = 0x0000_1000;

const IMAGE_SYM_CLASS_EXTERNAL: u8 = 2;
const IMAGE_SYM_CLASS_STATIC: u8 = 3;
const IMAGE_SYM_CLASS_SECTION: u8 = 104;
const IMAGE_SYM_CLASS_WEAK_EXTERNAL: u8 = 105;

const IMAGE_REL_I386_DIR32NB: u16 = 0x0007;
const IMAGE_REL_AMD64_ADDR32NB: u16 = 0x0003;
const IMAGE_REL_ARM_ADDR32NB: u16 = 0x0002;
const IMAGE_REL_ARM64_ADDR32NB: u16 = 0x0002;

const IMAGE_WEAK_EXTERN_SEARCH_ALIAS: u32 = 3;

const READER_FOR_SHORT_IMPORT = ObjectReader {
    get_symbols: &getShortImportSymbols,
    is_64_bit_object_file: DEFAULT_OBJECT_READER.is_64_bit_object_file,
    is_ec_object_file: DEFAULT_OBJECT_READER.is_ec_object_file,
    is_any_arm64_coff: DEFAULT_OBJECT_READER.is_any_arm64_coff,
    get_xcoff_member_alignment: DEFAULT_OBJECT_READER.get_xcoff_member_alignment,
};

/// Error set for COFF import library generation.
pub const CoffImportError = error {
    ReplaceFailed,
    InvalidArm64ecSymbol,
    Arm64ecManglingRequired,
};

/// Describes a single exported symbol in a Windows DLL import library.
pub struct COFFShortExport {
    name: []const u8,
    ext_name: ([]const u8)? = null,
    symbol_name: ([]const u8)? = null,
    import_name: ([]const u8)? = null,
    export_as: ([]const u8)? = null,
    ordinal: u16 = 0,
    noname: bool = false,
    data: bool = false,
    is_private: bool = false,
    constant: bool = false,

    pub static fn init(name: []const u8): COFFShortExport {
        return COFFShortExport { name: name };
    }
}

/// Applies `ImportNameType` stripping rules (`NameNoprefix`, `NameUndecorate`) to `name`.
pub fn applyNameType(import_type: ImportNameType, name: []const u8): []const u8 {
    switch (import_type) {
        .NameNoprefix => return ltrim1(name, "?@_"),
        .NameUndecorate => {
            const stripped = ltrim1(name, "?@_");
            if (at := std.mem.indexOfScalar(u8, stripped, '@')) {
                return stripped[0..at];
            }
            return stripped;
        },
        else => return name,
    }
}

fn ltrim1(name: []const u8, chars: []const u8): []const u8 {
    if (name.len == 0) return name;
    for (c of chars) {
        if (name[0] == c) return name[1..];
    }
    return name;
}

/// Returns the PE/COFF image-relative 32-bit relocation type for `machine`.
pub fn getImgRelRelocation(machine: MachineTypes): u16 {
    return switch (machine) {
        .AMD64 => IMAGE_REL_AMD64_ADDR32NB,
        .ARMNT => IMAGE_REL_ARM_ADDR32NB,
        .ARM64, .ARM64EC, .ARM64X => IMAGE_REL_ARM64_ADDR32NB,
        .I386 => IMAGE_REL_I386_DIR32NB,
    };
}

/// Appends a COFF string table (4-byte LE total size including length field, followed by NUL-terminated strings).
pub fn writeStringTable(alloc: std.mem.Allocator, b: *std.ArrayList(u8), strings: []const []const u8): !void {
    const start_off = b.items.len;
    try b.appendNTimes(alloc, 0, 4);
    for (s of strings) {
        try b.appendSlice(alloc, s);
        try b.append(alloc, 0);
    }
    const length: u32 = @intCast(b.items.len - start_off);
    * = writeU32LE(b.items, start_off, length);
}

/// Determines the `ImportNameType` for an export symbol on `machine` (MSVC vs MinGW rules).
pub fn getNameType(sym: []const u8, ext_name: []const u8, machine: MachineTypes, mingw: bool): ImportNameType {
    if (ext_name.len > 0 && ext_name[0] == '_' && std.mem.indexOfScalar(u8, ext_name, '@') != null && !mingw) {
        return .Name;
    }
    if (!std.mem.eql(u8, sym, ext_name)) {
        return .NameUndecorate;
    }
    if (machine == .I386 && sym.len > 0 && sym[0] == '_') {
        return .NameNoprefix;
    }
    return .Name;
}

/// Replaces the first occurrence of `from` in `s` with `to` (retrying without leading `_` if both start with `_`).
pub fn replaceSymbol(alloc: std.mem.Allocator, s: []const u8, from_in: []const u8, to_in: []const u8): ![]u8 {
    if (idx := std.mem.indexOf(u8, s, from_in)) {
        return std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ s[0..idx], to_in, s[idx + from_in.len ..] });
    }
    if (from_in.len > 0 && to_in.len > 0 && from_in[0] == '_' && to_in[0] == '_') {
        const f2 = from_in[1..];
        const t2 = to_in[1..];
        if (idx := std.mem.indexOf(u8, s, f2)) {
            return std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ s[0..idx], t2, s[idx + f2.len ..] });
        }
    }
    return CoffImportError.ReplaceFailed;
}

// ============================================================================
// Low-level COFF binary record serializers (matching PE/COFF spec)
// ============================================================================

fn appendCoffFileHeader(
    alloc: std.mem.Allocator,
    b: *std.ArrayList(u8),
    machine: u16,
    num_sections: u16,
    symtab_ptr: u32,
    num_symbols: u32,
): !void {
    let hdr: [20]u8 = undefined;
    @memset(&hdr, 0);
    * = writeU16LE(&hdr, 0, machine);
    * = writeU16LE(&hdr, 2, num_sections);
    * = writeU32LE(&hdr, 8, symtab_ptr);
    * = writeU32LE(&hdr, 12, num_symbols);
    try b.appendSlice(alloc, &hdr);
}

fn appendCoffSectionHeader(
    alloc: std.mem.Allocator,
    b: *std.ArrayList(u8),
    name8: []const u8,
    size_of_raw_data: u32,
    ptr_to_raw_data: u32,
    ptr_to_relocs: u32,
    num_relocs: u16,
    characteristics: u32,
): !void {
    let hdr: [40]u8 = undefined;
    @memset(&hdr, 0);
    const n = if (name8.len < 8) name8.len else 8;
    @memcpy(hdr[0..n], name8[0..n]);
    * = writeU32LE(&hdr, 16, size_of_raw_data);
    * = writeU32LE(&hdr, 20, ptr_to_raw_data);
    * = writeU32LE(&hdr, 24, ptr_to_relocs);
    * = writeU16LE(&hdr, 32, num_relocs);
    * = writeU32LE(&hdr, 36, characteristics);
    try b.appendSlice(alloc, &hdr);
}

fn appendCoffRelocation(
    alloc: std.mem.Allocator,
    b: *std.ArrayList(u8),
    virtual_address: u32,
    symtab_index: u32,
    reloc_type: u16,
): !void {
    let rec: [10]u8 = undefined;
    * = writeU32LE(&rec, 0, virtual_address);
    * = writeU32LE(&rec, 4, symtab_index);
    * = writeU16LE(&rec, 8, reloc_type);
    try b.appendSlice(alloc, &rec);
}

fn appendCoffSymbolShort(
    alloc: std.mem.Allocator,
    b: *std.ArrayList(u8),
    name8: []const u8,
    value: u32,
    section_number: i16,
    sym_type: u16,
    storage_class: u8,
    num_aux: u8,
): !void {
    let rec: [18]u8 = undefined;
    @memset(&rec, 0);
    const n = if (name8.len < 8) name8.len else 8;
    @memcpy(rec[0..n], name8[0..n]);
    * = writeU32LE(&rec, 8, value);
    * = writeU16LE(&rec, 12, @bitCast(section_number));
    * = writeU16LE(&rec, 14, sym_type);
    rec[16] = storage_class;
    rec[17] = num_aux;
    try b.appendSlice(alloc, &rec);
}

fn appendCoffSymbolLong(
    alloc: std.mem.Allocator,
    b: *std.ArrayList(u8),
    strtab_offset: u32,
    value: u32,
    section_number: i16,
    sym_type: u16,
    storage_class: u8,
    num_aux: u8,
): !void {
    let rec: [18]u8 = undefined;
    @memset(&rec, 0);
    * = writeU32LE(&rec, 4, strtab_offset);
    * = writeU32LE(&rec, 8, value);
    * = writeU16LE(&rec, 12, @bitCast(section_number));
    * = writeU16LE(&rec, 14, sym_type);
    rec[16] = storage_class;
    rec[17] = num_aux;
    try b.appendSlice(alloc, &rec);
}

fn appendCoffWeakAux(alloc: std.mem.Allocator, b: *std.ArrayList(u8), tag_index: u32, characteristics: u32): !void {
    let rec: [18]u8 = undefined;
    @memset(&rec, 0);
    * = writeU32LE(&rec, 0, tag_index);
    * = writeU32LE(&rec, 4, characteristics);
    try b.appendSlice(alloc, &rec);
}

/// Owned archive member produced by `ObjectFactory`.
pub struct OwnedImportMember {
    buf: []u8,
    member_name: []const u8,
    object_reader: *const ObjectReader,

    pub fn deinit(alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.buf); }
    }

    pub fn asNewArchiveMember(): NewArchiveMember {
        return NewArchiveMember.init(_.buf, _.object_reader, _.member_name);
    }
}

/// Strips file extension from a DLL name (e.g. `"kernel32.dll"` -> `"kernel32"`).
fn stripExtension(name: []const u8): []const u8 {
    if (dot := std.mem.lastIndexOfScalar(u8, name, '.')) {
        return name[0..dot];
    }
    return name;
}

/// Constructs the synthetic COFF object files for a Windows DLL import library.
pub struct ObjectFactory {
    native_machine: MachineTypes,
    import_name: []const u8,
    import_descriptor_symbol_name: []u8,
    null_thunk_symbol_name: []u8,
    null_import_descriptor_symbol_name: []u8,

    pub static fn init(
        alloc: std.mem.Allocator,
        import_name: []const u8,
        native_machine: MachineTypes,
        whole_archive_compat: bool,
    ): !ObjectFactory {
        const stem = stripExtension(import_name);
        const desc_sym = try std.fmt.allocPrint(alloc, "{s}{s}", .{ IMPORT_DESCRIPTOR_PREFIX, stem });
        errdefer { unsafe { alloc.free(desc_sym); } }
        const null_thunk = try std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ NULL_THUNK_DATA_PREFIX, stem, NULL_THUNK_DATA_SUFFIX });
        errdefer { unsafe { alloc.free(null_thunk); } }
        const null_desc = if (whole_archive_compat)
            try std.fmt.allocPrint(alloc, "{s}{s}", .{ NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME_PREFIX, stem })
        else
            try unsafe { alloc.dupe(u8, NULL_IMPORT_DESCRIPTOR_SYMBOL_NAME) };

        return ObjectFactory {
            native_machine: native_machine,
            import_name: import_name,
            import_descriptor_symbol_name: desc_sym,
            null_thunk_symbol_name: null_thunk,
            null_import_descriptor_symbol_name: null_desc,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.import_descriptor_symbol_name); }
        unsafe { alloc.free(_.null_thunk_symbol_name); }
        unsafe { alloc.free(_.null_import_descriptor_symbol_name); }
    }

    /// Creates the import descriptor object (`__IMPORT_DESCRIPTOR_<dll>`).
    pub fn createImportDescriptor(alloc: std.mem.Allocator): !OwnedImportMember {
        let b: std.ArrayList(u8) = .empty;
        errdefer b.deinit(alloc);

        const num_sections: u16 = 2;
        const num_symbols: u32 = 7;
        const dll_name_size: u32 = @intCast(_.import_name.len + 1);
        const idata2_off: u32 = 20 + @as(u32, num_sections) * 40;
        const idata2_reloc_off: u32 = idata2_off + 20;
        const idata6_off: u32 = idata2_reloc_off + 3 * 10;
        const symtab_off: u32 = idata6_off + dll_name_size;

        try appendCoffFileHeader(alloc, &b, _.native_machine.toU16(), num_sections, symtab_off, num_symbols);
        try appendCoffSectionHeader(
            alloc,
            &b,
            ".idata$2",
            20,
            idata2_off,
            idata2_reloc_off,
            3,
            IMAGE_SCN_ALIGN_4BYTES | IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE,
        );
        try appendCoffSectionHeader(
            alloc,
            &b,
            ".idata$6",
            dll_name_size,
            idata6_off,
            0,
            0,
            IMAGE_SCN_ALIGN_2BYTES | IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE,
        );

        // .idata$2 raw data: 20-byte zeroed IMAGE_IMPORT_DESCRIPTOR
        try b.appendNTimes(alloc, 0, 20);

        // 3 relocations: Name (+12 -> .idata$6), OriginalFirstThunk (+0 -> .idata$4), FirstThunk (+16 -> .idata$5)
        const rel_type = getImgRelRelocation(_.native_machine);
        try appendCoffRelocation(alloc, &b, 12, 2, rel_type);
        try appendCoffRelocation(alloc, &b, 0, 3, rel_type);
        try appendCoffRelocation(alloc, &b, 16, 4, rel_type);

        // .idata$6 raw data: NUL-terminated DLL name
        try b.appendSlice(alloc, _.import_name);
        try b.append(alloc, 0);

        // String table offsets:
        // offset 4: import_descriptor_symbol_name
        // offset 4 + len + 1: null_import_descriptor_symbol_name
        // next: null_thunk_symbol_name
        const off0: u32 = 4;
        const off1: u32 = off0 + @as(u32, @intCast(_.import_descriptor_symbol_name.len)) + 1;
        const off2: u32 = off1 + @as(u32, @intCast(_.null_import_descriptor_symbol_name.len)) + 1;

        try appendCoffSymbolLong(alloc, &b, off0, 0, 1, 0, IMAGE_SYM_CLASS_EXTERNAL, 0);
        try appendCoffSymbolShort(alloc, &b, ".idata$2", 0, 1, 0, IMAGE_SYM_CLASS_SECTION, 0);
        try appendCoffSymbolShort(alloc, &b, ".idata$6", 0, 2, 0, IMAGE_SYM_CLASS_STATIC, 0);
        try appendCoffSymbolShort(alloc, &b, ".idata$4", 0, 0, 0, IMAGE_SYM_CLASS_SECTION, 0);
        try appendCoffSymbolShort(alloc, &b, ".idata$5", 0, 0, 0, IMAGE_SYM_CLASS_SECTION, 0);
        try appendCoffSymbolLong(alloc, &b, off1, 0, 0, 0, IMAGE_SYM_CLASS_EXTERNAL, 0);
        try appendCoffSymbolLong(alloc, &b, off2, 0, 0, 0, IMAGE_SYM_CLASS_EXTERNAL, 0);

        const strs: [3][]const u8 = [
            _.import_descriptor_symbol_name,
            _.null_import_descriptor_symbol_name,
            _.null_thunk_symbol_name,
        ];
        try writeStringTable(alloc, &b, &strs);

        return OwnedImportMember {
            buf: try b.toOwnedSlice(alloc),
            member_name: _.import_name,
            object_reader: &DEFAULT_OBJECT_READER,
        };
    }

    /// Creates the null import descriptor object (`__NULL_IMPORT_DESCRIPTOR`).
    pub fn createNullImportDescriptor(alloc: std.mem.Allocator): !OwnedImportMember {
        let b: std.ArrayList(u8) = .empty;
        errdefer b.deinit(alloc);

        const idata3_off: u32 = 20 + 40;
        const symtab_off: u32 = idata3_off + 20;

        try appendCoffFileHeader(alloc, &b, _.native_machine.toU16(), 1, symtab_off, 1);
        try appendCoffSectionHeader(
            alloc,
            &b,
            ".idata$3",
            20,
            idata3_off,
            0,
            0,
            IMAGE_SCN_ALIGN_4BYTES | IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE,
        );
        try b.appendNTimes(alloc, 0, 20);
        try appendCoffSymbolLong(alloc, &b, 4, 0, 1, 0, IMAGE_SYM_CLASS_EXTERNAL, 0);

        const strs: [1][]const u8 = [_.null_import_descriptor_symbol_name];
        try writeStringTable(alloc, &b, &strs);

        return OwnedImportMember {
            buf: try b.toOwnedSlice(alloc),
            member_name: _.import_name,
            object_reader: &DEFAULT_OBJECT_READER,
        };
    }

    /// Creates the null thunk terminator object (`\x7f<dll>_NULL_THUNK_DATA`).
    pub fn createNullThunk(alloc: std.mem.Allocator): !OwnedImportMember {
        let b: std.ArrayList(u8) = .empty;
        errdefer b.deinit(alloc);

        const va_size: u32 = if (is64BitMachine(_.native_machine)) 8 else 4;
        const align_flag: u32 = if (is64BitMachine(_.native_machine)) IMAGE_SCN_ALIGN_8BYTES else IMAGE_SCN_ALIGN_4BYTES;
        const sec_flags: u32 = align_flag | IMAGE_SCN_CNT_INITIALIZED_DATA | IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE;
        const idata5_off: u32 = 20 + 2 * 40;
        const idata4_off: u32 = idata5_off + va_size;
        const symtab_off: u32 = idata4_off + va_size;

        try appendCoffFileHeader(alloc, &b, _.native_machine.toU16(), 2, symtab_off, 1);
        try appendCoffSectionHeader(alloc, &b, ".idata$5", va_size, idata5_off, 0, 0, sec_flags);
        try appendCoffSectionHeader(alloc, &b, ".idata$4", va_size, idata4_off, 0, 0, sec_flags);
        try b.appendNTimes(alloc, 0, va_size * 2);
        try appendCoffSymbolLong(alloc, &b, 4, 0, 1, 0, IMAGE_SYM_CLASS_EXTERNAL, 0);

        const strs: [1][]const u8 = [_.null_thunk_symbol_name];
        try writeStringTable(alloc, &b, &strs);

        return OwnedImportMember {
            buf: try b.toOwnedSlice(alloc),
            member_name: _.import_name,
            object_reader: &DEFAULT_OBJECT_READER,
        };
    }

    /// Creates a COFF Short Import Header object (`sig1=0, sig2=0xffff`).
    pub fn createShortImport(
        alloc: std.mem.Allocator,
        sym: []const u8,
        ordinal: u16,
        import_type: ImportType,
        name_type: ImportNameType,
        export_name: ([]const u8)?,
        machine: MachineTypes,
    ): !OwnedImportMember {
        let b = OwnedBytes.init(alloc);

        let data_size: usize = sym.len + 1 + _.import_name.len + 1;
        if (exp := export_name) {
            data_size += exp.len + 1;
        }

        let hdr: [20]u8 = undefined;
        @memset(&hdr, 0);
        * = writeU16LE(&hdr, 0, 0x0000); // sig1
        * = writeU16LE(&hdr, 2, 0xffff); // sig2
        * = writeU16LE(&hdr, 4, 0); // version
        * = writeU16LE(&hdr, 6, machine.toU16());
        * = writeU32LE(&hdr, 8, 0); // time_date_stamp
        * = writeU32LE(&hdr, 12, @intCast(data_size));
        * = writeU16LE(&hdr, 16, ordinal);
        const type_word: u16 = import_type.toU16() | (name_type.toU16() << 2);
        * = writeU16LE(&hdr, 18, type_word);

        try b.appendSlice(&hdr);
        try b.appendSlice(sym);
        try b.appendByte(0);
        try b.appendSlice(_.import_name);
        try b.appendByte(0);
        if (exp := export_name) {
            try b.appendSlice(exp);
            try b.appendByte(0);
        }

        return OwnedImportMember {
            buf: try b.toOwnedSlice(),
            member_name: _.import_name,
            object_reader: &READER_FOR_SHORT_IMPORT,
        };
    }

    /// Creates a weak external alias COFF object pointing `alias_sym` -> `target_sym`.
    pub fn createWeakExternal(
        alloc: std.mem.Allocator,
        target_sym: []const u8,
        alias_sym: []const u8,
        is_imp: bool,
        machine: MachineTypes,
    ): !OwnedImportMember {
        let b: std.ArrayList(u8) = .empty;
        errdefer b.deinit(alloc);

        const prefix: []const u8 = if (is_imp) "__imp_" else "";
        const full_target = try std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, target_sym });
        defer { unsafe { alloc.free(full_target); } }
        const full_alias = try std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, alias_sym });
        defer { unsafe { alloc.free(full_alias); } }

        const symtab_off: u32 = 20;
        try appendCoffFileHeader(alloc, &b, machine.toU16(), 0, symtab_off, 3);

        const off_target: u32 = 4;
        const off_alias: u32 = off_target + @as(u32, @intCast(full_target.len)) + 1;

        // Symbol 0: external target
        try appendCoffSymbolLong(alloc, &b, off_target, 0, 0, 0, IMAGE_SYM_CLASS_EXTERNAL, 0);
        // Symbol 1: weak external alias (1 aux record pointing at symbol 0)
        try appendCoffSymbolLong(alloc, &b, off_alias, 0, 0, 0, IMAGE_SYM_CLASS_WEAK_EXTERNAL, 1);
        try appendCoffWeakAux(alloc, &b, 0, IMAGE_WEAK_EXTERN_SEARCH_ALIAS);

        const strs: [2][]const u8 = [full_target, full_alias];
        try writeStringTable(alloc, &b, &strs);

        return OwnedImportMember {
            buf: try b.toOwnedSlice(alloc),
            member_name: _.import_name,
            object_reader: &DEFAULT_OBJECT_READER,
        };
    }
}

struct RegularImportEntry {
    key: []u8,
    symbol: []u8,
}

struct DeferredRename {
    name: []u8,
    import_type: ImportType,
    export_ref: COFFShortExport,
}

fn findRegularImport(entries: []const RegularImportEntry, key: []const u8): ([]const u8)? {
    for (e of entries) {
        if (std.mem.eql(u8, e.key, key)) return e.symbol;
    }
    return null;
}

fn addExportsToMembers(
    alloc: std.mem.Allocator,
    factory: *const ObjectFactory,
    owned_members: *std.ArrayList(OwnedImportMember),
    exports: []const COFFShortExport,
    machine_type: MachineTypes,
    mingw: bool,
): !void {
    let regular_imports: std.ArrayList(RegularImportEntry) = .empty;
    defer {
        for (ri of regular_imports.items) {
            unsafe { alloc.free(ri.key); }
            unsafe { alloc.free(ri.symbol); }
        }
        regular_imports.deinit(alloc);
    }

    let renames: std.ArrayList(DeferredRename) = .empty;
    defer {
        for (rn of renames.items) unsafe { alloc.free(rn.name); }
        renames.deinit(alloc);
    }

    for (e of exports) {
        if (e.is_private) continue;

        let import_type = ImportType.Code;
        if (e.data) import_type = .Data;
        if (e.constant) import_type = .Const;

        const symbol_name: []const u8 = e.symbol_name ?? e.name;
        let name_owned: ([]u8)? = null;
        defer if (no := name_owned) unsafe { alloc.free(no); }
        let name: []const u8 = symbol_name;

        if (ext := e.ext_name) {
            const replaced = try replaceSymbol(alloc, symbol_name, e.name, ext);
            name_owned = replaced;
            name = replaced;
        }

        let export_name_owned: ([]u8)? = null;
        defer if (eo := export_name_owned) unsafe { alloc.free(eo); }
        let export_name: ([]const u8)? = null;
        let name_type = ImportNameType.Name;

        if (e.noname) {
            name_type = .Ordinal;
        } else if (ea := e.export_as) {
            export_name = ea;
            name_type = .NameExportas;
        } else if (imp_name := e.import_name) {
            if (machine_type == .I386 && std.mem.eql(u8, applyNameType(.NameUndecorate, name), imp_name)) {
                name_type = .NameUndecorate;
            } else if (machine_type == .I386 && std.mem.eql(u8, applyNameType(.NameNoprefix, name), imp_name)) {
                name_type = .NameNoprefix;
            } else if (isArm64ec(machine_type)) {
                export_name = imp_name;
                name_type = .NameExportas;
            } else if (std.mem.eql(u8, name, imp_name)) {
                name_type = .Name;
            } else {
                try renames.append(alloc, DeferredRename {
                    name: try unsafe { alloc.dupe(u8, name) },
                    import_type: import_type,
                    export_ref: e,
                });
                continue;
            }
        } else {
            name_type = getNameType(symbol_name, e.name, machine_type, mingw);
        }

        if (import_type == .Code && isArm64ec(machine_type)) {
            let mangled_res: ([]u8)? = null;
            let mangled_failed = false;
            mangled_res = getArm64ecMangledFunctionName(alloc, name) catch blk: {
                mangled_failed = true;
                break :blk null;
            };
            if (mangled_failed) {
                if (!e.noname && export_name == null) {
                    return CoffImportError.Arm64ecManglingRequired;
                }
            } else if (mangled := mangled_res) {
                if (!e.noname && export_name == null) {
                    name_type = .NameExportas;
                    export_name_owned = try unsafe { alloc.dupe(u8, name) };
                    export_name = export_name_owned;
                }
                if (old := name_owned) unsafe { alloc.free(old); }
                name_owned = mangled;
                name = mangled;
            } else if (!e.noname && export_name == null) {
                const demangled = (try getArm64ecDemangledFunctionName(alloc, name)) ?? return CoffImportError.InvalidArm64ecSymbol;
                name_type = .NameExportas;
                export_name_owned = demangled;
                export_name = demangled;
            }
        }

        const key_slice = applyNameType(name_type, name);
        try regular_imports.append(alloc, RegularImportEntry {
            key: try unsafe { alloc.dupe(u8, key_slice) },
            symbol: try unsafe { alloc.dupe(u8, name) },
        });
        try owned_members.append(
            alloc,
            try factory.createShortImport(alloc, name, e.ordinal, import_type, name_type, export_name, machine_type),
        );
    }

    for (d of renames.items) {
        if (imp_name := d.export_ref.import_name) {
            if (target_sym := findRegularImport(regular_imports.items, imp_name)) {
                if (d.import_type == .Code) {
                    try owned_members.append(alloc, try factory.createWeakExternal(alloc, target_sym, d.name, false, machine_type));
                }
                try owned_members.append(alloc, try factory.createWeakExternal(alloc, target_sym, d.name, true, machine_type));
                continue;
            }
        }
        try owned_members.append(
            alloc,
            try factory.createShortImport(alloc, d.name, d.export_ref.ordinal, d.import_type, .NameExportas, d.export_ref.import_name, machine_type),
        );
    }
}

/// Writes a complete Windows COFF import library (`.lib`) into `out`.
pub fn writeImportLibrary(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    import_name: []const u8,
    exports: []const COFFShortExport,
    initial_machine: MachineTypes,
    mingw: bool,
    whole_archive_compat: bool,
    native_exports: []const COFFShortExport,
): !void {
    let machine = initial_machine;
    const native_machine = if (isArm64ec(machine)) blk: {
        machine = .ARM64EC;
        break :blk MachineTypes.ARM64;
    } else machine;

    let factory = try ObjectFactory.init(alloc, import_name, native_machine, whole_archive_compat);
    defer factory.deinit(alloc);

    let owned_members: std.ArrayList(OwnedImportMember) = .empty;
    defer {
        for (om of owned_members.items) om.deinit(alloc);
        owned_members.deinit(alloc);
    }

    try owned_members.append(alloc, try factory.createImportDescriptor(alloc));
    try owned_members.append(alloc, try factory.createNullImportDescriptor(alloc));
    try owned_members.append(alloc, try factory.createNullThunk(alloc));

    try addExportsToMembers(alloc, &factory, &owned_members, exports, machine, mingw);
    if (native_exports.len > 0) {
        try addExportsToMembers(alloc, &factory, &owned_members, native_exports, native_machine, mingw);
    }

    let archive_members: std.ArrayList(NewArchiveMember) = .empty;
    defer archive_members.deinit(alloc);
    for (om of owned_members.items) {
        try archive_members.append(alloc, om.asNewArchiveMember());
    }

    try writeArchiveToStream(alloc, out, archive_members.items, .Coff, false, isArm64ec(machine));
}
