// goblin/src/elf/writer.cp — ELF32/ELF64 binary serializers (`pwrite` equivalents)

import { GoblinError } from "../error.cp";
import { Ctx, pwriteU16, pwriteU32, pwriteU64, checkedAdd } from "../container.cp";
import { ProgramHeader, SIZEOF_PHDR32, SIZEOF_PHDR64 } from "./program_header.cp";
import { SectionHeader, SIZEOF_SHDR32, SIZEOF_SHDR64 } from "./section_header.cp";
import { Sym, SIZEOF_SYM32, SIZEOF_SYM64 } from "./sym.cp";
import { Dyn, SIZEOF_DYN32, SIZEOF_DYN64 } from "./dyn.cp";
import { Reloc, SIZEOF_REL32, SIZEOF_RELA32, SIZEOF_REL64, SIZEOF_RELA64, rInfo32, rInfo64 } from "./reloc.cp";

pub fn pwriteProgramHeader(buf: []u8, offset: usize, ph: ProgramHeader, ctx: Ctx): !usize {
    const needed = if (ctx.isBig()) SIZEOF_PHDR64 else SIZEOF_PHDR32;
    const end = try checkedAdd(offset, needed);
    if (end > buf.len) return GoblinError.BufferTooShort;

    if (ctx.isBig()) {
        try pwriteU32(buf, offset + 0, ph.p_type, ctx.le);
        try pwriteU32(buf, offset + 4, ph.p_flags, ctx.le);
        try pwriteU64(buf, offset + 8, ph.p_offset, ctx.le);
        try pwriteU64(buf, offset + 16, ph.p_vaddr, ctx.le);
        try pwriteU64(buf, offset + 24, ph.p_paddr, ctx.le);
        try pwriteU64(buf, offset + 32, ph.p_filesz, ctx.le);
        try pwriteU64(buf, offset + 40, ph.p_memsz, ctx.le);
        try pwriteU64(buf, offset + 48, ph.p_align, ctx.le);
        return SIZEOF_PHDR64;
    }
    try pwriteU32(buf, offset + 0, ph.p_type, ctx.le);
    try pwriteU32(buf, offset + 4, @truncate(ph.p_offset), ctx.le);
    try pwriteU32(buf, offset + 8, @truncate(ph.p_vaddr), ctx.le);
    try pwriteU32(buf, offset + 12, @truncate(ph.p_paddr), ctx.le);
    try pwriteU32(buf, offset + 16, @truncate(ph.p_filesz), ctx.le);
    try pwriteU32(buf, offset + 20, @truncate(ph.p_memsz), ctx.le);
    try pwriteU32(buf, offset + 24, ph.p_flags, ctx.le);
    try pwriteU32(buf, offset + 28, @truncate(ph.p_align), ctx.le);
    return SIZEOF_PHDR32;
}

pub fn pwriteSectionHeader(buf: []u8, offset: usize, sh: SectionHeader, ctx: Ctx): !usize {
    const needed = if (ctx.isBig()) SIZEOF_SHDR64 else SIZEOF_SHDR32;
    const end = try checkedAdd(offset, needed);
    if (end > buf.len) return GoblinError.BufferTooShort;

    if (ctx.isBig()) {
        try pwriteU32(buf, offset + 0, @truncate(sh.sh_name), ctx.le);
        try pwriteU32(buf, offset + 4, sh.sh_type, ctx.le);
        try pwriteU64(buf, offset + 8, sh.sh_flags, ctx.le);
        try pwriteU64(buf, offset + 16, sh.sh_addr, ctx.le);
        try pwriteU64(buf, offset + 24, sh.sh_offset, ctx.le);
        try pwriteU64(buf, offset + 32, sh.sh_size, ctx.le);
        try pwriteU32(buf, offset + 40, sh.sh_link, ctx.le);
        try pwriteU32(buf, offset + 44, sh.sh_info, ctx.le);
        try pwriteU64(buf, offset + 48, sh.sh_addralign, ctx.le);
        try pwriteU64(buf, offset + 56, sh.sh_entsize, ctx.le);
        return SIZEOF_SHDR64;
    }
    try pwriteU32(buf, offset + 0, @truncate(sh.sh_name), ctx.le);
    try pwriteU32(buf, offset + 4, sh.sh_type, ctx.le);
    try pwriteU32(buf, offset + 8, @truncate(sh.sh_flags), ctx.le);
    try pwriteU32(buf, offset + 12, @truncate(sh.sh_addr), ctx.le);
    try pwriteU32(buf, offset + 16, @truncate(sh.sh_offset), ctx.le);
    try pwriteU32(buf, offset + 20, @truncate(sh.sh_size), ctx.le);
    try pwriteU32(buf, offset + 24, sh.sh_link, ctx.le);
    try pwriteU32(buf, offset + 28, sh.sh_info, ctx.le);
    try pwriteU32(buf, offset + 32, @truncate(sh.sh_addralign), ctx.le);
    try pwriteU32(buf, offset + 36, @truncate(sh.sh_entsize), ctx.le);
    return SIZEOF_SHDR32;
}

