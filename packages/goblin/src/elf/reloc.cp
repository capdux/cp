// goblin/src/elf/reloc.cp — ELF32/ELF64 Relocation entries (REL, RELA, RELR)

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU32, greadI32, greadU64, greadI64, checkedAdd } from "../container.cp";
import { rToStr } from "./constants_reloc_b.cp";

pub const SIZEOF_REL32: usize = 8;
pub const SIZEOF_RELA32: usize = 12;
pub const SIZEOF_REL64: usize = 16;
pub const SIZEOF_RELA64: usize = 24;

pub fn rSym32(info: u32): u32 {
    return info >> 8;
}

pub fn rType32(info: u32): u32 {
    return info & 0xff;
}

pub fn rInfo32(sym: u32, typ: u32): u32 {
    return (sym << 8) + (typ & 0xff);
}

pub fn rSym64(info: u64): u32 {
    return @truncate(info >> 32);
}

pub fn rType64(info: u64): u32 {
    return @truncate(info & 0xffffffff);
}

pub fn rInfo64(sym: u64, typ: u64): u64 {
    return (sym << 32) + (typ & 0xffffffff);
}

pub struct Rel32 {
    pub r_offset: u32;
    pub r_info: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Rel32 {
        const r_offset = try greadU32(bytes, offset, endian);
        const r_info = try greadU32(bytes, offset, endian);
        return Rel32{ r_offset: r_offset, r_info: r_info };
    }

    pub fn toReloc(): Reloc {
        return Reloc{
            r_offset: @as(u64, _.r_offset),
            r_addend: null,
            r_sym: @as(usize, rSym32(_.r_info)),
            r_type: rType32(_.r_info),
        };
    }
}

pub struct Rela32 {
    pub r_offset: u32;
    pub r_info: u32;
    pub r_addend: i32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Rela32 {
        const r_offset = try greadU32(bytes, offset, endian);
        const r_info = try greadU32(bytes, offset, endian);
        const r_addend = try greadI32(bytes, offset, endian);
        return Rela32{ r_offset: r_offset, r_info: r_info, r_addend: r_addend };
    }

    pub fn toReloc(): Reloc {
        return Reloc{
            r_offset: @as(u64, _.r_offset),
            r_addend: @as(i64, _.r_addend),
            r_sym: @as(usize, rSym32(_.r_info)),
            r_type: rType32(_.r_info),
        };
    }
}

pub struct Rel64 {
    pub r_offset: u64;
    pub r_info: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Rel64 {
        const r_offset = try greadU64(bytes, offset, endian);
        const r_info = try greadU64(bytes, offset, endian);
        return Rel64{ r_offset: r_offset, r_info: r_info };
    }

    pub fn toReloc(): Reloc {
        return Reloc{
            r_offset: _.r_offset,
            r_addend: null,
            r_sym: @as(usize, rSym64(_.r_info)),
            r_type: rType64(_.r_info),
        };
    }
}

pub struct Rela64 {
    pub r_offset: u64;
    pub r_info: u64;
    pub r_addend: i64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Rela64 {
        const r_offset = try greadU64(bytes, offset, endian);
        const r_info = try greadU64(bytes, offset, endian);
        const r_addend = try greadI64(bytes, offset, endian);
        return Rela64{ r_offset: r_offset, r_info: r_info, r_addend: r_addend };
    }

    pub fn toReloc(): Reloc {
        return Reloc{
            r_offset: _.r_offset,
            r_addend: _.r_addend,
            r_sym: @as(usize, rSym64(_.r_info)),
            r_type: rType64(_.r_info),
        };
    }
}

/// Unified platform-independent ELF Relocation entry.
pub struct Reloc {
    pub r_offset: u64;
    pub r_addend: i64?;
    pub r_sym: usize;
    pub r_type: u32;

    pub static fn size(is_rela: bool, ctx: Ctx): usize {
        if (ctx.isBig()) {
            return if (is_rela) SIZEOF_RELA64 else SIZEOF_REL64;
        }
        return if (is_rela) SIZEOF_RELA32 else SIZEOF_REL32;
    }

