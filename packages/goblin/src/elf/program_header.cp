// goblin/src/elf/program_header.cp — ELF32/ELF64 Program Header parsing

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU32, greadU64, checkedAdd, checkedMul } from "../container.cp";

pub const SIZEOF_PHDR32: usize = 32;
pub const SIZEOF_PHDR64: usize = 56;

// Program header segment types (p_type)
pub const PT_NULL: u32 = 0;
pub const PT_LOAD: u32 = 1;
pub const PT_DYNAMIC: u32 = 2;
pub const PT_INTERP: u32 = 3;
pub const PT_NOTE: u32 = 4;
pub const PT_SHLIB: u32 = 5;
pub const PT_PHDR: u32 = 6;
pub const PT_TLS: u32 = 7;
pub const PT_NUM: u32 = 8;
pub const PT_LOOS: u32 = 0x60000000;
pub const PT_GNU_EH_FRAME: u32 = 0x6474e550;
pub const PT_GNU_STACK: u32 = 0x6474e551;
pub const PT_GNU_RELRO: u32 = 0x6474e552;
pub const PT_GNU_PROPERTY: u32 = 0x6474e553;
pub const PT_LOSUNW: u32 = 0x6ffffffa;
pub const PT_SUNWBSS: u32 = 0x6ffffffa;
pub const PT_SUNWSTACK: u32 = 0x6ffffffb;
pub const PT_HISUNW: u32 = 0x6fffffff;
pub const PT_HIOS: u32 = 0x6fffffff;
pub const PT_LOPROC: u32 = 0x70000000;
pub const PT_HIPROC: u32 = 0x7fffffff;
pub const PT_ARM_EXIDX: u32 = 0x70000001;
pub const PT_MIPS_REGINFO: u32 = 0x70000000;
pub const PT_MIPS_RTPROC: u32 = 0x70000001;
pub const PT_MIPS_OPTIONS: u32 = 0x70000002;
pub const PT_MIPS_ABIFLAGS: u32 = 0x70000003;
pub const PT_RISCV_ATTRIBUTES: u32 = 0x70000003;

// Segment permission flags (p_flags)
pub const PF_X: u32 = 1 << 0;
pub const PF_W: u32 = 1 << 1;
pub const PF_R: u32 = 1 << 2;
pub const PF_MASKOS: u32 = 0x0ff00000;
pub const PF_MASKPROC: u32 = 0xf0000000;

pub fn ptToStr(pt: u32): []const u8 {
    switch (pt) {
        PT_NULL => return "PT_NULL",
        PT_LOAD => return "PT_LOAD",
        PT_DYNAMIC => return "PT_DYNAMIC",
        PT_INTERP => return "PT_INTERP",
        PT_NOTE => return "PT_NOTE",
        PT_SHLIB => return "PT_SHLIB",
        PT_PHDR => return "PT_PHDR",
        PT_TLS => return "PT_TLS",
        PT_NUM => return "PT_NUM",
        PT_LOOS => return "PT_LOOS",
        PT_GNU_EH_FRAME => return "PT_GNU_EH_FRAME",
        PT_GNU_STACK => return "PT_GNU_STACK",
        PT_GNU_RELRO => return "PT_GNU_RELRO",
        PT_GNU_PROPERTY => return "PT_GNU_PROPERTY",
        PT_SUNWBSS => return "PT_SUNWBSS",
        PT_SUNWSTACK => return "PT_SUNWSTACK",
        PT_HIOS => return "PT_HIOS",
        PT_LOPROC => return "PT_LOPROC",
        PT_HIPROC => return "PT_HIPROC",
        PT_ARM_EXIDX => return "PT_ARM_EXIDX",
        else => return "UNKNOWN_PT",
    }
}

pub struct ByteRange {
    pub start: usize;
    pub end: usize;

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }
}

pub struct AddrRange {
    pub start: u64;
    pub end: u64;

    pub fn len(): u64 {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }
}

/// 32-bit ELF Program Header.
pub struct ProgramHeader32 {
    pub p_type: u32;
    pub p_offset: u32;
    pub p_vaddr: u32;
    pub p_paddr: u32;
    pub p_filesz: u32;
    pub p_memsz: u32;
    pub p_flags: u32;
    pub p_align: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !ProgramHeader32 {
        const p_type = try greadU32(bytes, offset, endian);
        const p_offset = try greadU32(bytes, offset, endian);
        const p_vaddr = try greadU32(bytes, offset, endian);
        const p_paddr = try greadU32(bytes, offset, endian);
        const p_filesz = try greadU32(bytes, offset, endian);
        const p_memsz = try greadU32(bytes, offset, endian);
        const p_flags = try greadU32(bytes, offset, endian);
        const p_align = try greadU32(bytes, offset, endian);
        return ProgramHeader32{
            p_type: p_type,
            p_offset: p_offset,
            p_vaddr: p_vaddr,
            p_paddr: p_paddr,
            p_filesz: p_filesz,
            p_memsz: p_memsz,
            p_flags: p_flags,
            p_align: p_align,
        };
    }

