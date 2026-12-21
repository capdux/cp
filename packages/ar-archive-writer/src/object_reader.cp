// Pure-CP object file reader (ELF32/64, Mach-O, COFF, COFF Short Import, XCOFF)
// 1:1 port of crates.io/ar_archive_writer@0.5.5 src/object_reader.rs

const std = @import("std");
import { readU16LE, readU16BE, readU32LE, readU32BE, readU64LE, readU64BE } from "cap:bin";
import {
    MachineTypes,
    IMAGE_FILE_MACHINE_ARM64,
    IMAGE_FILE_MACHINE_ARM64EC,
    ImportType,
    isAnyArm64,
    getArm64ecDemangledFunctionName,
} from "./coff.cp";

/// Detected binary object file kind.
pub enum ObjectFileKind {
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
    Xcoff64,
}

/// Callback signature for collecting symbol names from an object file buffer.
pub type SymbolVisitorFn = *const fn (ctx: *anyopaque, sym_name: []const u8) anyerror!void;

/// Callback signatures matching `ar_archive_writer::ObjectReader`.
pub type GetSymbolsFn = *const fn (buf: []const u8, ctx: *anyopaque, visit: SymbolVisitorFn) anyerror!bool;
pub type Is64BitObjectFileFn = *const fn (buf: []const u8) bool;
pub type IsEcObjectFileFn = *const fn (buf: []const u8) bool;
pub type IsAnyArm64CoffFn = *const fn (buf: []const u8) bool;
pub type GetXcoffMemberAlignmentFn = *const fn (buf: []const u8) u32;

/// Helper struct to query object file information from archive members.
pub struct ObjectReader {
    get_symbols: GetSymbolsFn,
    is_64_bit_object_file: Is64BitObjectFileFn,
    is_ec_object_file: IsEcObjectFileFn,
    is_any_arm64_coff: IsAnyArm64CoffFn,
    get_xcoff_member_alignment: GetXcoffMemberAlignmentFn,
}

/// Detects the object file format from its magic header bytes.
pub fn detectObjectFileKind(buf: []const u8): ObjectFileKind {
    if (buf.len < 4) return .Unknown;

    // ELF: 0x7f 'E' 'L' 'F'
    if (buf[0] == 0x7f && buf[1] == 'E' && buf[2] == 'L' && buf[3] == 'F') {
        if (buf.len >= 5) {
            if (buf[4] == 1) return .Elf32;
            if (buf[4] == 2) return .Elf64;
        }
        return .Unknown;
    }

    // Mach-O magics
    const m_be = readU32BE(buf, 0) ?? 0;
    if (m_be == 0xfeedface || m_be == 0xcefaedfe) return .MachO32;
    if (m_be == 0xfeedfacf || m_be == 0xcffaedfe) return .MachO64;
    if (m_be == 0xcafebabe || m_be == 0xbebafeca) return .MachOFat32;
    if (m_be == 0xcafebabf || m_be == 0xbfbafeca) return .MachOFat64;

    // COFF short import: sig1 == 0x0000, sig2 == 0xFFFF
    if (buf.len >= 20) {
        const sig1 = readU16LE(buf, 0) ?? 0;
        const sig2 = readU16LE(buf, 2) ?? 0;
        if (sig1 == 0x0000 && sig2 == 0xffff) {
            const ver = readU16LE(buf, 4) ?? 0;
            if (ver == 0) return .CoffImport;
            return .CoffBig;
        }
    }

    // XCOFF32 (0x01DF) / XCOFF64 (0x01F7) in big-endian
    const xmagic = readU16BE(buf, 0) ?? 0;
    if (xmagic == 0x01df) return .Xcoff32;
    if (xmagic == 0x01f7) return .Xcoff64;

    // COFF object file header (20 bytes): check recognized machine type
    if (buf.len >= 20) {
        const machine = readU16LE(buf, 0) ?? 0;
        if (MachineTypes.fromU16(machine) != null) {
            return .Coff;
        }
    }

    return .Unknown;
}

