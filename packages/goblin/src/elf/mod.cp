// goblin/src/elf/mod.cp — High-level ELF32/ELF64 binary parser

import { GoblinError } from "../error.cp";
import { Ctx, preadCStr, preadSlice, checkedAdd } from "../container.cp";
import { ParseOptions } from "../options.cp";
import { Strtab } from "../strtab.cp";
import { Header, ET_DYN } from "./header.cp";
import { ProgramHeader, PT_INTERP, PT_NOTE, PT_LOAD } from "./program_header.cp";
import { SectionHeader, SHT_SYMTAB, SHT_DYNSYM, SHT_STRTAB, SHT_RELA, SHT_REL, SHT_RELR, SHT_NOTE, SHT_GNU_VERSYM, SHT_GNU_VERDEF, SHT_GNU_VERNEED, SHN_XINDEX } from "./section_header.cp";
import { Sym, Symtab } from "./sym.cp";
import { Dynamic, DT_RELA, DT_REL } from "./dyn.cp";
import { RelocSection, parseRelr } from "./reloc.cp";
import { Note, NoteIterator } from "./note.cp";
import { VersymSection, VerdefSection, VerneedSection } from "./symver.cp";

pub struct ShdrRelocEntry {
    pub shdr_index: usize;
    pub relocs: RelocSection;
}

/// High-level parsed ELF32/ELF64 object.
pub struct Elf {
    pub header: Header;
    pub program_headers: std.ArrayListUnmanaged(ProgramHeader);
    pub section_headers: std.ArrayListUnmanaged(SectionHeader);
    pub shdr_strtab: Strtab;
    pub dynamic: Dynamic?;
    pub dynsyms: Symtab;
    pub dynstrtab: Strtab;
    pub syms: Symtab;
    pub strtab: Strtab;
    pub dynrelas: RelocSection;
    pub dynrels: RelocSection;
    pub pltrelocs: RelocSection;
    pub shdr_relocs: std.ArrayListUnmanaged(ShdrRelocEntry);
    pub relr_addrs: std.ArrayListUnmanaged(u64);
    pub soname: ([]const u8)?;
    pub interpreter: ([]const u8)?;
    pub libraries: std.ArrayListUnmanaged([]const u8);
    pub is_64: bool;
    pub is_lib: bool;
    pub entry: u64;
    pub little_endian: bool;
    pub versym: VersymSection?;
    pub verdef: VerdefSection?;
    pub verneed: VerneedSection?;
    pub rpaths: std.ArrayListUnmanaged([]const u8);
    pub runpaths: std.ArrayListUnmanaged([]const u8);
    pub allocator: std.mem.Allocator;

