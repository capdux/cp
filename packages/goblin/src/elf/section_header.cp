// goblin/src/elf/section_header.cp — ELF32/ELF64 Section Header parsing

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU32, greadU64, checkedAdd, checkedMul } from "../container.cp";
import { ByteRange, AddrRange } from "./program_header.cp";

pub const SIZEOF_SHDR32: usize = 40;
pub const SIZEOF_SHDR64: usize = 64;

// Special section indices (SHN_*)
pub const SHN_UNDEF: u32 = 0;
pub const SHN_LORESERVE: u32 = 0xff00;
pub const SHN_LOPROC: u32 = 0xff00;
pub const SHN_BEFORE: u32 = 0xff00;
pub const SHN_AFTER: u32 = 0xff01;
pub const SHN_HIPROC: u32 = 0xff1f;
pub const SHN_LOOS: u32 = 0xff20;
pub const SHN_HIOS: u32 = 0xff3f;
pub const SHN_ABS: u32 = 0xfff1;
pub const SHN_COMMON: u32 = 0xfff2;
pub const SHN_XINDEX: u32 = 0xffff;
pub const SHN_HIRESERVE: u32 = 0xffff;

// Section types (sh_type)
pub const SHT_NULL: u32 = 0;
pub const SHT_PROGBITS: u32 = 1;
pub const SHT_SYMTAB: u32 = 2;
pub const SHT_STRTAB: u32 = 3;
pub const SHT_RELA: u32 = 4;
pub const SHT_HASH: u32 = 5;
pub const SHT_DYNAMIC: u32 = 6;
pub const SHT_NOTE: u32 = 7;
pub const SHT_NOBITS: u32 = 8;
pub const SHT_REL: u32 = 9;
pub const SHT_SHLIB: u32 = 10;
pub const SHT_DYNSYM: u32 = 11;
pub const SHT_INIT_ARRAY: u32 = 14;
pub const SHT_FINI_ARRAY: u32 = 15;
pub const SHT_PREINIT_ARRAY: u32 = 16;
pub const SHT_GROUP: u32 = 17;
pub const SHT_SYMTAB_SHNDX: u32 = 18;
pub const SHT_RELR: u32 = 19;
pub const SHT_NUM: u32 = 20;
pub const SHT_LOOS: u32 = 0x60000000;
pub const SHT_GNU_ATTRIBUTES: u32 = 0x6ffffff5;
pub const SHT_GNU_HASH: u32 = 0x6ffffff6;
pub const SHT_GNU_LIBLIST: u32 = 0x6ffffff7;
pub const SHT_CHECKSUM: u32 = 0x6ffffff8;
pub const SHT_LOSUNW: u32 = 0x6ffffffa;
pub const SHT_SUNW_move: u32 = 0x6ffffffa;
pub const SHT_SUNW_COMDAT: u32 = 0x6ffffffb;
pub const SHT_SUNW_syminfo: u32 = 0x6ffffffc;
pub const SHT_GNU_VERDEF: u32 = 0x6ffffffd;
pub const SHT_GNU_VERNEED: u32 = 0x6ffffffe;
pub const SHT_GNU_VERSYM: u32 = 0x6fffffff;
pub const SHT_HISUNW: u32 = 0x6fffffff;
pub const SHT_HIOS: u32 = 0x6fffffff;
pub const SHT_LOPROC: u32 = 0x70000000;
pub const SHT_ARM_EXIDX: u32 = 0x70000001;
pub const SHT_ARM_PREEMPTMAP: u32 = 0x70000002;
pub const SHT_ARM_ATTRIBUTES: u32 = 0x70000003;
pub const SHT_X86_64_UNWIND: u32 = 0x70000001;
pub const SHT_HIPROC: u32 = 0x7fffffff;
pub const SHT_LOUSER: u32 = 0x80000000;
pub const SHT_HIUSER: u32 = 0x8fffffff;

// Section flags (sh_flags)
pub const SHF_WRITE: u64 = 1 << 0;
pub const SHF_ALLOC: u64 = 1 << 1;
pub const SHF_EXECINSTR: u64 = 1 << 2;
pub const SHF_MERGE: u64 = 1 << 4;
pub const SHF_STRINGS: u64 = 1 << 5;
pub const SHF_INFO_LINK: u64 = 1 << 6;
pub const SHF_LINK_ORDER: u64 = 1 << 7;
pub const SHF_OS_NONCONFORMING: u64 = 1 << 8;
pub const SHF_GROUP: u64 = 1 << 9;
pub const SHF_TLS: u64 = 1 << 10;
pub const SHF_COMPRESSED: u64 = 1 << 11;
pub const SHF_MASKOS: u64 = 0x0ff00000;
pub const SHF_MASKPROC: u64 = 0xf0000000;
pub const SHF_ORDERED: u64 = 1 << 30;
pub const SHF_EXCLUDE: u64 = 1 << 31;

