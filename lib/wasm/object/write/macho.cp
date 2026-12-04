// Source: crates.io/object (https://github.com/gimli-rs/object)
// Mach-O 32/64-bit binary object writer and `MachOWriterTrait` mirroring
// `object::write::macho`.

import { Architecture, Endianness, SectionKindTag } from "../common.cp";
import {
    MH_MAGIC,
    MH_MAGIC_64,
    MH_OBJECT,
    MH_SUBSECTIONS_VIA_SYMBOLS,
    CPU_TYPE_X86,
    CPU_TYPE_X86_64,
    CPU_TYPE_ARM,
    CPU_TYPE_ARM64,
    CPU_TYPE_ARM64_32,
    CPU_TYPE_POWERPC,
    CPU_TYPE_POWERPC64,
    LC_SEGMENT,
    LC_SEGMENT_64,
    LC_SYMTAB,
    LC_DYSYMTAB,
    LC_BUILD_VERSION,
    S_REGULAR,
    S_ZEROFILL,
    S_CSTRING_LITERALS,
    S_THREAD_LOCAL_REGULAR,
    S_THREAD_LOCAL_ZEROFILL,
    S_THREAD_LOCAL_VARIABLES,
    S_ATTR_PURE_INSTRUCTIONS,
    S_ATTR_SOME_INSTRUCTIONS,
    S_ATTR_DEBUG,
    VM_PROT_READ,
    VM_PROT_WRITE,
    VM_PROT_EXECUTE,
} from "../macho.cp";
import { alignUp } from "../read/mod.cp";
import { SliceWriter, WriteObjError, WriteSectionSpec } from "./mod.cp";

const FEATURE_OBJECT_WRITE_MACHO: bool = true;

// ============================================================================
// `MachOWriterTrait` (Migrated from `src/write/macho.rs::trait MachO`)
// ============================================================================

/// Internal Mach-O 32/64 serialization trait mirroring `object::write::macho::MachO`.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
pub trait MachOWriterTrait {
    /// Return true for 64-bit Mach-O, false for 32-bit.
    fn is64(): bool;
    /// Return the byte size of the Mach-O header (28 or 32).
    fn machHeaderSize(): usize;
    /// Return the byte size of a segment load command (56 or 72).
    fn segmentCommandSize(): usize;
    /// Return the byte size of a section header (68 or 80).
    fn sectionHeaderSize(): usize;
    /// Return the byte size of an `Nlist` symbol entry (12 or 16).
    fn nlistSize(): usize;
}

/// Map an `Architecture` to its Mach-O `CPU_TYPE_*` constant.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
pub fn machoCpuTypeForArch(arch: Architecture): WriteObjError!u32 {
    match (arch) {
        Architecture.I386 => { return CPU_TYPE_X86; }
        Architecture.X86_64 => { return CPU_TYPE_X86_64; }
        Architecture.Arm => { return CPU_TYPE_ARM; }
        Architecture.Aarch64 => { return CPU_TYPE_ARM64; }
        Architecture.Aarch64Ilp32 => { return CPU_TYPE_ARM64_32; }
        Architecture.PowerPc => { return CPU_TYPE_POWERPC; }
        Architecture.PowerPc64 => { return CPU_TYPE_POWERPC64; }
        _ => { return WriteObjError.Unsupported; }
    }
}

/// Derive Mach-O section flags (`S_*`) from a `WriteSectionSpec`.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
pub fn machoSectionFlags(spec: WriteSectionSpec): u32 {
    match (spec.kind.tag) {
        SectionKindTag.Text => { return S_REGULAR | S_ATTR_PURE_INSTRUCTIONS | S_ATTR_SOME_INSTRUCTIONS; }
        SectionKindTag.ReadOnlyString => { return S_CSTRING_LITERALS; }
        SectionKindTag.UninitializedData => { return S_ZEROFILL; }
        SectionKindTag.Tls => { return S_THREAD_LOCAL_REGULAR; }
        SectionKindTag.UninitializedTls => { return S_THREAD_LOCAL_ZEROFILL; }
        SectionKindTag.TlsVariables => { return S_THREAD_LOCAL_VARIABLES; }
        SectionKindTag.Debug => { return S_REGULAR | S_ATTR_DEBUG; }
        _ => { return S_REGULAR; }
    }
}

/// Copy up to 16 bytes from `src` into a NUL-padded `[16]u8` Mach-O name array.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
pub fn machoFixedName16(src: []const u8): [16]u8 {
    let out: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const n = if (src.len < 16) src.len else 16;
    let i: usize = 0;
    while (i < n) {
        out[i] = src[i];
        i += 1;
    }
    return out;
}