    pub static fn parseHeader(bytes: []const u8): !Header {
        return Header.parse(bytes);
    }

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8): !Elf {
        return Elf.parseWithOpts(allocator, bytes, ParseOptions.defaultOptions());
    }

    pub static fn parseWithOpts(allocator: std.mem.Allocator, bytes: []const u8, opts: ParseOptions): !Elf {
        const header = try Header.parse(bytes);
        return Elf.parseFromHeader(allocator, header, bytes, opts);
    }

    pub static fn parseFromHeader(
        allocator: std.mem.Allocator,
        header: Header,
        bytes: []const u8,
        opts: ParseOptions,
    ): !Elf {
        const ctx = try header.ctx();
        const permissive = opts.isPermissive();

        // Parse program headers
        let program_headers = std.ArrayListUnmanaged(ProgramHeader).empty;
        errdefer program_headers.deinit(allocator);
        if (header.e_phoff > 0 and header.e_phnum > 0) {
            program_headers = ProgramHeader.parse(
                allocator,
                bytes,
                @intCast(header.e_phoff),
                @as(usize, header.e_phnum),
                ctx,
            ) catch |e| blk: {
                if (permissive) break :blk std.ArrayListUnmanaged(ProgramHeader).empty;
                return e;
            };
        }

        // Parse section headers
        let section_headers = std.ArrayListUnmanaged(SectionHeader).empty;
        errdefer section_headers.deinit(allocator);
        if (header.e_shoff > 0) {
            let shnum: usize = @as(usize, header.e_shnum);
            if (shnum == 0) {
                // Extended section count in section header 0's sh_size
                let first_off: usize = @intCast(header.e_shoff);
                if (first_off + SectionHeader.size(ctx) <= bytes.len) {
                    const sh0 = SectionHeader.parseOne(bytes, *first_off, ctx) catch SectionHeader.empty();
                    shnum = @intCast(sh0.sh_size);
                }
            }
            if (shnum > 0) {
                section_headers = SectionHeader.parse(
                    allocator,
                    bytes,
                    @intCast(header.e_shoff),
                    shnum,
                    ctx,
                ) catch |e| blk: {
                    if (permissive) break :blk std.ArrayListUnmanaged(SectionHeader).empty;
                    return e;
                };
            }
        }

        // Resolve shdr_strtab
        let shstrndx: usize = @as(usize, header.e_shstrndx);
        if (shstrndx == @as(usize, SHN_XINDEX) and section_headers.items.len > 0) {
            shstrndx = @as(usize, section_headers.items[0].sh_link);
        }
        let shdr_strtab = Strtab.empty();
        errdefer shdr_strtab.deinit();
        if (shstrndx > 0 and shstrndx < section_headers.items.len) {
            const sh = section_headers.items[shstrndx];
            shdr_strtab = try Strtab.parseWithOpts(
                allocator,
                bytes,
                @intCast(sh.sh_offset),
                @intCast(sh.sh_size),
                0,
                opts,
            );
        }

        // Interpreter (PT_INTERP)
        let interpreter: ([]const u8)? = null;
        let pi: usize = 0;
        while (pi < program_headers.items.len) {
            const ph = program_headers.items[pi];
            if (ph.p_type == PT_INTERP and ph.p_filesz > 0) {
                const start: usize = @intCast(ph.p_offset);
                const sz: usize = @intCast(ph.p_filesz);
                if (start + sz <= bytes.len) {
                    interpreter = preadCStr(bytes[start .. start + sz], 0) catch null;
                }
                break;
            }
            pi += 1;
        }

        // Dynamic section
        let dynamic: Dynamic? = Dynamic.parseFromPhdrs(allocator, bytes, program_headers.items, ctx) catch |e| blk: {
            if (permissive) break :blk null;
            return e;
        };
        if (dynamic == null and section_headers.items.len > 0) {
            dynamic = Dynamic.parseFromShdrs(allocator, bytes, section_headers.items, program_headers.items, ctx) catch |e| blk: {
                if (permissive) break :blk null;
                return e;
            };
        }
        errdefer {
            if (dynamic != null) {
                dynamic.?.deinit();
            }
        }

        // Dynamic string table & symbols
        let dynstrtab = Strtab.empty();
        errdefer dynstrtab.deinit();
        let dynsyms = Symtab.empty(ctx);
        let dynrelas = RelocSection.empty(ctx);
        let dynrels = RelocSection.empty(ctx);
        let pltrelocs = RelocSection.empty(ctx);
        let relr_addrs = std.ArrayListUnmanaged(u64).empty;
        errdefer relr_addrs.deinit(allocator);
        let libraries = std.ArrayListUnmanaged([]const u8).empty;
        errdefer libraries.deinit(allocator);
        let rpaths = std.ArrayListUnmanaged([]const u8).empty;
        errdefer rpaths.deinit(allocator);
        let runpaths = std.ArrayListUnmanaged([]const u8).empty;
        errdefer runpaths.deinit(allocator);
        let soname: ([]const u8)? = null;

        if (dyn_val := dynamic) {
            const info = dyn_val.info;
            if (info.strtab > 0 and info.strsz > 0) {
                dynstrtab = try Strtab.parseWithOpts(allocator, bytes, info.strtab, info.strsz, 0, opts);
            }
            if (info.soname > 0) {
                soname = dynstrtab.getAt(info.soname);
            }
            libraries = try dyn_val.getLibraries(allocator, dynstrtab);
            rpaths = try dyn_val.getRpaths(allocator, dynstrtab);
            runpaths = try dyn_val.getRunpaths(allocator, dynstrtab);

            if (info.rela > 0 and info.relasz > 0) {
                dynrelas = RelocSection.parse(bytes, info.rela, info.relasz, true, ctx) catch RelocSection.empty(ctx);
            }
            if (info.rel > 0 and info.relsz > 0) {
                dynrels = RelocSection.parse(bytes, info.rel, info.relsz, false, ctx) catch RelocSection.empty(ctx);
            }
            if (info.jmprel > 0 and info.pltrelsz > 0) {
                const is_plt_rela = info.pltrel == DT_RELA;
                pltrelocs = RelocSection.parse(bytes, info.jmprel, info.pltrelsz, is_plt_rela, ctx) catch RelocSection.empty(ctx);
            }
            if (info.relr > 0 and info.relrsz > 0) {
                relr_addrs = parseRelr(allocator, bytes, info.relr, info.relrsz, ctx) catch std.ArrayListUnmanaged(u64).empty;
            }
        }

        // Static symbols, dynamic symbols fallback, section relocations, and symver
        let syms = Symtab.empty(ctx);
        let strtab = Strtab.empty();
        errdefer strtab.deinit();
        let shdr_relocs = std.ArrayListUnmanaged(ShdrRelocEntry).empty;
        errdefer shdr_relocs.deinit(allocator);
        let versym: VersymSection? = null;
        let verdef: VerdefSection? = null;
        let verneed: VerneedSection? = null;

        let si: usize = 0;
        while (si < section_headers.items.len) {
            const sh = section_headers.items[si];
            if (sh.sh_type == SHT_SYMTAB) {
                const ent = if (sh.sh_entsize > 0) @as(usize, @intCast(sh.sh_entsize)) else Sym.size(ctx);
                const count = if (ent > 0) @as(usize, @intCast(sh.sh_size)) / ent else 0;
                syms = Symtab.parse(bytes, @intCast(sh.sh_offset), count, ctx) catch Symtab.empty(ctx);
                const link: usize = @as(usize, sh.sh_link);
                if (link < section_headers.items.len) {
                    const lsh = section_headers.items[link];
                    strtab.deinit();
                    strtab = try Strtab.parseWithOpts(allocator, bytes, @intCast(lsh.sh_offset), @intCast(lsh.sh_size), 0, opts);
                }
            } else if (sh.sh_type == SHT_DYNSYM) {
                const ent = if (sh.sh_entsize > 0) @as(usize, @intCast(sh.sh_entsize)) else Sym.size(ctx);
                const count = if (ent > 0) @as(usize, @intCast(sh.sh_size)) / ent else 0;
                dynsyms = Symtab.parse(bytes, @intCast(sh.sh_offset), count, ctx) catch Symtab.empty(ctx);
                if (dynstrtab.isEmpty()) {
                    const link: usize = @as(usize, sh.sh_link);
                    if (link < section_headers.items.len) {
                        const lsh = section_headers.items[link];
                        dynstrtab = try Strtab.parseWithOpts(allocator, bytes, @intCast(lsh.sh_offset), @intCast(lsh.sh_size), 0, opts);
                    }
                }
            } else if (sh.sh_type == SHT_RELA or sh.sh_type == SHT_REL) {
                const is_rela = sh.sh_type == SHT_RELA;
                const relsec = RelocSection.parse(bytes, @intCast(sh.sh_offset), @intCast(sh.sh_size), is_rela, ctx) catch RelocSection.empty(ctx);
                shdr_relocs.append(allocator, ShdrRelocEntry{ shdr_index: si, relocs: relsec }) catch return GoblinError.OutOfMemory;
            } else if (sh.sh_type == SHT_GNU_VERSYM) {
                versym = VersymSection.parse(bytes, @intCast(sh.sh_offset), @intCast(sh.sh_size), ctx) catch null;
            } else if (sh.sh_type == SHT_GNU_VERDEF) {
                verdef = VerdefSection.parse(allocator, bytes, @intCast(sh.sh_offset), @as(usize, sh.sh_info), ctx) catch null;
            } else if (sh.sh_type == SHT_GNU_VERNEED) {
                verneed = VerneedSection.parse(allocator, bytes, @intCast(sh.sh_offset), @as(usize, sh.sh_info), ctx) catch null;
            }
            si += 1;
        }

        const is_lib = header.e_type == ET_DYN and interpreter == null;

        return Elf{
            header: header,
            program_headers: program_headers,
            section_headers: section_headers,
            shdr_strtab: shdr_strtab,
            dynamic: dynamic,
            dynsyms: dynsyms,
            dynstrtab: dynstrtab,
            syms: syms,
            strtab: strtab,
            dynrelas: dynrelas,
            dynrels: dynrels,
            pltrelocs: pltrelocs,
            shdr_relocs: shdr_relocs,
            relr_addrs: relr_addrs,
            soname: soname,
            interpreter: interpreter,
            libraries: libraries,
            is_64: ctx.isBig(),
            is_lib: is_lib,
            entry: header.e_entry,
            little_endian: ctx.isLittleEndian(),
            versym: versym,
            verdef: verdef,
            verneed: verneed,
            rpaths: rpaths,
            runpaths: runpaths,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.program_headers.deinit(_.allocator);
        _.section_headers.deinit(_.allocator);
        _.shdr_strtab.deinit();
        if (_.dynamic != null) {
            _.dynamic.?.deinit();
        }
        _.dynstrtab.deinit();
        _.strtab.deinit();
        _.shdr_relocs.deinit(_.allocator);
        _.relr_addrs.deinit(_.allocator);
        _.libraries.deinit(_.allocator);
        _.rpaths.deinit(_.allocator);
        _.runpaths.deinit(_.allocator);
        if (_.verdef != null) {
            _.verdef.?.deinit();
        }
        if (_.verneed != null) {
            _.verneed.?.deinit();
        }
    }

    /// Returns a NoteIterator for the first `PT_NOTE` segment or `SHT_NOTE` section.
    pub fn iterNotes(bytes: []const u8): NoteIterator? {
        const endian = _.header.endianness() catch return null;
        let i: usize = 0;
        while (i < _.program_headers.items.len) {
            const ph = _.program_headers.items[i];
            if (ph.p_type == PT_NOTE and ph.p_filesz > 0) {
                const start: usize = @intCast(ph.p_offset);
                const sz: usize = @intCast(ph.p_filesz);
                if (start + sz <= bytes.len) {
                    return NoteIterator.init(bytes[start .. start + sz], @intCast(ph.p_align), endian);
                }
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < _.section_headers.items.len) {
            const sh = _.section_headers.items[j];
            if (sh.sh_type == SHT_NOTE and sh.sh_size > 0) {
                const start: usize = @intCast(sh.sh_offset);
                const sz: usize = @intCast(sh.sh_size);
                if (start + sz <= bytes.len) {
                    return NoteIterator.init(bytes[start .. start + sz], @intCast(sh.sh_addralign), endian);
                }
            }
            j += 1;
        }
        return null;
    }

    /// Looks up a section header by name.
    pub fn sectionByName(name: []const u8): SectionHeader? {
        let i: usize = 0;
        while (i < _.section_headers.items.len) {
            const sh = _.section_headers.items[i];
            if (sname := _.shdr_strtab.getAt(sh.sh_name)) {
                if (std.mem.eql(u8, sname, name)) {
                    return sh;
                }
            }
            i += 1;
        }
        return null;
    }
}
