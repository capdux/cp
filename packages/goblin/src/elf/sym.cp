// goblin/src/elf/sym.cp — ELF32/ELF64 Symbol Table parsing

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU8, greadU16, greadU32, greadU64, checkedAdd, checkedMul } from "../container.cp";
import { SHN_UNDEF } from "./section_header.cp";

pub const SIZEOF_SYM32: usize = 16;
pub const SIZEOF_SYM64: usize = 24;

// Symbol binding (st_bind)
pub const STB_LOCAL: u8 = 0;
pub const STB_GLOBAL: u8 = 1;
pub const STB_WEAK: u8 = 2;
pub const STB_NUM: u8 = 3;
pub const STB_LOOS: u8 = 10;
pub const STB_GNU_UNIQUE: u8 = 10;
pub const STB_HIOS: u8 = 12;
pub const STB_LOPROC: u8 = 13;
pub const STB_HIPROC: u8 = 15;

// Symbol types (st_type)
pub const STT_NOTYPE: u8 = 0;
pub const STT_OBJECT: u8 = 1;
pub const STT_FUNC: u8 = 2;
pub const STT_SECTION: u8 = 3;
pub const STT_FILE: u8 = 4;
pub const STT_COMMON: u8 = 5;
pub const STT_TLS: u8 = 6;
pub const STT_NUM: u8 = 7;
pub const STT_LOOS: u8 = 10;
pub const STT_GNU_IFUNC: u8 = 10;
pub const STT_HIOS: u8 = 12;
pub const STT_LOPROC: u8 = 13;
pub const STT_HIPROC: u8 = 15;

// Symbol visibility (st_other)
pub const STV_DEFAULT: u8 = 0;
pub const STV_INTERNAL: u8 = 1;
pub const STV_HIDDEN: u8 = 2;
pub const STV_PROTECTED: u8 = 3;

pub fn stBind(info: u8): u8 {
    return info >> 4;
}

pub fn stType(info: u8): u8 {
    return info & 0x0f;
}

pub fn stInfo(bind: u8, typ: u8): u8 {
    return (bind << 4) | (typ & 0x0f);
}

pub fn stVisibility(other: u8): u8 {
    return other & 0x03;
}

pub fn bindToStr(bind: u8): []const u8 {
    switch (bind) {
        STB_LOCAL => return "LOCAL",
        STB_GLOBAL => return "GLOBAL",
        STB_WEAK => return "WEAK",
        STB_NUM => return "NUM",
        STB_GNU_UNIQUE => return "GNU_UNIQUE",
        else => return "UNKNOWN_STB",
    }
}

pub fn typeToStr(typ: u8): []const u8 {
    switch (typ) {
        STT_NOTYPE => return "NOTYPE",
        STT_OBJECT => return "OBJECT",
        STT_FUNC => return "FUNC",
        STT_SECTION => return "SECTION",
        STT_FILE => return "FILE",
        STT_COMMON => return "COMMON",
        STT_TLS => return "TLS",
        STT_NUM => return "NUM",
        STT_GNU_IFUNC => return "GNU_IFUNC",
        else => return "UNKNOWN_STT",
    }
}

pub fn visibilityToStr(vis: u8): []const u8 {
    switch (vis) {
        STV_DEFAULT => return "DEFAULT",
        STV_INTERNAL => return "INTERNAL",
        STV_HIDDEN => return "HIDDEN",
        STV_PROTECTED => return "PROTECTED",
        else => return "UNKNOWN_STV",
    }
}

/// 32-bit ELF Symbol.
pub struct Sym32 {
    pub st_name: u32;
    pub st_value: u32;
    pub st_size: u32;
    pub st_info: u8;
    pub st_other: u8;
    pub st_shndx: u16;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Sym32 {
        const st_name = try greadU32(bytes, offset, endian);
        const st_value = try greadU32(bytes, offset, endian);
        const st_size = try greadU32(bytes, offset, endian);
        const st_info = try greadU8(bytes, offset);
        const st_other = try greadU8(bytes, offset);
        const st_shndx = try greadU16(bytes, offset, endian);
        return Sym32{
            st_name: st_name,
            st_value: st_value,
            st_size: st_size,
            st_info: st_info,
            st_other: st_other,
            st_shndx: st_shndx,
        };
    }