/// Parameters for writing a Mach-O segment load command.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOWriteSegment {
    /// 16-byte NUL-padded segment name.
    pub segname: [16]u8,
    /// Virtual memory address.
    pub vmaddr: u64 = 0,
    /// Virtual memory size.
    pub vmsize: u64 = 0,
    /// File offset.
    pub fileoff: u64 = 0,
    /// File size.
    pub filesize: u64 = 0,
    /// Maximum VM protection.
    pub maxprot: u32 = VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE,
    /// Initial VM protection.
    pub initprot: u32 = VM_PROT_READ | VM_PROT_WRITE | VM_PROT_EXECUTE,
    /// Number of sections in this segment.
    pub nsects: u32 = 0,
    /// Segment flags.
    pub flags: u32 = 0,
}

/// Parameters for writing a Mach-O section header.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOWriteSection {
    /// 16-byte NUL-padded section name.
    pub sectname: [16]u8,
    /// 16-byte NUL-padded segment name.
    pub segname: [16]u8,
    /// Virtual address.
    pub addr: u64 = 0,
    /// Size in bytes.
    pub size: u64 = 0,
    /// File offset.
    pub offset: u32 = 0,
    /// Alignment exponent (`2^align_exp`).
    pub align_exp: u32 = 0,
    /// Relocation file offset.
    pub reloff: u32 = 0,
    /// Relocation count.
    pub nreloc: u32 = 0,
    /// Section flags (`S_*`).
    pub flags: u32 = S_REGULAR,
}

/// Parameters for writing a Mach-O `Nlist32`/`Nlist64` symbol entry.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct MachOWriteNlist {
    /// String table byte offset (`n_strx`).
    pub n_strx: u32 = 0,
    /// Symbol type byte (`n_type`).
    pub n_type: u8 = 0,
    /// 1-based section index (`n_sect`).
    pub n_sect: u8 = 0,
    /// Description flags (`n_desc`).
    pub n_desc: u16 = 0,
    /// Symbol value / virtual address (`n_value`).
    pub n_value: u64 = 0,
}

