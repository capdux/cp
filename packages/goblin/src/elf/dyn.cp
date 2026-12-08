// goblin/src/elf/dyn.cp — ELF32/ELF64 Dynamic Linking section (PT_DYNAMIC / SHT_DYNAMIC)

import { GoblinError } from "../error.cp";
import { Ctx, Endian, greadU32, greadU64, checkedAdd } from "../container.cp";
import { Strtab } from "../strtab.cp";
import { ProgramHeader, PT_DYNAMIC, PT_LOAD } from "./program_header.cp";
import { SectionHeader, SHT_DYNAMIC } from "./section_header.cp";

pub const SIZEOF_DYN32: usize = 8;
pub const SIZEOF_DYN64: usize = 16;

// Dynamic array tags (d_tag)
pub const DT_NULL: u64 = 0;
pub const DT_NEEDED: u64 = 1;
pub const DT_PLTRELSZ: u64 = 2;
pub const DT_PLTGOT: u64 = 3;
pub const DT_HASH: u64 = 4;
pub const DT_STRTAB: u64 = 5;
pub const DT_SYMTAB: u64 = 6;
pub const DT_RELA: u64 = 7;
pub const DT_RELASZ: u64 = 8;
pub const DT_RELAENT: u64 = 9;
pub const DT_STRSZ: u64 = 10;
pub const DT_SYMENT: u64 = 11;
pub const DT_INIT: u64 = 12;
pub const DT_FINI: u64 = 13;
pub const DT_SONAME: u64 = 14;
pub const DT_RPATH: u64 = 15;
pub const DT_SYMBOLIC: u64 = 16;
pub const DT_REL: u64 = 17;
pub const DT_RELSZ: u64 = 18;
pub const DT_RELENT: u64 = 19;
pub const DT_PLTREL: u64 = 20;
pub const DT_DEBUG: u64 = 21;
pub const DT_TEXTREL: u64 = 22;
pub const DT_JMPREL: u64 = 23;
pub const DT_BIND_NOW: u64 = 24;
pub const DT_INIT_ARRAY: u64 = 25;
pub const DT_FINI_ARRAY: u64 = 26;
pub const DT_INIT_ARRAYSZ: u64 = 27;
pub const DT_FINI_ARRAYSZ: u64 = 28;
pub const DT_RUNPATH: u64 = 29;
pub const DT_FLAGS: u64 = 30;
pub const DT_ENCODING: u64 = 32;
pub const DT_PREINIT_ARRAY: u64 = 32;
pub const DT_PREINIT_ARRAYSZ: u64 = 33;
pub const DT_SYMTAB_SHNDX: u64 = 34;
pub const DT_RELRSZ: u64 = 35;
pub const DT_RELR: u64 = 36;
pub const DT_RELRENT: u64 = 37;
pub const DT_NUM: u64 = 38;
pub const DT_LOOS: u64 = 0x6000000d;
pub const DT_HIOS: u64 = 0x6ffff000;
pub const DT_LOPROC: u64 = 0x70000000;
pub const DT_HIPROC: u64 = 0x7fffffff;
pub const DT_GNU_HASH: u64 = 0x6ffffef5;
pub const DT_TLSDESC_PLT: u64 = 0x6ffffef6;
pub const DT_TLSDESC_GOT: u64 = 0x6ffffef7;
pub const DT_VERSYM: u64 = 0x6ffffff0;
pub const DT_RELACOUNT: u64 = 0x6ffffff9;
pub const DT_RELCOUNT: u64 = 0x6ffffffa;
pub const DT_FLAGS_1: u64 = 0x6ffffffb;
pub const DT_VERDEF: u64 = 0x6ffffffc;
pub const DT_VERDEFNUM: u64 = 0x6ffffffd;
pub const DT_VERNEED: u64 = 0x6ffffffe;
pub const DT_VERNEEDNUM: u64 = 0x6fffffff;

// DT_FLAGS bitmasks
pub const DF_ORIGIN: u64 = 0x00000001;
pub const DF_SYMBOLIC: u64 = 0x00000002;
pub const DF_TEXTREL: u64 = 0x00000004;
pub const DF_BIND_NOW: u64 = 0x00000008;
pub const DF_STATIC_TLS: u64 = 0x00000010;