    pub fn toSym(): Sym {
        return Sym{
            st_name: @as(usize, _.st_name),
            st_info: _.st_info,
            st_other: _.st_other,
            st_shndx: @as(usize, _.st_shndx),
            st_value: @as(u64, _.st_value),
            st_size: @as(u64, _.st_size),
        };
    }
}

/// 64-bit ELF Symbol.
pub struct Sym64 {
    pub st_name: u32;
    pub st_info: u8;
    pub st_other: u8;
    pub st_shndx: u16;
    pub st_value: u64;
    pub st_size: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Sym64 {
        const st_name = try greadU32(bytes, offset, endian);
        const st_info = try greadU8(bytes, offset);
        const st_other = try greadU8(bytes, offset);
        const st_shndx = try greadU16(bytes, offset, endian);
        const st_value = try greadU64(bytes, offset, endian);
        const st_size = try greadU64(bytes, offset, endian);
        return Sym64{
            st_name: st_name,
            st_info: st_info,
            st_other: st_other,
            st_shndx: st_shndx,
            st_value: st_value,
            st_size: st_size,
        };
    }

    pub fn toSym(): Sym {
        return Sym{
            st_name: @as(usize, _.st_name),
            st_info: _.st_info,
            st_other: _.st_other,
            st_shndx: @as(usize, _.st_shndx),
            st_value: _.st_value,
            st_size: _.st_size,
        };
    }
}

/// Unified platform-independent ELF Symbol.
pub struct Sym {
    pub st_name: usize;
    pub st_info: u8;
    pub st_other: u8;
    pub st_shndx: usize;
    pub st_value: u64;
    pub st_size: u64;

    pub static fn empty(): Sym {
        return Sym{
            st_name: 0,
            st_info: 0,
            st_other: 0,
            st_shndx: 0,
            st_value: 0,
            st_size: 0,
        };
    }

    pub static fn size(ctx: Ctx): usize {
        return if (ctx.isBig()) SIZEOF_SYM64 else SIZEOF_SYM32;
    }

    pub static fn parseOne(bytes: []const u8, offset: *usize, ctx: Ctx): !Sym {
        if (ctx.isBig()) {
            const s64 = try Sym64.parse(bytes, offset, ctx.le);
            return s64.toSym();
        }
        const s32 = try Sym32.parse(bytes, offset, ctx.le);
        return s32.toSym();
    }

    pub fn bind(): u8 {
        return stBind(_.st_info);
    }

    pub fn symType(): u8 {
        return stType(_.st_info);
    }

    pub fn visibility(): u8 {
        return stVisibility(_.st_other);
    }

    pub fn isFunction(): bool {
        return _.symType() == STT_FUNC;
    }

    pub fn isImport(): bool {
        const b = _.bind();
        return _.st_shndx == @as(usize, SHN_UNDEF) and (b == STB_GLOBAL or b == STB_WEAK);
    }

    pub fn isExport(): bool {
        const b = _.bind();
        return _.st_shndx != @as(usize, SHN_UNDEF) and (b == STB_GLOBAL or b == STB_WEAK);
    }

    pub fn bindStr(): []const u8 {
        return bindToStr(_.bind());
    }

    pub fn typeStr(): []const u8 {
        return typeToStr(_.symType());
    }

    pub fn visibilityStr(): []const u8 {
        return visibilityToStr(_.visibility());
    }
}

/// Lazy / indexed ELF Symbol Table (`Symtab`).
pub struct Symtab {
    pub bytes: []const u8;
    pub count: usize;
    pub ctx: Ctx;

    pub static fn empty(ctx: Ctx): Symtab {
        return Symtab{ bytes: "", count: 0, ctx: ctx };
    }

    pub static fn parse(bytes: []const u8, offset: usize, count: usize, ctx: Ctx): !Symtab {
        if (count == 0) {
            return Symtab{ bytes: "", count: 0, ctx: ctx };
        }
        const ent_size = Sym.size(ctx);
        const total = try checkedMul(count, ent_size);
        const end = try checkedAdd(offset, total);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        return Symtab{
            bytes: bytes[offset..end],
            count: count,
            ctx: ctx,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): Sym? {
        if (index >= _.count) return null;
        let off = index * Sym.size(_.ctx);
        return Sym.parseOne(_.bytes, *off, _.ctx) catch null;
    }

    pub fn toVec(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(Sym) {
        let out = std.ArrayListUnmanaged(Sym).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.count) {
            if (sym := _.get(i)) {
                out.append(allocator, sym) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }
        return out;
    }
}