// Section group flags
pub const GRP_COMDAT: u32 = 0x1;

pub fn shtToStr(sht: u32): []const u8 {
    switch (sht) {
        SHT_NULL => return "SHT_NULL",
        SHT_PROGBITS => return "SHT_PROGBITS",
        SHT_SYMTAB => return "SHT_SYMTAB",
        SHT_STRTAB => return "SHT_STRTAB",
        SHT_RELA => return "SHT_RELA",
        SHT_HASH => return "SHT_HASH",
        SHT_DYNAMIC => return "SHT_DYNAMIC",
        SHT_NOTE => return "SHT_NOTE",
        SHT_NOBITS => return "SHT_NOBITS",
        SHT_REL => return "SHT_REL",
        SHT_SHLIB => return "SHT_SHLIB",
        SHT_DYNSYM => return "SHT_DYNSYM",
        SHT_INIT_ARRAY => return "SHT_INIT_ARRAY",
        SHT_FINI_ARRAY => return "SHT_FINI_ARRAY",
        SHT_PREINIT_ARRAY => return "SHT_PREINIT_ARRAY",
        SHT_GROUP => return "SHT_GROUP",
        SHT_SYMTAB_SHNDX => return "SHT_SYMTAB_SHNDX",
        SHT_RELR => return "SHT_RELR",
        SHT_GNU_ATTRIBUTES => return "SHT_GNU_ATTRIBUTES",
        SHT_GNU_HASH => return "SHT_GNU_HASH",
        SHT_GNU_LIBLIST => return "SHT_GNU_LIBLIST",
        SHT_CHECKSUM => return "SHT_CHECKSUM",
        SHT_GNU_VERDEF => return "SHT_GNU_VERDEF",
        SHT_GNU_VERNEED => return "SHT_GNU_VERNEED",
        SHT_GNU_VERSYM => return "SHT_GNU_VERSYM",
        else => return "UNKNOWN_SHT",
    }
}

/// 32-bit ELF Section Header.
pub struct SectionHeader32 {
    pub sh_name: u32;
    pub sh_type: u32;
    pub sh_flags: u32;
    pub sh_addr: u32;
    pub sh_offset: u32;
    pub sh_size: u32;
    pub sh_link: u32;
    pub sh_info: u32;
    pub sh_addralign: u32;
    pub sh_entsize: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !SectionHeader32 {
        const sh_name = try greadU32(bytes, offset, endian);
        const sh_type = try greadU32(bytes, offset, endian);
        const sh_flags = try greadU32(bytes, offset, endian);
        const sh_addr = try greadU32(bytes, offset, endian);
        const sh_offset = try greadU32(bytes, offset, endian);
        const sh_size = try greadU32(bytes, offset, endian);
        const sh_link = try greadU32(bytes, offset, endian);
        const sh_info = try greadU32(bytes, offset, endian);
        const sh_addralign = try greadU32(bytes, offset, endian);
        const sh_entsize = try greadU32(bytes, offset, endian);
        return SectionHeader32{
            sh_name: sh_name,
            sh_type: sh_type,
            sh_flags: sh_flags,
            sh_addr: sh_addr,
            sh_offset: sh_offset,
            sh_size: sh_size,
            sh_link: sh_link,
            sh_info: sh_info,
            sh_addralign: sh_addralign,
            sh_entsize: sh_entsize,
        };
    }

    pub fn toSectionHeader(): SectionHeader {
        return SectionHeader{
            sh_name: @as(usize, _.sh_name),
            sh_type: _.sh_type,
            sh_flags: @as(u64, _.sh_flags),
            sh_addr: @as(u64, _.sh_addr),
            sh_offset: @as(u64, _.sh_offset),
            sh_size: @as(u64, _.sh_size),
            sh_link: _.sh_link,
            sh_info: _.sh_info,
            sh_addralign: @as(u64, _.sh_addralign),
            sh_entsize: @as(u64, _.sh_entsize),
        };
    }
}