// DT_FLAGS_1 bitmasks
pub const DF_1_NOW: u64 = 0x00000001;
pub const DF_1_GLOBAL: u64 = 0x00000002;
pub const DF_1_GROUP: u64 = 0x00000004;
pub const DF_1_NODELETE: u64 = 0x00000008;
pub const DF_1_LOADFLTR: u64 = 0x00000010;
pub const DF_1_INITFIRST: u64 = 0x00000020;
pub const DF_1_NOOPEN: u64 = 0x00000040;
pub const DF_1_ORIGIN: u64 = 0x00000080;
pub const DF_1_DIRECT: u64 = 0x00000100;
pub const DF_1_TRANS: u64 = 0x00000200;
pub const DF_1_INTERPOSE: u64 = 0x00000400;
pub const DF_1_NODEFLIB: u64 = 0x00000800;
pub const DF_1_NODUMP: u64 = 0x00001000;
pub const DF_1_CONFALT: u64 = 0x00002000;
pub const DF_1_ENDFILTEE: u64 = 0x00004000;
pub const DF_1_DISPRELDNE: u64 = 0x00008000;
pub const DF_1_DISPRELPND: u64 = 0x00010000;
pub const DF_1_NODIRECT: u64 = 0x00020000;
pub const DF_1_IGNMULDEF: u64 = 0x00040000;
pub const DF_1_NOKSYMS: u64 = 0x00080000;
pub const DF_1_NOHDR: u64 = 0x00100000;
pub const DF_1_EDITED: u64 = 0x00200000;
pub const DF_1_NORELOC: u64 = 0x00400000;
pub const DF_1_SYMINTPOSE: u64 = 0x00800000;
pub const DF_1_GLOBAUDIT: u64 = 0x01000000;
pub const DF_1_SINGLETON: u64 = 0x02000000;
pub const DF_1_STUB: u64 = 0x04000000;
pub const DF_1_PIE: u64 = 0x08000000;

pub fn tagToStr(tag: u64): []const u8 {
    switch (tag) {
        DT_NULL => return "DT_NULL",
        DT_NEEDED => return "DT_NEEDED",
        DT_PLTRELSZ => return "DT_PLTRELSZ",
        DT_PLTGOT => return "DT_PLTGOT",
        DT_HASH => return "DT_HASH",
        DT_STRTAB => return "DT_STRTAB",
        DT_SYMTAB => return "DT_SYMTAB",
        DT_RELA => return "DT_RELA",
        DT_RELASZ => return "DT_RELASZ",
        DT_RELAENT => return "DT_RELAENT",
        DT_STRSZ => return "DT_STRSZ",
        DT_SYMENT => return "DT_SYMENT",
        DT_INIT => return "DT_INIT",
        DT_FINI => return "DT_FINI",
        DT_SONAME => return "DT_SONAME",
        DT_RPATH => return "DT_RPATH",
        DT_SYMBOLIC => return "DT_SYMBOLIC",
        DT_REL => return "DT_REL",
        DT_RELSZ => return "DT_RELSZ",
        DT_RELENT => return "DT_RELENT",
        DT_PLTREL => return "DT_PLTREL",
        DT_DEBUG => return "DT_DEBUG",
        DT_TEXTREL => return "DT_TEXTREL",
        DT_JMPREL => return "DT_JMPREL",
        DT_BIND_NOW => return "DT_BIND_NOW",
        DT_INIT_ARRAY => return "DT_INIT_ARRAY",
        DT_FINI_ARRAY => return "DT_FINI_ARRAY",
        DT_INIT_ARRAYSZ => return "DT_INIT_ARRAYSZ",
        DT_FINI_ARRAYSZ => return "DT_FINI_ARRAYSZ",
        DT_RUNPATH => return "DT_RUNPATH",
        DT_FLAGS => return "DT_FLAGS",
        DT_PREINIT_ARRAY => return "DT_PREINIT_ARRAY",
        DT_PREINIT_ARRAYSZ => return "DT_PREINIT_ARRAYSZ",
        DT_SYMTAB_SHNDX => return "DT_SYMTAB_SHNDX",
        DT_RELRSZ => return "DT_RELRSZ",
        DT_RELR => return "DT_RELR",
        DT_RELRENT => return "DT_RELRENT",
        DT_GNU_HASH => return "DT_GNU_HASH",
        DT_VERSYM => return "DT_VERSYM",
        DT_RELACOUNT => return "DT_RELACOUNT",
        DT_RELCOUNT => return "DT_RELCOUNT",
        DT_FLAGS_1 => return "DT_FLAGS_1",
        DT_VERDEF => return "DT_VERDEF",
        DT_VERDEFNUM => return "DT_VERDEFNUM",
        DT_VERNEED => return "DT_VERNEED",
        DT_VERNEEDNUM => return "DT_VERNEEDNUM",
        else => return "UNKNOWN_TAG",
    }
}

