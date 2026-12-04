// Source: crates.io/object (https://github.com/gimli-rs/object)
// Low-level and high-level ELF32/ELF64 binary writer mirroring
// `object::write::elf::{writer, object}`.

import {
    Architecture,
    Endianness,
    RelocationEncoding,
    RelocationFlags,
    RelocationFlagsKind,
    RelocationKind,
    SectionKindTag,
    SymbolKind,
    SymbolScope,
} from "../common.cp";
import {
    ELFMAG,
    ELFCLASS32,
    ELFCLASS64,
    ELFDATA2LSB,
    ELFDATA2MSB,
    EV_CURRENT,
    ET_REL,
    EM_386,
    EM_X86_64,
    EM_ARM,
    EM_AARCH64,
    EM_RISCV,
    EM_MIPS,
    EM_PPC,
    EM_PPC64,
    EM_S390,
    EM_LOONGARCH,
    SHT_NULL,
    SHT_PROGBITS,
    SHT_SYMTAB,
    SHT_STRTAB,
    SHT_RELA,
    SHT_NOBITS,
    SHT_REL,
    SHT_NOTE,
    SHT_GROUP,
    SHF_WRITE,
    SHF_ALLOC,
    SHF_EXECINSTR,
    SHF_MERGE,
    SHF_STRINGS,
    SHF_TLS,
    STB_LOCAL,
    STB_GLOBAL,
    STB_WEAK,
    STT_NOTYPE,
    STT_OBJECT,
    STT_FUNC,
    STT_SECTION,
    STT_FILE,
    STT_TLS,
    STV_DEFAULT,
    STV_HIDDEN,
    R_X86_64_64,
    R_X86_64_PC32,
    R_X86_64_PLT32,
    R_X86_64_GOTPCREL,
    R_X86_64_32,
    R_X86_64_32S,
    R_X86_64_PC64,
    R_AARCH64_ABS64,
    R_AARCH64_ABS32,
    R_AARCH64_PREL64,
    R_AARCH64_PREL32,
    R_AARCH64_CALL26,
    R_RISCV_32,
    R_RISCV_64,
    R_RISCV_32_PCREL,
    R_386_32,
    R_386_PC32,
    R_386_PLT32,
} from "../elf.cp";
import { alignUp } from "../read/mod.cp";
import {
    SliceWriter,
    WriteObjError,
    WriteSectionSpec,
    WriteSymbolSpec,
} from "./mod.cp";

const FEATURE_OBJECT_WRITE_ELF: bool = true;

// ============================================================================
// ELF Writer Specifications
// ============================================================================