/// 64-bit ELF Section Header.
pub struct SectionHeader64 {
    pub sh_name: u32;
    pub sh_type: u32;
    pub sh_flags: u64;
    pub sh_addr: u64;
    pub sh_offset: u64;
    pub sh_size: u64;
    pub sh_link: u32;
    pub sh_info: u32;
    pub sh_addralign: u64;
    pub sh_entsize: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !SectionHeader64 {
        const sh_name = try greadU32(bytes, offset, endian);
        const sh_type = try greadU32(bytes, offset, endian);
        const sh_flags = try greadU64(bytes, offset, endian);
        const sh_addr = try greadU64(bytes, offset, endian);
        const sh_offset = try greadU64(bytes, offset, endian);
        const sh_size = try greadU64(bytes, offset, endian);
        const sh_link = try greadU32(bytes, offset, endian);
        const sh_info = try greadU32(bytes, offset, endian);
        const sh_addralign = try greadU64(bytes, offset, endian);
        const sh_entsize = try greadU64(bytes, offset, endian);
        return SectionHeader64{
            sh_name: sh_name,
            sh_type: sh_type,
            sh_flags: sh_flags,
            sh_addr: sh_addr,
            sh_offset: sh_offset,
            sh_size: sh_size,
            sh_link: sh_link,
            sh_info: sh_info,
            sh_addralign: sh_addralign,
            sh_entsize: sh_entsize,
        };
    }

    pub fn toSectionHeader(): SectionHeader {
        return SectionHeader{
            sh_name: @as(usize, _.sh_name),
            sh_type: _.sh_type,
            sh_flags: _.sh_flags,
            sh_addr: _.sh_addr,
            sh_offset: _.sh_offset,
            sh_size: _.sh_size,
            sh_link: _.sh_link,
            sh_info: _.sh_info,
            sh_addralign: _.sh_addralign,
            sh_entsize: _.sh_entsize,
        };
    }
}

/// Unified platform-independent ELF Section Header.
pub struct SectionHeader {
    pub sh_name: usize;
    pub sh_type: u32;
    pub sh_flags: u64;
    pub sh_addr: u64;
    pub sh_offset: u64;
    pub sh_size: u64;
    pub sh_link: u32;
    pub sh_info: u32;
    pub sh_addralign: u64;
    pub sh_entsize: u64;

    pub static fn empty(): SectionHeader {
        return SectionHeader{
            sh_name: 0,
            sh_type: SHT_NULL,
            sh_flags: 0,
            sh_addr: 0,
            sh_offset: 0,
            sh_size: 0,
            sh_link: 0,
            sh_info: 0,
            sh_addralign: 0,
            sh_entsize: 0,
        };
    }

    pub static fn size(ctx: Ctx): usize {
        return if (ctx.isBig()) SIZEOF_SHDR64 else SIZEOF_SHDR32;
    }

    pub static fn parseOne(bytes: []const u8, offset: *usize, ctx: Ctx): !SectionHeader {
        if (ctx.isBig()) {
            const s64 = try SectionHeader64.parse(bytes, offset, ctx.le);
            return s64.toSectionHeader();
        }
        const s32 = try SectionHeader32.parse(bytes, offset, ctx.le);
        return s32.toSectionHeader();
    }

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        count: usize,
        ctx: Ctx,
    ): !std.ArrayListUnmanaged(SectionHeader) {
        let out = std.ArrayListUnmanaged(SectionHeader).empty;
        errdefer out.deinit(allocator);
        if (count == 0) return out;

        const ent_size = SectionHeader.size(ctx);
        const total = try checkedMul(count, ent_size);
        const end = try checkedAdd(offset, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = offset + 0;
        let i: usize = 0;
        while (i < count) {
            const sh = try SectionHeader.parseOne(bytes, *cur, ctx);
            out.append(allocator, sh) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        return out;
    }

    pub fn isAlloc(): bool {
        return (_.sh_flags & SHF_ALLOC) != 0;
    }

    pub fn isExecutable(): bool {
        return (_.sh_flags & SHF_EXECINSTR) != 0;
    }

    pub fn isWritable(): bool {
        return (_.sh_flags & SHF_WRITE) != 0;
    }

    pub fn isCompressed(): bool {
        return (_.sh_flags & SHF_COMPRESSED) != 0;
    }

    pub fn typeStr(): []const u8 {
        return shtToStr(_.sh_type);
    }

    pub fn fileRange(): ByteRange? {
        if (_.sh_type == SHT_NOBITS) return null;
        const start: usize = @intCast(_.sh_offset);
        const sz: usize = @intCast(_.sh_size);
        return ByteRange{ start: start, end: start +| sz };
    }

    pub fn vmRange(): AddrRange {
        return AddrRange{ start: _.sh_addr, end: _.sh_addr +| _.sh_size };
    }

    pub fn checkSize(file_len: usize): !void {
        if (_.sh_type == SHT_NOBITS or _.sh_size == 0) return;
        const start: usize = @intCast(_.sh_offset);
        const sz: usize = @intCast(_.sh_size);
        const end = try checkedAdd(start, sz);
        if (end > file_len) return GoblinError.Malformed;
    }
}
