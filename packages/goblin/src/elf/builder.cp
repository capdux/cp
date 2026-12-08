// goblin/src/elf/builder.cp — ELF32/ELF64 Binary Builder, Inspection Formatters, and elf32/elf64 Helpers

import { GoblinError } from "../error.cp";
import { Container, Ctx, Endian, LE, BE, pwriteU32, pwriteU64 } from "../container.cp";
import { Header, ET_EXEC, ET_DYN, ET_REL, ET_CORE, SIZEOF_EHDR32, SIZEOF_EHDR64, etToStr, classToStr, dataToStr, osabiToStr } from "./header.cp";
import { ProgramHeader, SIZEOF_PHDR32, SIZEOF_PHDR64, ptToStr } from "./program_header.cp";
import { SectionHeader, SIZEOF_SHDR32, SIZEOF_SHDR64, SHT_NULL, SHT_STRTAB, shtToStr } from "./section_header.cp";
import { Sym, SIZEOF_SYM32, SIZEOF_SYM64, bindToStr, typeToStr, visibilityToStr } from "./sym.cp";
import { Dyn, SIZEOF_DYN32, SIZEOF_DYN64, tagToStr } from "./dyn.cp";
import { Reloc, SIZEOF_REL32, SIZEOF_RELA32, SIZEOF_REL64, SIZEOF_RELA64 } from "./reloc.cp";
import { pwriteProgramHeader, pwriteSectionHeader, pwriteSym, pwriteDyn, pwriteReloc } from "./writer.cp";
import { machineToStr } from "./constants_header.cp";

pub const ELF32_CTX_LE: Ctx = Ctx{ container: Container.Little, le: LE };
pub const ELF32_CTX_BE: Ctx = Ctx{ container: Container.Little, le: BE };
pub const ELF64_CTX_LE: Ctx = Ctx{ container: Container.Big, le: LE };
pub const ELF64_CTX_BE: Ctx = Ctx{ container: Container.Big, le: BE };

/// Formats an ELF `Header` into a human-readable single-line summary.
pub fn formatElfHeaderSummary(hdr: Header, buf: []u8): ![]const u8 {
    return std.fmt.bufPrint(
        buf,
        "{s} {s} {s} ({s}) entry=0x{x} phnum={d} shnum={d}",
        .{
            classToStr(hdr.e_ident[4]),
            etToStr(hdr.e_type),
            machineToStr(hdr.e_machine),
            osabiToStr(hdr.e_ident[7]),
            hdr.e_entry,
            hdr.e_phnum,
            hdr.e_shnum,
        },
    ) catch return GoblinError.BufferTooShort;
}

/// Formats an ELF `ProgramHeader` into a human-readable summary line.
pub fn formatPhdrSummary(ph: ProgramHeader, buf: []u8): ![]const u8 {
    return std.fmt.bufPrint(
        buf,
        "{s} off=0x{x} vaddr=0x{x} filesz=0x{x} memsz=0x{x} flags=0x{x}",
        .{ ptToStr(ph.p_type), ph.p_offset, ph.p_vaddr, ph.p_filesz, ph.p_memsz, ph.p_flags },
    ) catch return GoblinError.BufferTooShort;
}

/// Formats an ELF `SectionHeader` into a human-readable summary line.
pub fn formatShdrSummary(sh: SectionHeader, name: []const u8, buf: []u8): ![]const u8 {
    return std.fmt.bufPrint(
        buf,
        "{s} {s} addr=0x{x} off=0x{x} size=0x{x} flags=0x{x}",
        .{ name, shtToStr(sh.sh_type), sh.sh_addr, sh.sh_offset, sh.sh_size, sh.sh_flags },
    ) catch return GoblinError.BufferTooShort;
}