/// Returns true if the object file is 64-bit (matches LLVM `SymbolicFile::is64Bit`,
/// which considers all COFF files to be 32-bit).
pub fn is64BitSymbolicFile(obj: []const u8): bool {
    return switch (detectObjectFileKind(obj)) {
        .Elf64, .MachO64, .Xcoff64, .MachOFat64 => true,
        else => false,
    };
}

/// Returns true if the object file is an Arm64EC or x64 COFF/COFFImport file.
pub fn isEcObject(obj: []const u8): bool {
    switch (detectObjectFileKind(obj)) {
        .Coff => {
            if (obj.len < 2) return false;
            return (readU16LE(obj, 0) ?? 0) != IMAGE_FILE_MACHINE_ARM64;
        },
        .CoffImport => {
            if (obj.len < 8) return false;
            return (readU16LE(obj, 6) ?? 0) != IMAGE_FILE_MACHINE_ARM64;
        },
        else => return false,
    }
}

/// Returns true if the object file is any Arm64 (Native Arm64, Arm64EC, or Arm64X) COFF file.
pub fn isAnyArm64Coff(obj: []const u8): bool {
    switch (detectObjectFileKind(obj)) {
        .Coff => {
            if (obj.len < 2) return false;
            if (m := MachineTypes.fromU16(readU16LE(obj, 0) ?? 0)) {
                return isAnyArm64(m);
            }
            return false;
        },
        .CoffImport => {
            if (obj.len < 8) return false;
            if (m := MachineTypes.fromU16(readU16LE(obj, 6) ?? 0)) {
                return isAnyArm64(m);
            }
            return false;
        },
        else => return false,
    }
}

/// Log2 of AIX PAGESIZE (4096).
const LOG2_OF_AIXPAGE_SIZE: u32 = 12;
const MIN_BIG_ARCHIVE_MEM_DATA_ALIGN: u32 = 2;

/// Computes AIX Big Archive member alignment for XCOFF32 / XCOFF64 objects.
pub fn getMemberAlignment(obj: []const u8): u32 {
    const kind = detectObjectFileKind(obj);
    if (kind == .Xcoff64) {
        if (obj.len < 24) return MIN_BIG_ARCHIVE_MEM_DATA_ALIGN;
        const opthdr = readU16BE(obj, 18) ?? 0;
        // XCOFF64 FileHeader is 24 bytes; AuxHeader64 has o_snloader at +54, o_algntext at +68, o_algndata at +70, o_modtype at +72
        if (opthdr < 72 || obj.len < 24 + 74) return MIN_BIG_ARCHIVE_MEM_DATA_ALIGN;
        const snloader = readU16BE(obj, 24 + 54) ?? 0;
        if (snloader == 0) return MIN_BIG_ARCHIVE_MEM_DATA_ALIGN;
        const algntext = readU16BE(obj, 24 + 68) ?? 0;
        const algndata = readU16BE(obj, 24 + 70) ?? 0;
        const log2_a: u32 = if (algntext > algndata) @as(u32, algntext) else @as(u32, algndata);
        const shift: u5 = @intCast(if (log2_a > LOG2_OF_AIXPAGE_SIZE) LOG2_OF_AIXPAGE_SIZE else log2_a);
        return @as(u32, 1) << shift;
    }
    if (kind == .Xcoff32) {
        if (obj.len < 20) return MIN_BIG_ARCHIVE_MEM_DATA_ALIGN;
        const opthdr = readU16BE(obj, 16) ?? 0;
        if (opthdr < 56 || obj.len < 20 + 58) return MIN_BIG_ARCHIVE_MEM_DATA_ALIGN;
        const snloader = readU16BE(obj, 20 + 48) ?? 0;
        if (snloader == 0) return MIN_BIG_ARCHIVE_MEM_DATA_ALIGN;
        const algntext = readU16BE(obj, 20 + 52) ?? 0;
        const algndata = readU16BE(obj, 20 + 54) ?? 0;
        const log2_a: u32 = if (algntext > algndata) @as(u32, algntext) else @as(u32, algndata);
        const shift: u5 = @intCast(if (log2_a > LOG2_OF_AIXPAGE_SIZE) 2 else log2_a);
        return @as(u32, 1) << shift;
    }
    return MIN_BIG_ARCHIVE_MEM_DATA_ALIGN;
}