/// Parameters for writing an ELF32 or ELF64 file header (`object::write::elf::FileHeader`).
@cfg(FEATURE_OBJECT_WRITE_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfWriteFileHeader {
    /// OS/ABI identifier (`ELFOSABI_*`).
    pub os_abi: u8 = 0,
    /// ABI version.
    pub abi_version: u8 = 0,
    /// Object file type (`ET_REL`, `ET_EXEC`, `ET_DYN`).
    pub e_type: u16 = ET_REL,
    /// Machine architecture (`EM_*`).
    pub e_machine: u16 = EM_X86_64,
    /// Entry point virtual address.
    pub e_entry: u64 = 0,
    /// Processor-specific flags.
    pub e_flags: u32 = 0,
}

/// Parameters for writing an ELF program header (`object::write::elf::ProgramHeader`).
@cfg(FEATURE_OBJECT_WRITE_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfWriteProgramHeader {
    /// Segment type (`PT_*`).
    pub p_type: u32 = 0,
    /// Segment permission flags (`PF_*`).
    pub p_flags: u32 = 0,
    /// File offset.
    pub p_offset: u64 = 0,
    /// Virtual address.
    pub p_vaddr: u64 = 0,
    /// Physical address.
    pub p_paddr: u64 = 0,
    /// File size in bytes.
    pub p_filesz: u64 = 0,
    /// Memory size in bytes.
    pub p_memsz: u64 = 0,
    /// Alignment.
    pub p_align: u64 = 0,
}

/// Parameters for writing an ELF section header (`object::write::elf::SectionHeader`).
@cfg(FEATURE_OBJECT_WRITE_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfWriteSectionHeader {
    /// Name offset in `.shstrtab`.
    pub name: u32 = 0,
    /// Section type (`SHT_*`).
    pub sh_type: u32 = SHT_NULL,
    /// Section flags (`SHF_*`).
    pub sh_flags: u64 = 0,
    /// Virtual address.
    pub sh_addr: u64 = 0,
    /// File offset.
    pub sh_offset: u64 = 0,
    /// Size in bytes.
    pub sh_size: u64 = 0,
    /// Associated section index (`sh_link`).
    pub sh_link: u32 = 0,
    /// Extra section info (`sh_info`).
    pub sh_info: u32 = 0,
    /// Alignment.
    pub sh_addralign: u64 = 0,
    /// Table entry size (`sh_entsize`).
    pub sh_entsize: u64 = 0,
}

/// Parameters for writing an ELF symbol entry (`object::write::elf::Sym`).
@cfg(FEATURE_OBJECT_WRITE_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfWriteSym {
    /// Name offset in `.strtab`.
    pub name: u32 = 0,
    /// `st_info` byte (`(bind << 4) | (type & 0x0F)`).
    pub st_info: u8 = 0,
    /// `st_other` visibility byte.
    pub st_other: u8 = STV_DEFAULT,
    /// Section header index (`st_shndx`).
    pub st_shndx: u16 = 0,
    /// Symbol value / offset.
    pub st_value: u64 = 0,
    /// Symbol size in bytes.
    pub st_size: u64 = 0,
}

/// Parameters for writing an ELF relocation entry (`object::write::elf::Rel`).
@cfg(FEATURE_OBJECT_WRITE_ELF)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ElfWriteRel {
    /// Relocation offset.
    pub r_offset: u64 = 0,
    /// Symbol table index.
    pub r_sym: u32 = 0,
    /// Architecture-specific relocation type.
    pub r_type: u32 = 0,
    /// Explicit signed addend (for `SHT_RELA`).
    pub r_addend: i64 = 0,
}

/// Map an `Architecture` to its ELF `e_machine` constant.
@cfg(FEATURE_OBJECT_WRITE_ELF)
pub fn elfMachineForArch(arch: Architecture): WriteObjError!u16 {
    match (arch) {
        Architecture.I386 => { return EM_386; }
        Architecture.X86_64 => { return EM_X86_64; }
        Architecture.X86_64X32 => { return EM_X86_64; }
        Architecture.Arm => { return EM_ARM; }
        Architecture.Aarch64 => { return EM_AARCH64; }
        Architecture.Aarch64Ilp32 => { return EM_AARCH64; }
        Architecture.Riscv32 => { return EM_RISCV; }
        Architecture.Riscv64 => { return EM_RISCV; }
        Architecture.Mips => { return EM_MIPS; }
        Architecture.Mips64 => { return EM_MIPS; }
        Architecture.PowerPc => { return EM_PPC; }
        Architecture.PowerPc64 => { return EM_PPC64; }
        Architecture.S390x => { return EM_S390; }
        Architecture.LoongArch32 => { return EM_LOONGARCH; }
        Architecture.LoongArch64 => { return EM_LOONGARCH; }
        _ => { return WriteObjError.Unsupported; }
    }
}

/// Encode generic `RelocationFlags` into an ELF `r_type` for `arch`.
@cfg(FEATURE_OBJECT_WRITE_ELF)
pub fn elfRelocTypeForFlags(arch: Architecture, flags: RelocationFlags): WriteObjError!u32 {
    if (flags.kind == RelocationFlagsKind.Elf) {
        return flags.r_type;
    }
    if (flags.kind != RelocationFlagsKind.Generic) {
        return WriteObjError.InvalidRelocation;
    }
    match (arch) {
        Architecture.X86_64 => {
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 64) { return R_X86_64_64; }
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 32) {
                if (flags.encoding == RelocationEncoding.X86Signed) { return R_X86_64_32S; }
                return R_X86_64_32;
            }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 32) { return R_X86_64_PC32; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 64) { return R_X86_64_PC64; }
            if (flags.reloc_kind == RelocationKind.PltRelative && flags.size == 32) { return R_X86_64_PLT32; }
            if (flags.reloc_kind == RelocationKind.GotRelative && flags.size == 32) { return R_X86_64_GOTPCREL; }
            return WriteObjError.InvalidRelocation;
        }
        Architecture.I386 => {
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 32) { return R_386_32; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 32) { return R_386_PC32; }
            if (flags.reloc_kind == RelocationKind.PltRelative && flags.size == 32) { return R_386_PLT32; }
            return WriteObjError.InvalidRelocation;
        }
        Architecture.Aarch64 => {
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 64) { return R_AARCH64_ABS64; }
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 32) { return R_AARCH64_ABS32; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 64) { return R_AARCH64_PREL64; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 32) { return R_AARCH64_PREL32; }
            if (flags.reloc_kind == RelocationKind.PltRelative && flags.size == 26) { return R_AARCH64_CALL26; }
            return WriteObjError.InvalidRelocation;
        }
        Architecture.Riscv64 => {
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 64) { return R_RISCV_64; }
            if (flags.reloc_kind == RelocationKind.Absolute && flags.size == 32) { return R_RISCV_32; }
            if (flags.reloc_kind == RelocationKind.Relative && flags.size == 32) { return R_RISCV_32_PCREL; }
            return WriteObjError.InvalidRelocation;
        }
        _ => { return WriteObjError.Unsupported; }
    }
}