pub struct Dyn32 {
    pub d_tag: u32;
    pub d_val: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Dyn32 {
        const d_tag = try greadU32(bytes, offset, endian);
        const d_val = try greadU32(bytes, offset, endian);
        return Dyn32{ d_tag: d_tag, d_val: d_val };
    }

    pub fn toDyn(): Dyn {
        return Dyn{ d_tag: @as(u64, _.d_tag), d_val: @as(u64, _.d_val) };
    }
}

pub struct Dyn64 {
    pub d_tag: u64;
    pub d_val: u64;

    pub static fn parse(bytes: []const u8, offset: *usize, endian: Endian): !Dyn64 {
        const d_tag = try greadU64(bytes, offset, endian);
        const d_val = try greadU64(bytes, offset, endian);
        return Dyn64{ d_tag: d_tag, d_val: d_val };
    }

    pub fn toDyn(): Dyn {
        return Dyn{ d_tag: _.d_tag, d_val: _.d_val };
    }
}

pub struct Dyn {
    pub d_tag: u64;
    pub d_val: u64;

    pub static fn size(ctx: Ctx): usize {
        return if (ctx.isBig()) SIZEOF_DYN64 else SIZEOF_DYN32;
    }

    pub static fn parseOne(bytes: []const u8, offset: *usize, ctx: Ctx): !Dyn {
        if (ctx.isBig()) {
            const d64 = try Dyn64.parse(bytes, offset, ctx.le);
            return d64.toDyn();
        }
        const d32 = try Dyn32.parse(bytes, offset, ctx.le);
        return d32.toDyn();
    }

    pub fn tagStr(): []const u8 {
        return tagToStr(_.d_tag);
    }
}

/// Converts a virtual memory address to a file offset using PT_LOAD segments.
pub fn vmToOffset(addr: u64, phdrs: []const ProgramHeader): usize? {
    let i: usize = 0;
    while (i < phdrs.len) {
        const ph = phdrs[i];
        if (ph.p_type == PT_LOAD) {
            if (addr >= ph.p_vaddr and addr < ph.p_vaddr +| ph.p_memsz) {
                const delta = addr - ph.p_vaddr;
                if (delta <= ph.p_filesz) {
                    return @intCast(ph.p_offset + delta);
                }
            }
        }
        i += 1;
    }
    return null;
}

/// Aggregated dynamic linking information extracted from `PT_DYNAMIC`.
pub struct DynamicInfo {
    pub rela: usize;
    pub relasz: usize;
    pub relaent: usize;
    pub relacount: usize;
    pub rel: usize;
    pub relsz: usize;
    pub relent: usize;
    pub relcount: usize;
    pub relr: usize;
    pub relrsz: usize;
    pub relrent: usize;
    pub gnu_hash: usize?;
    pub hash: usize?;
    pub strtab: usize;
    pub strsz: usize;
    pub symtab: usize;
    pub syment: usize;
    pub pltgot: usize;
    pub pltrelsz: usize;
    pub pltrel: u64;
    pub jmprel: usize;
    pub verneed: u64;
    pub verneednum: u64;
    pub verdef: u64;
    pub verdefnum: u64;
    pub versym: u64;
    pub init_addr: usize;
    pub fini_addr: usize;
    pub init_array: usize;
    pub init_arraysz: usize;
    pub fini_array: usize;
    pub fini_arraysz: usize;
    pub needed_count: usize;
    pub flags: u64;
    pub flags_1: u64;
    pub soname: usize;
    pub rpath_count: usize;
    pub runpath_count: usize;
    pub textrel: bool;