/// Formats an ELF `Sym` into a human-readable summary line.
pub fn formatSymSummary(sym: Sym, name: []const u8, buf: []u8): ![]const u8 {
    return std.fmt.bufPrint(
        buf,
        "{s} val=0x{x} size={d} {s} {s} {s} shndx={d}",
        .{
            name,
            sym.st_value,
            sym.st_size,
            bindToStr(sym.bind()),
            typeToStr(sym.symType()),
            visibilityToStr(sym.visibility()),
            sym.st_shndx,
        },
    ) catch return GoblinError.BufferTooShort;
}

/// Formats an ELF `Dyn` entry into a human-readable summary line.
pub fn formatDynSummary(d: Dyn, buf: []u8): ![]const u8 {
    return std.fmt.bufPrint(
        buf,
        "{s} 0x{x}",
        .{ tagToStr(d.d_tag), d.d_val },
    ) catch return GoblinError.BufferTooShort;
}

pub struct ElfSectionSpec {
    pub name: []const u8;
    pub sh_type: u32;
    pub sh_flags: u64;
    pub sh_addr: u64;
    pub sh_link: u32;
    pub sh_info: u32;
    pub sh_addralign: u64;
    pub sh_entsize: u64;
    pub data: []const u8;
}

/// In-memory ELF32/ELF64 binary builder for constructing valid ELF images (great for tools & tests).
pub struct ElfBuilder {
    pub ctx: Ctx;
    pub e_type: u16;
    pub e_machine: u16;
    pub e_entry: u64;
    pub e_flags: u32;
    pub phdrs: std.ArrayListUnmanaged(ProgramHeader);
    pub sections: std.ArrayListUnmanaged(ElfSectionSpec);
    pub allocator: std.mem.Allocator;