/// Derive `(sh_type, sh_flags)` for a high-level `WriteSectionSpec`.
@cfg(FEATURE_OBJECT_WRITE_ELF)
pub fn elfSectionTypeAndFlags(spec: WriteSectionSpec): [2]u64 {
    let sh_type: u64 = SHT_PROGBITS as u64;
    let sh_flags: u64 = 0;
    match (spec.kind.tag) {
        SectionKindTag.Text => { sh_flags = (SHF_ALLOC | SHF_EXECINSTR) as u64; }
        SectionKindTag.Data => { sh_flags = (SHF_ALLOC | SHF_WRITE) as u64; }
        SectionKindTag.ReadOnlyData => { sh_flags = SHF_ALLOC as u64; }
        SectionKindTag.ReadOnlyDataWithRel => { sh_flags = (SHF_ALLOC | SHF_WRITE) as u64; }
        SectionKindTag.ReadOnlyString => { sh_flags = (SHF_ALLOC | SHF_MERGE | SHF_STRINGS) as u64; }
        SectionKindTag.UninitializedData => { sh_type = SHT_NOBITS as u64; sh_flags = (SHF_ALLOC | SHF_WRITE) as u64; }
        SectionKindTag.Tls => { sh_flags = (SHF_ALLOC | SHF_WRITE | SHF_TLS) as u64; }
        SectionKindTag.UninitializedTls => { sh_type = SHT_NOBITS as u64; sh_flags = (SHF_ALLOC | SHF_WRITE | SHF_TLS) as u64; }
        SectionKindTag.Note => { sh_type = SHT_NOTE as u64; }
        SectionKindTag.OtherString => { sh_flags = (SHF_MERGE | SHF_STRINGS) as u64; }
        SectionKindTag.Elf => { sh_type = spec.kind.elf_type as u64; }
        _ => {}
    }
    const out: [2]u64 = [sh_type, sh_flags];
    return out;
}

/// Encode `(st_info, st_other)` for a `WriteSymbolSpec`.
@cfg(FEATURE_OBJECT_WRITE_ELF)
pub fn elfSymbolInfoAndOther(spec: WriteSymbolSpec): [2]u8 {
    let bind: u8 = STB_LOCAL;
    if (spec.weak) {
        bind = STB_WEAK;
    } else if (spec.scope != SymbolScope.Compilation) {
        bind = STB_GLOBAL;
    }
    let stype: u8 = STT_NOTYPE;
    match (spec.kind) {
        SymbolKind.Text => { stype = STT_FUNC; }
        SymbolKind.Data => { stype = STT_OBJECT; }
        SymbolKind.Section => { stype = STT_SECTION; }
        SymbolKind.File => { stype = STT_FILE; }
        SymbolKind.Tls => { stype = STT_TLS; }
        _ => { stype = STT_NOTYPE; }
    }
    const other: u8 = if (spec.scope == SymbolScope.Linkage) STV_HIDDEN else STV_DEFAULT;
    const out: [2]u8 = [(bind << 4) | (stype & 0x0F), other];
    return out;
}

// ============================================================================
// Two-Pass ELF32/ELF64 Binary Writer (`object::write::elf::Writer`)
// ============================================================================

/// Two-pass ELF32/ELF64 binary writer (Pass 1: reserve offsets; Pass 2: write bytes).
@cfg(FEATURE_OBJECT_WRITE_ELF)
@[derive(Clone, Copy, Debug)]
pub struct ElfWriter {
    /// Byte order of the output ELF file.
    pub endian: Endianness = Endianness.Little,
    /// True for ELF64, false for ELF32.
    pub is_64: bool = true,
    /// Current reserved file length during Pass 1.
    pub reserved_len: usize = 0,
    /// Reserved offset of the program header table.
    pub phdr_offset: u64 = 0,
    /// Number of reserved program headers.
    pub phdr_count: u16 = 0,
    /// Reserved offset of the section header table.
    pub shdr_offset: u64 = 0,
    /// Number of reserved section headers.
    pub shdr_count: u16 = 0,
    /// Section header string table index (`e_shstrndx`).
    pub shstrtab_index: u16 = 0,