pub fn pwriteSym(buf: []u8, offset: usize, sym: Sym, ctx: Ctx): !usize {
    const needed = if (ctx.isBig()) SIZEOF_SYM64 else SIZEOF_SYM32;
    const end = try checkedAdd(offset, needed);
    if (end > buf.len) return GoblinError.BufferTooShort;

    if (ctx.isBig()) {
        try pwriteU32(buf, offset + 0, @truncate(sym.st_name), ctx.le);
        buf[offset + 4] = sym.st_info;
        buf[offset + 5] = sym.st_other;
        try pwriteU16(buf, offset + 6, @truncate(sym.st_shndx), ctx.le);
        try pwriteU64(buf, offset + 8, sym.st_value, ctx.le);
        try pwriteU64(buf, offset + 16, sym.st_size, ctx.le);
        return SIZEOF_SYM64;
    }
    try pwriteU32(buf, offset + 0, @truncate(sym.st_name), ctx.le);
    try pwriteU32(buf, offset + 4, @truncate(sym.st_value), ctx.le);
    try pwriteU32(buf, offset + 8, @truncate(sym.st_size), ctx.le);
    buf[offset + 12] = sym.st_info;
    buf[offset + 13] = sym.st_other;
    try pwriteU16(buf, offset + 14, @truncate(sym.st_shndx), ctx.le);
    return SIZEOF_SYM32;
}

pub fn pwriteDyn(buf: []u8, offset: usize, d: Dyn, ctx: Ctx): !usize {
    const needed = if (ctx.isBig()) SIZEOF_DYN64 else SIZEOF_DYN32;
    const end = try checkedAdd(offset, needed);
    if (end > buf.len) return GoblinError.BufferTooShort;

    if (ctx.isBig()) {
        try pwriteU64(buf, offset + 0, d.d_tag, ctx.le);
        try pwriteU64(buf, offset + 8, d.d_val, ctx.le);
        return SIZEOF_DYN64;
    }
    try pwriteU32(buf, offset + 0, @truncate(d.d_tag), ctx.le);
    try pwriteU32(buf, offset + 4, @truncate(d.d_val), ctx.le);
    return SIZEOF_DYN32;
}

pub fn pwriteReloc(buf: []u8, offset: usize, r: Reloc, ctx: Ctx): !usize {
    const is_rela = r.r_addend != null;
    const needed = Reloc.size(is_rela, ctx);
    const end = try checkedAdd(offset, needed);
    if (end > buf.len) return GoblinError.BufferTooShort;

    if (ctx.isBig()) {
        try pwriteU64(buf, offset + 0, r.r_offset, ctx.le);
        try pwriteU64(buf, offset + 8, rInfo64(@as(u64, r.r_sym), @as(u64, r.r_type)), ctx.le);
        if (addend := r.r_addend) {
            const raw: u64 = @bitCast(addend);
            try pwriteU64(buf, offset + 16, raw, ctx.le);
            return SIZEOF_RELA64;
        }
        return SIZEOF_REL64;
    }
    try pwriteU32(buf, offset + 0, @truncate(r.r_offset), ctx.le);
    try pwriteU32(buf, offset + 4, rInfo32(@truncate(r.r_sym), r.r_type), ctx.le);
    if (addend := r.r_addend) {
        const a32: i32 = @truncate(addend);
        const raw: u32 = @bitCast(a32);
        try pwriteU32(buf, offset + 8, raw, ctx.le);
        return SIZEOF_RELA32;
    }
    return SIZEOF_REL32;
}