    pub fn toProgramHeader(): ProgramHeader {
        return ProgramHeader{
            p_type: _.p_type,
            p_flags: _.p_flags,
            p_offset: @as(u64, _.p_offset),
            p_vaddr: @as(u64, _.p_vaddr),
            p_paddr: @as(u64, _.p_paddr),
            p_filesz: @as(u64, _.p_filesz),
            p_memsz: @as(u64, _.p_memsz),
            p_align: @as(u64, _.p_align),
        };
    }
}

/// 64-bit ELF Program Header.
pub struct ProgramHeader64 {
    pub p_type: u32;
    pub p_flags: u32;
    pub p_offset: u64;
    pub p_vaddr: u64;
    pub p_paddr: u64;
    pub p_filesz: u64;
    pub p_memsz: u64;
    pub p_align: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !ProgramHeader64 {
        const p_type = try greadU32(bytes, offset, endian);
        const p_flags = try greadU32(bytes, offset, endian);
        const p_offset = try greadU64(bytes, offset, endian);
        const p_vaddr = try greadU64(bytes, offset, endian);
        const p_paddr = try greadU64(bytes, offset, endian);
        const p_filesz = try greadU64(bytes, offset, endian);
        const p_memsz = try greadU64(bytes, offset, endian);
        const p_align = try greadU64(bytes, offset, endian);
        return ProgramHeader64{
            p_type: p_type,
            p_flags: p_flags,
            p_offset: p_offset,
            p_vaddr: p_vaddr,
            p_paddr: p_paddr,
            p_filesz: p_filesz,
            p_memsz: p_memsz,
            p_align: p_align,
        };
    }

    pub fn toProgramHeader(): ProgramHeader {
        return ProgramHeader{
            p_type: _.p_type,
            p_flags: _.p_flags,
            p_offset: _.p_offset,
            p_vaddr: _.p_vaddr,
            p_paddr: _.p_paddr,
            p_filesz: _.p_filesz,
            p_memsz: _.p_memsz,
            p_align: _.p_align,
        };
    }
}

/// Unified platform-independent ELF Program Header.
pub struct ProgramHeader {
    pub p_type: u32;
    pub p_flags: u32;
    pub p_offset: u64;
    pub p_vaddr: u64;
    pub p_paddr: u64;
    pub p_filesz: u64;
    pub p_memsz: u64;
    pub p_align: u64;

    pub static fn empty(): ProgramHeader {
        return ProgramHeader{
            p_type: PT_NULL,
            p_flags: 0,
            p_offset: 0,
            p_vaddr: 0,
            p_paddr: 0,
            p_filesz: 0,
            p_memsz: 0,
            p_align: 0,
        };
    }

    pub static fn size(ctx: Ctx): usize {
        return if (ctx.isBig()) SIZEOF_PHDR64 else SIZEOF_PHDR32;
    }

    pub static fn parseOne(bytes: []const u8, offset: *usize, ctx: Ctx): !ProgramHeader {
        if (ctx.isBig()) {
            const p64 = try ProgramHeader64.parse(bytes, offset, ctx.le);
            return p64.toProgramHeader();
        }
        const p32 = try ProgramHeader32.parse(bytes, offset, ctx.le);
        return p32.toProgramHeader();
    }

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        offset: usize,
        count: usize,
        ctx: Ctx,
    ): !std.ArrayListUnmanaged(ProgramHeader) {
        let out = std.ArrayListUnmanaged(ProgramHeader).empty;
        errdefer out.deinit(allocator);
        if (count == 0) return out;

        const ent_size = ProgramHeader.size(ctx);
        const total = try checkedMul(count, ent_size);
        const end = try checkedAdd(offset, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;

        let cur: usize = offset + 0;
        let i: usize = 0;
        while (i < count) {
            const ph = try ProgramHeader.parseOne(bytes, *cur, ctx);
            out.append(allocator, ph) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        return out;
    }

    pub fn isExecutable(): bool {
        return (_.p_flags & PF_X) != 0;
    }

    pub fn isRead(): bool {
        return (_.p_flags & PF_R) != 0;
    }

    pub fn isWrite(): bool {
        return (_.p_flags & PF_W) != 0;
    }

    pub fn typeStr(): []const u8 {
        return ptToStr(_.p_type);
    }

    pub fn fileRange(): ByteRange {
        const start: usize = @intCast(_.p_offset);
        const size_val: usize = @intCast(_.p_filesz);
        return ByteRange{ start: start, end: start +| size_val };
    }

    pub fn vmRange(): AddrRange {
        return AddrRange{ start: _.p_vaddr, end: _.p_vaddr +| _.p_memsz };
    }
}