    /// Create a new `ElfWriter` for the given endianness and class (32/64-bit).
    pub static fn new(endian: Endianness, is_64: bool): ElfWriter {
        return ElfWriter {
            endian: endian,
            is_64: is_64,
            reserved_len: 0,
            phdr_offset: 0,
            phdr_count: 0,
            shdr_offset: 0,
            shdr_count: 0,
            shstrtab_index: 0,
        };
    }

    /// Return the ELF file header size (64 for ELF64, 52 for ELF32).
    pub fn fileHeaderSize(): usize {
        if (_.is_64) { return 64; }
        return 52;
    }

    /// Return the ELF program header entry size (56 for ELF64, 32 for ELF32).
    pub fn programHeaderSize(): usize {
        if (_.is_64) { return 56; }
        return 32;
    }

    /// Return the ELF section header entry size (64 for ELF64, 40 for ELF32).
    pub fn sectionHeaderSize(): usize {
        if (_.is_64) { return 64; }
        return 40;
    }

    /// Return the ELF symbol table entry size (24 for ELF64, 16 for ELF32).
    pub fn symSize(): usize {
        if (_.is_64) { return 24; }
        return 16;
    }

    /// Return the ELF relocation entry size (`is_rela`: 24/12, `!is_rela`: 16/8).
    pub fn relocSize(is_rela: bool): usize {
        if (_.is_64) {
            return if (is_rela) 24 else 16;
        }
        return if (is_rela) 12 else 8;
    }

    /// Pass 1: reserve `size` bytes aligned to `align_to` and return the starting file offset.
    pub fn reserve(*_, size: usize, align_to: usize): usize {
        const aligned = alignUp(_.reserved_len as u64, align_to as u64) as usize;
        _.reserved_len = aligned + size;
        return aligned;
    }

    /// Pass 1: reserve space for the ELF file header at offset 0.
    pub fn reserveFileHeader(*_) {
        _.reserved_len = _.fileHeaderSize();
    }

    /// Pass 1: reserve space for `count` program headers.
    pub fn reserveProgramHeaders(*_, count: u16): u64 {
        const align_to: usize = if (_.is_64) 8 else 4;
        const off = _.reserve((count as usize) * _.programHeaderSize(), align_to);
        _.phdr_offset = off as u64;
        _.phdr_count = count;
        return _.phdr_offset;
    }

    /// Pass 1: reserve space for `count` section headers.
    pub fn reserveSectionHeaders(*_, count: u16): u64 {
        const align_to: usize = if (_.is_64) 8 else 4;
        const off = _.reserve((count as usize) * _.sectionHeaderSize(), align_to);
        _.shdr_offset = off as u64;
        _.shdr_count = count;
        return _.shdr_offset;
    }

    /// Pass 2: write the ELF32 or ELF64 file header into `out`.
    pub fn writeFileHeader(out: *SliceWriter, hdr: ElfWriteFileHeader): WriteObjError!void {
        out.writeBytes(ELFMAG[0..4])?;
        out.writeU8(if (_.is_64) ELFCLASS64 else ELFCLASS32)?;
        out.writeU8(if (_.endian == Endianness.Big) ELFDATA2MSB else ELFDATA2LSB)?;
        out.writeU8(EV_CURRENT as u8)?;
        out.writeU8(hdr.os_abi)?;
        out.writeU8(hdr.abi_version)?;
        out.writeZeros(7)?;
        out.writeU16(hdr.e_type, _.endian)?;
        out.writeU16(hdr.e_machine, _.endian)?;
        out.writeU32(EV_CURRENT, _.endian)?;
        if (_.is_64) {
            out.writeU64(hdr.e_entry, _.endian)?;
            out.writeU64(_.phdr_offset, _.endian)?;
            out.writeU64(_.shdr_offset, _.endian)?;
        } else {
            out.writeU32(hdr.e_entry as u32, _.endian)?;
            out.writeU32(_.phdr_offset as u32, _.endian)?;
            out.writeU32(_.shdr_offset as u32, _.endian)?;
        }
        out.writeU32(hdr.e_flags, _.endian)?;
        out.writeU16(_.fileHeaderSize() as u16, _.endian)?;
        out.writeU16(if (_.phdr_count > 0) (_.programHeaderSize() as u16) else 0, _.endian)?;
        out.writeU16(_.phdr_count, _.endian)?;
        out.writeU16(if (_.shdr_count > 0) (_.sectionHeaderSize() as u16) else 0, _.endian)?;
        out.writeU16(_.shdr_count, _.endian)?;
        out.writeU16(_.shstrtab_index, _.endian)?;
    }