    pub static fn empty(): DynamicInfo {
        return DynamicInfo{
            rela: 0,
            relasz: 0,
            relaent: 0,
            relacount: 0,
            rel: 0,
            relsz: 0,
            relent: 0,
            relcount: 0,
            relr: 0,
            relrsz: 0,
            relrent: 0,
            gnu_hash: null,
            hash: null,
            strtab: 0,
            strsz: 0,
            symtab: 0,
            syment: 0,
            pltgot: 0,
            pltrelsz: 0,
            pltrel: 0,
            jmprel: 0,
            verneed: 0,
            verneednum: 0,
            verdef: 0,
            verdefnum: 0,
            versym: 0,
            init_addr: 0,
            fini_addr: 0,
            init_array: 0,
            init_arraysz: 0,
            fini_array: 0,
            fini_arraysz: 0,
            needed_count: 0,
            flags: 0,
            flags_1: 0,
            soname: 0,
            rpath_count: 0,
            runpath_count: 0,
            textrel: false,
        };
    }

    pub static fn init(dyns: []const Dyn, phdrs: []const ProgramHeader): DynamicInfo {
        let info = DynamicInfo.empty();
        let i: usize = 0;
        while (i < dyns.len) {
            const d = dyns[i];
            switch (d.d_tag) {
                DT_RELA => info.rela = vmToOffset(d.d_val, phdrs) orelse 0,
                DT_RELASZ => info.relasz = @intCast(d.d_val),
                DT_RELAENT => info.relaent = @intCast(d.d_val),
                DT_RELACOUNT => info.relacount = @intCast(d.d_val),
                DT_REL => info.rel = vmToOffset(d.d_val, phdrs) orelse 0,
                DT_RELSZ => info.relsz = @intCast(d.d_val),
                DT_RELENT => info.relent = @intCast(d.d_val),
                DT_RELCOUNT => info.relcount = @intCast(d.d_val),
                DT_RELR => info.relr = vmToOffset(d.d_val, phdrs) orelse 0,
                DT_RELRSZ => info.relrsz = @intCast(d.d_val),
                DT_RELRENT => info.relrent = @intCast(d.d_val),
                DT_GNU_HASH => info.gnu_hash = vmToOffset(d.d_val, phdrs),
                DT_HASH => info.hash = vmToOffset(d.d_val, phdrs),
                DT_STRTAB => info.strtab = vmToOffset(d.d_val, phdrs) orelse 0,
                DT_STRSZ => info.strsz = @intCast(d.d_val),
                DT_SYMTAB => info.symtab = vmToOffset(d.d_val, phdrs) orelse 0,
                DT_SYMENT => info.syment = @intCast(d.d_val),
                DT_PLTGOT => info.pltgot = @intCast(d.d_val),
                DT_PLTRELSZ => info.pltrelsz = @intCast(d.d_val),
                DT_PLTREL => info.pltrel = d.d_val,
                DT_JMPREL => info.jmprel = vmToOffset(d.d_val, phdrs) orelse 0,
                DT_VERNEED => info.verneed = @as(u64, vmToOffset(d.d_val, phdrs) orelse 0),
                DT_VERNEEDNUM => info.verneednum = d.d_val,
                DT_VERDEF => info.verdef = @as(u64, vmToOffset(d.d_val, phdrs) orelse 0),
                DT_VERDEFNUM => info.verdefnum = d.d_val,
                DT_VERSYM => info.versym = @as(u64, vmToOffset(d.d_val, phdrs) orelse 0),
                DT_INIT => info.init_addr = @intCast(d.d_val),
                DT_FINI => info.fini_addr = @intCast(d.d_val),
                DT_INIT_ARRAY => info.init_array = @intCast(d.d_val),
                DT_INIT_ARRAYSZ => info.init_arraysz = @intCast(d.d_val),
                DT_FINI_ARRAY => info.fini_array = @intCast(d.d_val),
                DT_FINI_ARRAYSZ => info.fini_arraysz = @intCast(d.d_val),
                DT_NEEDED => info.needed_count += 1,
                DT_FLAGS => info.flags = d.d_val,
                DT_FLAGS_1 => info.flags_1 = d.d_val,
                DT_SONAME => info.soname = @intCast(d.d_val),
                DT_RPATH => info.rpath_count += 1,
                DT_RUNPATH => info.runpath_count += 1,
                DT_TEXTREL => info.textrel = true,
                else => {},
            }
            i += 1;
        }
        return info;
    }

    pub fn isPie(): bool {
        return (_.flags_1 & DF_1_PIE) != 0;
    }
}

