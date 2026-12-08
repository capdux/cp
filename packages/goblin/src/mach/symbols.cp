// goblin/src/mach/symbols.cp — Mach-O Symbol Table (`Nlist32` / `Nlist64` / `Symbols`)

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU8, greadU16, greadU32, greadU64, checkedAdd, checkedMul } from "../container.cp";
import { Strtab } from "../strtab.cp";

pub const SIZEOF_NLIST_32: usize = 12;
pub const SIZEOF_NLIST_64: usize = 16;

// n_type bitfield masks
pub const N_STAB: u8 = 0xe0;
pub const N_PEXT: u8 = 0x10;
pub const N_TYPE: u8 = 0x0e;
pub const N_EXT: u8 = 0x01;

// N_TYPE values
pub const N_UNDF: u8 = 0x0;
pub const N_ABS: u8 = 0x2;
pub const N_SECT: u8 = 0xe;
pub const N_PBUD: u8 = 0xc;
pub const N_INDR: u8 = 0xa;

// Section ordinal
pub const NO_SECT: u8 = 0;
pub const MAX_SECT: u8 = 255;

// Common n_desc flags
pub const REFERENCE_TYPE: u16 = 0x7;
pub const REFERENCE_FLAG_UNDEFINED_NON_LAZY: u16 = 0;
pub const REFERENCE_FLAG_UNDEFINED_LAZY: u16 = 1;
pub const REFERENCE_FLAG_DEFINED: u16 = 2;
pub const REFERENCE_FLAG_PRIVATE_DEFINED: u16 = 3;
pub const REFERENCE_FLAG_PRIVATE_UNDEFINED_NON_LAZY: u16 = 4;
pub const REFERENCE_FLAG_PRIVATE_UNDEFINED_LAZY: u16 = 5;
pub const REFERENCED_DYNAMICALLY: u16 = 0x0010;
pub const N_WEAK_REF: u16 = 0x0040;
pub const N_WEAK_DEF: u16 = 0x0080;

pub fn nlistTypeToStr(n_type: u8): []const u8 {
    switch (n_type & N_TYPE) {
        N_UNDF => return "N_UNDF",
        N_ABS => return "N_ABS",
        N_SECT => return "N_SECT",
        N_PBUD => return "N_PBUD",
        N_INDR => return "N_INDR",
        else => return "UNKNOWN_N_TYPE",
    }
}

pub struct Nlist32 {
    pub n_strx: u32;
    pub n_type: u8;
    pub n_sect: u8;
    pub n_desc: u16;
    pub n_value: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Nlist32 {
        const n_strx = try greadU32(bytes, offset, endian);
        const n_type = try greadU8(bytes, offset);
        const n_sect = try greadU8(bytes, offset);
        const n_desc = try greadU16(bytes, offset, endian);
        const n_value = try greadU32(bytes, offset, endian);
        return Nlist32{
            n_strx: n_strx,
            n_type: n_type,
            n_sect: n_sect,
            n_desc: n_desc,
            n_value: n_value,
        };
    }

    pub fn toNlist(): Nlist {
        return Nlist{
            n_strx: @as(usize, _.n_strx),
            n_type: _.n_type,
            n_sect: @as(usize, _.n_sect),
            n_desc: _.n_desc,
            n_value: @as(u64, _.n_value),
        };
    }
}

pub struct Nlist64 {
    pub n_strx: u32;
    pub n_type: u8;
    pub n_sect: u8;
    pub n_desc: u16;
    pub n_value: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Nlist64 {
        const n_strx = try greadU32(bytes, offset, endian);
        const n_type = try greadU8(bytes, offset);
        const n_sect = try greadU8(bytes, offset);
        const n_desc = try greadU16(bytes, offset, endian);
        const n_value = try greadU64(bytes, offset, endian);
        return Nlist64{
            n_strx: n_strx,
            n_type: n_type,
            n_sect: n_sect,
            n_desc: n_desc,
            n_value: n_value,
        };
    }

    pub fn toNlist(): Nlist {
        return Nlist{
            n_strx: @as(usize, _.n_strx),
            n_type: _.n_type,
            n_sect: @as(usize, _.n_sect),
            n_desc: _.n_desc,
            n_value: _.n_value,
        };
    }
}

/// Unified platform-independent Mach-O symbol table entry (`Nlist`).
pub struct Nlist {
    pub n_strx: usize;
    pub n_type: u8;
    pub n_sect: usize;
    pub n_desc: u16;
    pub n_value: u64;

    pub static fn size(ctx: Ctx): usize {
        return if (ctx.isBig()) SIZEOF_NLIST_64 else SIZEOF_NLIST_32;
    }

    pub static fn parseOne(bytes: []const u8, offset: *usize, ctx: Ctx): !Nlist {
        if (ctx.isBig()) {
            const n64 = try Nlist64.parse(bytes, offset, ctx.le);
            return n64.toNlist();
        }
        const n32 = try Nlist32.parse(bytes, offset, ctx.le);
        return n32.toNlist();
    }

    pub fn isGlobal(): bool {
        return (_.n_type & N_EXT) != 0;
    }

    pub fn isStab(): bool {
        return (_.n_type & N_STAB) != 0;
    }

    pub fn isUndefined(): bool {
        return _.n_sect == @as(usize, NO_SECT) and (_.n_type & N_TYPE) == N_UNDF;
    }

    pub fn getType(): u8 {
        return _.n_type & N_TYPE;
    }

    pub fn typeStr(): []const u8 {
        return nlistTypeToStr(_.n_type);
    }

    pub fn isWeak(): bool {
        return (_.n_desc & (N_WEAK_REF | N_WEAK_DEF)) != 0;
    }
}

pub struct NamedNlist {
    pub name: []const u8;
    pub nlist: Nlist;
}

/// Parsed Mach-O symbol table (`LC_SYMTAB`).
pub struct MachSymbols {
    pub data: []const u8;
    pub strtab: Strtab;
    pub nsyms: usize;
    pub ctx: Ctx;

    pub static fn parse(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        symoff: usize,
        nsyms: usize,
        stroff: usize,
        strsize: usize,
        ctx: Ctx,
    ): !MachSymbols {
        const ent_size = Nlist.size(ctx);
        const total = try checkedMul(nsyms, ent_size);
        const end = try checkedAdd(symoff, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const st = try Strtab.parse(allocator, bytes, stroff, strsize, 0);
        return MachSymbols{
            data: bytes[symoff..end],
            strtab: st,
            nsyms: nsyms,
            ctx: ctx,
        };
    }

    pub fn deinit(*_) {
        _.strtab.deinit();
    }

    pub fn len(): usize {
        return _.nsyms;
    }

    pub fn get(index: usize): NamedNlist? {
        if (index >= _.nsyms) return null;
        let off = index * Nlist.size(_.ctx);
        const nl = Nlist.parseOne(_.data, *off, _.ctx) catch return null;
        const name = _.strtab.getAt(nl.n_strx) orelse "";
        return NamedNlist{ name: name, nlist: nl };
    }
}