    pub static fn parseOne(bytes: []const u8, offset: *usize, is_rela: bool, ctx: Ctx): !Reloc {
        if (ctx.isBig()) {
            if (is_rela) {
                const r = try Rela64.parse(bytes, offset, ctx.le);
                return r.toReloc();
            }
            const r = try Rel64.parse(bytes, offset, ctx.le);
            return r.toReloc();
        }
        if (is_rela) {
            const r = try Rela32.parse(bytes, offset, ctx.le);
            return r.toReloc();
        }
        const r = try Rel32.parse(bytes, offset, ctx.le);
        return r.toReloc();
    }

    pub fn isRela(): bool {
        return _.r_addend != null;
    }

    pub fn typeStr(machine: u16): []const u8 {
        return rToStr(_.r_type, machine);
    }
}

/// A parsed ELF relocation section (either REL or RELA).
pub struct RelocSection {
    pub bytes: []const u8;
    pub count: usize;
    pub is_rela: bool;
    pub ctx: Ctx;

    pub static fn empty(ctx: Ctx): RelocSection {
        return RelocSection{
            bytes: "",
            count: 0,
            is_rela: true,
            ctx: ctx,
        };
    }

    pub static fn parse(
        bytes: []const u8,
        offset: usize,
        size_bytes: usize,
        is_rela: bool,
        ctx: Ctx,
    ): !RelocSection {
        if (size_bytes == 0) {
            return RelocSection{
                bytes: "",
                count: 0,
                is_rela: is_rela,
                ctx: ctx,
            };
        }
        const end = try checkedAdd(offset, size_bytes);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const ent_size = Reloc.size(is_rela, ctx);
        const count = size_bytes / ent_size;
        return RelocSection{
            bytes: bytes[offset..end],
            count: count,
            is_rela: is_rela,
            ctx: ctx,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): Reloc? {
        if (index >= _.count) return null;
        let off = index * Reloc.size(_.is_rela, _.ctx);
        return Reloc.parseOne(_.bytes, *off, _.is_rela, _.ctx) catch null;
    }

    pub fn toVec(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(Reloc) {
        let out = std.ArrayListUnmanaged(Reloc).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.count) {
            if (r := _.get(i)) {
                out.append(allocator, r) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }
        return out;
    }
}

/// Decodes an ELF `SHT_RELR` / `DT_RELR` relative relocation table into virtual addresses.
pub fn parseRelr(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    offset: usize,
    size_bytes: usize,
    ctx: Ctx,
): !std.ArrayListUnmanaged(u64) {
    let out = std.ArrayListUnmanaged(u64).empty;
    errdefer out.deinit(allocator);
    if (size_bytes == 0) return out;

    const end = try checkedAdd(offset, size_bytes);
    if (end > bytes.len) return GoblinError.BufferTooShort;

    const word_size: usize = if (ctx.isBig()) 8 else 4;
    const word_bits: u6 = if (ctx.isBig()) 63 else 31;
    let cur: usize = offset + 0;
    let where: u64 = 0;

    while (cur + word_size <= end) {
        const entry: u64 = if (ctx.isBig())
            try greadU64(bytes, *cur, ctx.le)
        else
            @as(u64, try greadU32(bytes, *cur, ctx.le));

        if ((entry & 1) == 0) {
            where = entry;
            out.append(allocator, where) catch return GoblinError.OutOfMemory;
            where += @as(u64, word_size);
        } else {
            let bit: u6 = 1;
            let bitmap = entry >> 1;
            while (bitmap != 0 and bit <= word_bits) {
                if ((bitmap & 1) != 0) {
                    const addr = where + @as(u64, bit - 1) * @as(u64, word_size);
                    out.append(allocator, addr) catch return GoblinError.OutOfMemory;
                }
                bitmap >>= 1;
                bit += 1;
            }
            where += @as(u64, word_bits) * @as(u64, word_size);
        }
    }
    return out;
}