    /// Pass 2: write one ELF32 or ELF64 program header into `out`.
    pub fn writeProgramHeader(out: *SliceWriter, ph: ElfWriteProgramHeader): WriteObjError!void {
        if (_.is_64) {
            out.writeU32(ph.p_type, _.endian)?;
            out.writeU32(ph.p_flags, _.endian)?;
            out.writeU64(ph.p_offset, _.endian)?;
            out.writeU64(ph.p_vaddr, _.endian)?;
            out.writeU64(ph.p_paddr, _.endian)?;
            out.writeU64(ph.p_filesz, _.endian)?;
            out.writeU64(ph.p_memsz, _.endian)?;
            out.writeU64(ph.p_align, _.endian)?;
        } else {
            out.writeU32(ph.p_type, _.endian)?;
            out.writeU32(ph.p_offset as u32, _.endian)?;
            out.writeU32(ph.p_vaddr as u32, _.endian)?;
            out.writeU32(ph.p_paddr as u32, _.endian)?;
            out.writeU32(ph.p_filesz as u32, _.endian)?;
            out.writeU32(ph.p_memsz as u32, _.endian)?;
            out.writeU32(ph.p_flags, _.endian)?;
            out.writeU32(ph.p_align as u32, _.endian)?;
        }
    }

    /// Pass 2: write one ELF32 or ELF64 section header into `out`.
    pub fn writeSectionHeader(out: *SliceWriter, sh: ElfWriteSectionHeader): WriteObjError!void {
        out.writeU32(sh.name, _.endian)?;
        out.writeU32(sh.sh_type, _.endian)?;
        if (_.is_64) {
            out.writeU64(sh.sh_flags, _.endian)?;
            out.writeU64(sh.sh_addr, _.endian)?;
            out.writeU64(sh.sh_offset, _.endian)?;
            out.writeU64(sh.sh_size, _.endian)?;
            out.writeU32(sh.sh_link, _.endian)?;
            out.writeU32(sh.sh_info, _.endian)?;
            out.writeU64(sh.sh_addralign, _.endian)?;
            out.writeU64(sh.sh_entsize, _.endian)?;
        } else {
            out.writeU32(sh.sh_flags as u32, _.endian)?;
            out.writeU32(sh.sh_addr as u32, _.endian)?;
            out.writeU32(sh.sh_offset as u32, _.endian)?;
            out.writeU32(sh.sh_size as u32, _.endian)?;
            out.writeU32(sh.sh_link, _.endian)?;
            out.writeU32(sh.sh_info, _.endian)?;
            out.writeU32(sh.sh_addralign as u32, _.endian)?;
            out.writeU32(sh.sh_entsize as u32, _.endian)?;
        }
    }

    /// Pass 2: write the null section header (index 0).
    pub fn writeNullSectionHeader(out: *SliceWriter): WriteObjError!void {
        return out.writeZeros(_.sectionHeaderSize());
    }

    /// Pass 2: write one ELF32 or ELF64 symbol entry into `out`.
    pub fn writeSym(out: *SliceWriter, sym: ElfWriteSym): WriteObjError!void {
        if (_.is_64) {
            out.writeU32(sym.name, _.endian)?;
            out.writeU8(sym.st_info)?;
            out.writeU8(sym.st_other)?;
            out.writeU16(sym.st_shndx, _.endian)?;
            out.writeU64(sym.st_value, _.endian)?;
            out.writeU64(sym.st_size, _.endian)?;
        } else {
            out.writeU32(sym.name, _.endian)?;
            out.writeU32(sym.st_value as u32, _.endian)?;
            out.writeU32(sym.st_size as u32, _.endian)?;
            out.writeU8(sym.st_info)?;
            out.writeU8(sym.st_other)?;
            out.writeU16(sym.st_shndx, _.endian)?;
        }
    }

    /// Pass 2: write one ELF32 or ELF64 relocation entry (`Rel` or `Rela`) into `out`.
    pub fn writeRelocation(out: *SliceWriter, is_rela: bool, rel: ElfWriteRel): WriteObjError!void {
        if (_.is_64) {
            const info: u64 = ((rel.r_sym as u64) << 32) | (rel.r_type as u64);
            out.writeU64(rel.r_offset, _.endian)?;
            out.writeU64(info, _.endian)?;
            if (is_rela) {
                out.writeU64(rel.r_addend as u64, _.endian)?;
            }
        } else {
            const info: u32 = (rel.r_sym << 8) | (rel.r_type & 0xFF);
            out.writeU32(rel.r_offset as u32, _.endian)?;
            out.writeU32(info, _.endian)?;
            if (is_rela) {
                out.writeU32((rel.r_addend as i32) as u32, _.endian)?;
            }
        }
    }
}