/// Parsed dynamic linking table (`PT_DYNAMIC` or `SHT_DYNAMIC`).
pub struct Dynamic {
    pub dyns: std.ArrayListUnmanaged(Dyn);
    pub info: DynamicInfo;
    pub allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        _.dyns.deinit(_.allocator);
    }

    pub static fn parseFromPhdrs(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        phdrs: []const ProgramHeader,
        ctx: Ctx,
    ): !Dynamic? {
        let i: usize = 0;
        while (i < phdrs.len) {
            const ph = phdrs[i];
            if (ph.p_type == PT_DYNAMIC) {
                const start: usize = @intCast(ph.p_offset);
                const sz: usize = @intCast(ph.p_filesz);
                const end = try checkedAdd(start, sz);
                if (end > bytes.len) return GoblinError.BufferTooShort;
                const ent = Dyn.size(ctx);
                let dyns = std.ArrayListUnmanaged(Dyn).empty;
                errdefer dyns.deinit(allocator);
                let off: usize = start + 0;
                while (off + ent <= end) {
                    const d = try Dyn.parseOne(bytes, *off, ctx);
                    dyns.append(allocator, d) catch return GoblinError.OutOfMemory;
                    if (d.d_tag == DT_NULL) break;
                }
                const info = DynamicInfo.init(dyns.items, phdrs);
                return Dynamic{
                    dyns: dyns,
                    info: info,
                    allocator: allocator,
                };
            }
            i += 1;
        }
        return null;
    }

    pub static fn parseFromShdrs(
        allocator: std.mem.Allocator,
        bytes: []const u8,
        shdrs: []const SectionHeader,
        phdrs: []const ProgramHeader,
        ctx: Ctx,
    ): !Dynamic? {
        let i: usize = 0;
        while (i < shdrs.len) {
            const sh = shdrs[i];
            if (sh.sh_type == SHT_DYNAMIC) {
                const start: usize = @intCast(sh.sh_offset);
                const sz: usize = @intCast(sh.sh_size);
                const end = try checkedAdd(start, sz);
                if (end > bytes.len) return GoblinError.BufferTooShort;
                const ent = Dyn.size(ctx);
                let dyns = std.ArrayListUnmanaged(Dyn).empty;
                errdefer dyns.deinit(allocator);
                let off: usize = start + 0;
                while (off + ent <= end) {
                    const d = try Dyn.parseOne(bytes, *off, ctx);
                    dyns.append(allocator, d) catch return GoblinError.OutOfMemory;
                    if (d.d_tag == DT_NULL) break;
                }
                const info = DynamicInfo.init(dyns.items, phdrs);
                return Dynamic{
                    dyns: dyns,
                    info: info,
                    allocator: allocator,
                };
            }
            i += 1;
        }
        return null;
    }

    pub fn getLibraries(allocator: std.mem.Allocator, dynstrtab: Strtab): !std.ArrayListUnmanaged([]const u8) {
        let libs = std.ArrayListUnmanaged([]const u8).empty;
        errdefer libs.deinit(allocator);
        let i: usize = 0;
        while (i < _.dyns.items.len) {
            const d = _.dyns.items[i];
            if (d.d_tag == DT_NEEDED) {
                if (name := dynstrtab.getAt(@intCast(d.d_val))) {
                    libs.append(allocator, name) catch return GoblinError.OutOfMemory;
                }
            }
            i += 1;
        }
        return libs;
    }

    pub fn getRpaths(allocator: std.mem.Allocator, dynstrtab: Strtab): !std.ArrayListUnmanaged([]const u8) {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.dyns.items.len) {
            const d = _.dyns.items[i];
            if (d.d_tag == DT_RPATH) {
                if (name := dynstrtab.getAt(@intCast(d.d_val))) {
                    out.append(allocator, name) catch return GoblinError.OutOfMemory;
                }
            }
            i += 1;
        }
        return out;
    }

    pub fn getRunpaths(allocator: std.mem.Allocator, dynstrtab: Strtab): !std.ArrayListUnmanaged([]const u8) {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.dyns.items.len) {
            const d = _.dyns.items[i];
            if (d.d_tag == DT_RUNPATH) {
                if (name := dynstrtab.getAt(@intCast(d.d_val))) {
                    out.append(allocator, name) catch return GoblinError.OutOfMemory;
                }
            }
            i += 1;
        }
        return out;
    }
}