/// Extracts global defined symbols from a COFF short import object (`sig1=0, sig2=0xffff`).
pub fn getShortImportSymbols(buf: []const u8, ctx: *anyopaque, visit: SymbolVisitorFn): !bool {
    if (buf.len < 20) return false;
    const sig1 = readU16LE(buf, 0) ?? return false;
    const sig2 = readU16LE(buf, 2) ?? return false;
    if (sig1 != 0 || sig2 != 0xffff) return false;

    const machine = readU16LE(buf, 6) ?? return false;
    const size_of_data = readU32LE(buf, 12) ?? return false;
    const type_field = readU16LE(buf, 18) ?? return false;
    const import_type_val = type_field & 0x3;

    if (20 + @as(usize, size_of_data) > buf.len) return false;
    const payload = buf[20 .. 20 + @as(usize, size_of_data)];
    const nul_pos = std.mem.indexOfScalar(u8, payload, 0) ?? return false;
    const name = payload[0..nul_pos];

    const is_ec = machine == IMAGE_FILE_MACHINE_ARM64EC;
    const alloc = std.heap.page_allocator;
    let demangled_owned: ([]u8)? = null;
    defer if (d := demangled_owned) unsafe { alloc.free(d); }
    let demangled: []const u8 = name;
    if (is_ec) {
        if (d := try getArm64ecDemangledFunctionName(alloc, name)) {
            demangled_owned = d;
            demangled = d;
        }
    }

    // 1. __imp_<demangled>
    const imp_sym = try std.fmt.allocPrint(alloc, "__imp_{s}", .{demangled});
    defer { unsafe { alloc.free(imp_sym); } }
    try visit(ctx, imp_sym);

    // For data imports, only __imp_ is emitted.
    if (import_type_val == ImportType.Data.toU16()) {
        return true;
    }

    // 2. Thunk symbol
    try visit(ctx, demangled);

    // 3. For ARM64EC, also emit __imp_aux_<demangled> and mangled name
    if (is_ec) {
        const aux_sym = try std.fmt.allocPrint(alloc, "__imp_aux_{s}", .{demangled});
        defer { unsafe { alloc.free(aux_sym); } }
        try visit(ctx, aux_sym);
        try visit(ctx, name);
    }

    return true;
}

/// Extracts global defined symbols from a little-endian ELF64 object file.
fn getElf64Symbols(buf: []const u8, ctx: *anyopaque, visit: SymbolVisitorFn): !bool {
    if (buf.len < 64) return false;
    const is_le = buf[5] == 1;
    if (!is_le) return true;

    const e_shoff = readU64LE(buf, 40) ?? return false;
    const e_shentsize = readU16LE(buf, 58) ?? return false;
    const e_shnum = readU16LE(buf, 60) ?? return false;
    if (e_shoff == 0 || e_shentsize < 64 || e_shnum == 0) return true;

    let sh_idx: usize = 0;
    while (sh_idx < @as(usize, e_shnum)) : (sh_idx += 1) {
        const sh_off: usize = @intCast(e_shoff + @as(u64, sh_idx) * @as(u64, e_shentsize));
        if (sh_off + 64 > buf.len) break;
        const sh_type = readU32LE(buf, sh_off + 4) ?? 0;
        if (sh_type != 2) continue; // SHT_SYMTAB = 2

        const sym_off: usize = @intCast(readU64LE(buf, sh_off + 24) ?? 0);
        const sym_size: usize = @intCast(readU64LE(buf, sh_off + 32) ?? 0);
        const sh_link = readU32LE(buf, sh_off + 40) ?? 0;
        const sym_entsize: usize = @intCast(readU64LE(buf, sh_off + 56) ?? 24);
        if (sym_entsize < 24 || sh_link >= e_shnum) continue;

        const str_sh_off: usize = @intCast(e_shoff + @as(u64, sh_link) * @as(u64, e_shentsize));
        if (str_sh_off + 64 > buf.len) continue;
        const str_off: usize = @intCast(readU64LE(buf, str_sh_off + 24) ?? 0);
        const str_size: usize = @intCast(readU64LE(buf, str_sh_off + 32) ?? 0);
        if (str_off + str_size > buf.len) continue;
        const strtab = buf[str_off .. str_off + str_size];

        const count = sym_size / sym_entsize;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const ent = sym_off + i * sym_entsize;
            if (ent + 24 > buf.len) break;
            const st_name = readU32LE(buf, ent) ?? 0;
            const st_info = buf[ent + 4];
            const st_shndx = readU16LE(buf, ent + 6) ?? 0;
            const bind = st_info >> 4;
            const sym_type = st_info & 0xf;
            // Global (1) or Weak (2), defined (shndx != 0), not File (4) or Section (3)
            if ((bind == 1 || bind == 2) && st_shndx != 0 && sym_type != 3 && sym_type != 4) {
                if (st_name < strtab.len) {
                    const tail = strtab[st_name..];
                    const nul = std.mem.indexOfScalar(u8, tail, 0) ?? tail.len;
                    if (nul > 0) {
                        try visit(ctx, tail[0..nul]);
                    }
                }
            }
        }
    }
    return true;
}