    pub static fn init(allocator: std.mem.Allocator, ctx: Ctx, e_type: u16, e_machine: u16): ElfBuilder {
        return ElfBuilder{
            ctx: ctx,
            e_type: e_type,
            e_machine: e_machine,
            e_entry: 0,
            e_flags: 0,
            phdrs: std.ArrayListUnmanaged(ProgramHeader).empty,
            sections: std.ArrayListUnmanaged(ElfSectionSpec).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.phdrs.deinit(_.allocator);
        _.sections.deinit(_.allocator);
    }

    pub fn setEntry(*_, entry: u64) {
        _.e_entry = entry;
    }

    pub fn setFlags(*_, flags: u32) {
        _.e_flags = flags;
    }

    pub fn addPhdr(*_, ph: ProgramHeader): !void {
        _.phdrs.append(_.allocator, ph) catch return GoblinError.OutOfMemory;
    }

    pub fn addSection(*_, spec: ElfSectionSpec): !void {
        _.sections.append(_.allocator, spec) catch return GoblinError.OutOfMemory;
    }

    /// Serializes the configured ELF32 or ELF64 binary into a newly allocated byte buffer.
    pub fn build(allocator: std.mem.Allocator): ![]u8 {
        const ehdr_sz = Header.size(_.ctx);
        const phdr_sz = ProgramHeader.size(_.ctx);
        const shdr_sz = SectionHeader.size(_.ctx);

        // Build .shstrtab bytes
        let shstrtab = std.ArrayListUnmanaged(u8).empty;
        defer shstrtab.deinit(allocator);
        shstrtab.append(allocator, 0) catch return GoblinError.OutOfMemory;

        let name_offsets = std.ArrayListUnmanaged(usize).empty;
        defer name_offsets.deinit(allocator);

        let i: usize = 0;
        while (i < _.sections.items.len) {
            const off = shstrtab.items.len;
            name_offsets.append(allocator, off) catch return GoblinError.OutOfMemory;
            shstrtab.appendSlice(allocator, _.sections.items[i].name) catch return GoblinError.OutOfMemory;
            shstrtab.append(allocator, 0) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        const shstrtab_name_off = shstrtab.items.len;
        shstrtab.appendSlice(allocator, ".shstrtab") catch return GoblinError.OutOfMemory;
        shstrtab.append(allocator, 0) catch return GoblinError.OutOfMemory;

        // Layout: [Ehdr] [Phdrs...] [Section data...] [.shstrtab] [Shdrs...]
        let cur: usize = ehdr_sz;
        const phoff: usize = if (_.phdrs.items.len > 0) cur else 0;
        cur += _.phdrs.items.len * phdr_sz;

        let sec_offsets = std.ArrayListUnmanaged(usize).empty;
        defer sec_offsets.deinit(allocator);

        let s: usize = 0;
        while (s < _.sections.items.len) {
            sec_offsets.append(allocator, cur) catch return GoblinError.OutOfMemory;
            cur += _.sections.items[s].data.len;
            s += 1;
        }
        const shstrtab_off = cur;
        cur += shstrtab.items.len;

        // Align section header table to 8 bytes
        const rem = cur & 7;
        if (rem != 0) {
            cur += 8 - rem;
        }
        const shoff = cur;
        // Total sections = 1 (null) + user sections + 1 (.shstrtab)
        const total_shnum = 1 + _.sections.items.len + 1;
        const shstrndx = total_shnum - 1;
        const total_size = shoff + total_shnum * shdr_sz;

        const out = allocator.alloc(u8, total_size) catch return GoblinError.OutOfMemory;
        @memset(out, 0);

        let hdr = Header.init(_.ctx);
        hdr.e_type = _.e_type;
        hdr.e_machine = _.e_machine;
        hdr.e_entry = _.e_entry;
        hdr.e_flags = _.e_flags;
        hdr.e_phoff = @as(u64, phoff);
        hdr.e_phnum = @intCast(_.phdrs.items.len);
        hdr.e_shoff = @as(u64, shoff);
        hdr.e_shnum = @intCast(total_shnum);
        hdr.e_shstrndx = @intCast(shstrndx);
        * = try hdr.write(out);

        let pi: usize = 0;
        while (pi < _.phdrs.items.len) {
            * = try pwriteProgramHeader(out, phoff + pi * phdr_sz, _.phdrs.items[pi], _.ctx);
            pi += 1;
        }

        let si: usize = 0;
        while (si < _.sections.items.len) {
            const spec = _.sections.items[si];
            if (spec.data.len > 0) {
                @memcpy(out[sec_offsets.items[si] .. sec_offsets.items[si] + spec.data.len], spec.data);
            }
            si += 1;
        }
        @memcpy(out[shstrtab_off .. shstrtab_off + shstrtab.items.len], shstrtab.items);

        // Write section 0 (SHT_NULL)
        * = try pwriteSectionHeader(out, shoff, SectionHeader.empty(), _.ctx);

        // Write user sections
        let wi: usize = 0;
        while (wi < _.sections.items.len) {
            const spec = _.sections.items[wi];
            const sh = SectionHeader{
                sh_name: name_offsets.items[wi],
                sh_type: spec.sh_type,
                sh_flags: spec.sh_flags,
                sh_addr: spec.sh_addr,
                sh_offset: @as(u64, sec_offsets.items[wi]),
                sh_size: @as(u64, spec.data.len),
                sh_link: spec.sh_link,
                sh_info: spec.sh_info,
                sh_addralign: spec.sh_addralign,
                sh_entsize: spec.sh_entsize,
            };
            * = try pwriteSectionHeader(out, shoff + (wi + 1) * shdr_sz, sh, _.ctx);
            wi += 1;
        }

        // Write .shstrtab section header
        const str_sh = SectionHeader{
            sh_name: shstrtab_name_off,
            sh_type: SHT_STRTAB,
            sh_flags: 0,
            sh_addr: 0,
            sh_offset: @as(u64, shstrtab_off),
            sh_size: @as(u64, shstrtab.items.len),
            sh_link: 0,
            sh_info: 0,
            sh_addralign: 1,
            sh_entsize: 0,
        };
        * = try pwriteSectionHeader(out, shoff + shstrndx * shdr_sz, str_sh, _.ctx);

        return out;
    }
}