/// Two-pass Mach-O 32/64 binary writer implementing `MachOWriterTrait`.
@cfg(FEATURE_OBJECT_WRITE_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct MachOWriter {
    /// Byte order of the Mach-O output.
    pub endian: Endianness = Endianness.Little,
    /// True for 64-bit Mach-O, false for 32-bit.
    pub is_64: bool = true,
    /// Current reserved byte length.
    pub reserved_len: usize = 0,

    /// Create a new `MachOWriter`.
    pub static fn new(endian: Endianness, is_64: bool): MachOWriter {
        return MachOWriter { endian: endian, is_64: is_64, reserved_len: 0 };
    }

    /// Pass 1: reserve `size` bytes aligned to `align_to` and return the file offset.
    pub fn reserve(*_, size: usize, align_to: usize): usize {
        const aligned = alignUp(_.reserved_len as u64, align_to as u64) as usize;
        _.reserved_len = aligned + size;
        return aligned;
    }

    /// Pass 2: write the Mach-O 32/64 file header.
    pub fn writeMachHeader(out: *SliceWriter, cputype: u32, cpusubtype: u32, filetype: u32, ncmds: u32, sizeofcmds: u32, flags: u32): WriteObjError!void {
        out.writeU32(if (_.is_64) MH_MAGIC_64 else MH_MAGIC, _.endian)?;
        out.writeU32(cputype, _.endian)?;
        out.writeU32(cpusubtype, _.endian)?;
        out.writeU32(filetype, _.endian)?;
        out.writeU32(ncmds, _.endian)?;
        out.writeU32(sizeofcmds, _.endian)?;
        out.writeU32(flags, _.endian)?;
        if (_.is_64) {
            out.writeU32(0, _.endian)?; // reserved
        }
    }

    /// Pass 2: write a `LC_SEGMENT` or `LC_SEGMENT_64` load command header (without sections).
    pub fn writeSegmentCommand(out: *SliceWriter, seg: MachOWriteSegment): WriteObjError!void {
        const cmd = if (_.is_64) LC_SEGMENT_64 else LC_SEGMENT;
        const cmdsize = (_.segmentCommandSize() + (seg.nsects as usize) * _.sectionHeaderSize()) as u32;
        out.writeU32(cmd, _.endian)?;
        out.writeU32(cmdsize, _.endian)?;
        out.writeBytes(seg.segname[0..16])?;
        if (_.is_64) {
            out.writeU64(seg.vmaddr, _.endian)?;
            out.writeU64(seg.vmsize, _.endian)?;
            out.writeU64(seg.fileoff, _.endian)?;
            out.writeU64(seg.filesize, _.endian)?;
        } else {
            out.writeU32(seg.vmaddr as u32, _.endian)?;
            out.writeU32(seg.vmsize as u32, _.endian)?;
            out.writeU32(seg.fileoff as u32, _.endian)?;
            out.writeU32(seg.filesize as u32, _.endian)?;
        }
        out.writeU32(seg.maxprot, _.endian)?;
        out.writeU32(seg.initprot, _.endian)?;
        out.writeU32(seg.nsects, _.endian)?;
        out.writeU32(seg.flags, _.endian)?;
    }

    /// Pass 2: write one 68-byte (`Section32`) or 80-byte (`Section64`) section header.
    pub fn writeSectionHeader(out: *SliceWriter, sec: MachOWriteSection): WriteObjError!void {
        out.writeBytes(sec.sectname[0..16])?;
        out.writeBytes(sec.segname[0..16])?;
        if (_.is_64) {
            out.writeU64(sec.addr, _.endian)?;
            out.writeU64(sec.size, _.endian)?;
        } else {
            out.writeU32(sec.addr as u32, _.endian)?;
            out.writeU32(sec.size as u32, _.endian)?;
        }
        out.writeU32(sec.offset, _.endian)?;
        out.writeU32(sec.align_exp, _.endian)?;
        out.writeU32(sec.reloff, _.endian)?;
        out.writeU32(sec.nreloc, _.endian)?;
        out.writeU32(sec.flags, _.endian)?;
        out.writeU32(0, _.endian)?; // reserved1
        out.writeU32(0, _.endian)?; // reserved2
        if (_.is_64) {
            out.writeU32(0, _.endian)?; // reserved3
        }
    }

    /// Pass 2: write a 24-byte `LC_SYMTAB` load command.
    pub fn writeSymtabCommand(out: *SliceWriter, symoff: u32, nsyms: u32, stroff: u32, strsize: u32): WriteObjError!void {
        out.writeU32(LC_SYMTAB, _.endian)?;
        out.writeU32(24, _.endian)?;
        out.writeU32(symoff, _.endian)?;
        out.writeU32(nsyms, _.endian)?;
        out.writeU32(stroff, _.endian)?;
        out.writeU32(strsize, _.endian)?;
    }

    /// Pass 2: write an 80-byte `LC_DYSYMTAB` load command.
    pub fn writeDysymtabCommand(out: *SliceWriter, ilocalsym: u32, nlocalsym: u32, iextdefsym: u32, nextdefsym: u32, iundefsym: u32, nundefsym: u32): WriteObjError!void {
        out.writeU32(LC_DYSYMTAB, _.endian)?;
        out.writeU32(80, _.endian)?;
        out.writeU32(ilocalsym, _.endian)?;
        out.writeU32(nlocalsym, _.endian)?;
        out.writeU32(iextdefsym, _.endian)?;
        out.writeU32(nextdefsym, _.endian)?;
        out.writeU32(iundefsym, _.endian)?;
        out.writeU32(nundefsym, _.endian)?;
        out.writeZeros(48)?;
    }

    /// Pass 2: write one `Nlist32` (12 bytes) or `Nlist64` (16 bytes) symbol entry.
    pub fn writeNlist(out: *SliceWriter, sym: MachOWriteNlist): WriteObjError!void {
        out.writeU32(sym.n_strx, _.endian)?;
        out.writeU8(sym.n_type)?;
        out.writeU8(sym.n_sect)?;
        out.writeU16(sym.n_desc, _.endian)?;
        if (_.is_64) {
            out.writeU64(sym.n_value, _.endian)?;
        } else {
            out.writeU32(sym.n_value as u32, _.endian)?;
        }
    }

    /// Pass 2: write one 8-byte Mach-O relocation entry.
    pub fn writeRelocation(out: *SliceWriter, r_address: u32, r_symnum: u32, r_pcrel: bool, r_length: u8, r_extern: bool, r_type: u8): WriteObjError!void {
        let info: u32 = r_symnum & 0x00FFFFFF;
        if (r_pcrel) { info |= (1 << 24); }
        info |= ((r_length & 3) as u32) << 25;
        if (r_extern) { info |= (1 << 27); }
        info |= ((r_type & 0x0F) as u32) << 28;
        out.writeU32(r_address, _.endian)?;
        out.writeU32(info, _.endian)?;
    }
}

impl MachOWriterTrait for MachOWriter {
    fn is64(): bool { return _.is_64; }
    fn machHeaderSize(): usize { return if (_.is_64) 32 else 28; }
    fn segmentCommandSize(): usize { return if (_.is_64) 72 else 56; }
    fn sectionHeaderSize(): usize { return if (_.is_64) 80 else 68; }
    fn nlistSize(): usize { return if (_.is_64) 16 else 12; }
}