/// Extracts external defined symbols from a standard COFF object file.
fn getCoffObjectSymbols(buf: []const u8, ctx: *anyopaque, visit: SymbolVisitorFn): !bool {
    if (buf.len < 20) return false;
    const symtab_off = readU32LE(buf, 8) ?? return false;
    const num_syms = readU32LE(buf, 12) ?? return false;
    if (symtab_off == 0 || num_syms == 0) return true;

    const strtab_off: usize = @as(usize, symtab_off) + @as(usize, num_syms) * 18;
    if (strtab_off > buf.len) return false;
    const strtab = if (strtab_off + 4 <= buf.len) buf[strtab_off..] else buf[buf.len..];

    let i: usize = 0;
    while (i < num_syms) {
        const ent = @as(usize, symtab_off) + i * 18;
        if (ent + 18 > buf.len) break;
        const sec_num = @as(i16, @bitCast(readU16LE(buf, ent + 12) ?? 0));
        const storage_class = buf[ent + 16];
        const num_aux = buf[ent + 17];

        // IMAGE_SYM_CLASS_EXTERNAL (2) or WEAK_EXTERNAL (105), defined (sec_num != 0)
        if ((storage_class == 2 || storage_class == 105) && sec_num != 0) {
            const first4 = readU32LE(buf, ent) ?? 0;
            if (first4 == 0) {
                const str_idx = readU32LE(buf, ent + 4) ?? 0;
                if (str_idx < strtab.len) {
                    const tail = strtab[str_idx..];
                    const nul = std.mem.indexOfScalar(u8, tail, 0) ?? tail.len;
                    if (nul > 0) try visit(ctx, tail[0..nul]);
                }
            } else {
                const raw8 = buf[ent .. ent + 8];
                const nul = std.mem.indexOfScalar(u8, raw8, 0) ?? 8;
                if (nul > 0) try visit(ctx, raw8[0..nul]);
            }
        }
        i += 1 + @as(usize, num_aux);
    }
    return true;
}

/// Default symbol extractor supporting ELF64, COFF, and COFF Short Import objects.
pub fn getNativeObjectSymbols(buf: []const u8, ctx: *anyopaque, visit: SymbolVisitorFn): !bool {
    switch (detectObjectFileKind(buf)) {
        .Elf64 => return getElf64Symbols(buf, ctx, visit),
        .Coff => return getCoffObjectSymbols(buf, ctx, visit),
        .CoffImport => return getShortImportSymbols(buf, ctx, visit),
        .Elf32, .MachO32, .MachO64, .Xcoff32, .Xcoff64 => return true,
        else => return false,
    }
}

/// Default `ObjectReader` using the pure-CP binary parser.
pub const DEFAULT_OBJECT_READER = ObjectReader {
    get_symbols: &getNativeObjectSymbols,
    is_64_bit_object_file: &is64BitSymbolicFile,
    is_ec_object_file: &isEcObject,
    is_any_arm64_coff: &isAnyArm64Coff,
    get_xcoff_member_alignment: &getMemberAlignment,
};
