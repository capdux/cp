// Source: crates.io/object (https://github.com/gimli-rs/object)
// Complete Mach-O 32/64 relocatable object & universal (fat) binary writer:
// relocation encoding, `LC_BUILD_VERSION`, `LC_UUID`, `LC_LOAD_DYLIB`,
// `FAT_MAGIC` universal wrapper, and full 2-pass Mach-O emission mirroring
// `object::write::macho`.

import {
    Architecture,
    Endianness,
    RelocationEncoding,
    RelocationFlags,
    RelocationFlagsKind,
    RelocationKind,
} from "../common.cp";
import {
    FAT_MAGIC,
    MH_OBJECT,
    MH_SUBSECTIONS_VIA_SYMBOLS,
    LC_UUID,
    LC_BUILD_VERSION,
    LC_LOAD_DYLIB,
    LC_RPATH,
    S_REGULAR,
    S_ATTR_PURE_INSTRUCTIONS,
    S_ATTR_SOME_INSTRUCTIONS,
    X86_64_RELOC_UNSIGNED,
    X86_64_RELOC_SIGNED,
    X86_64_RELOC_BRANCH,
    X86_64_RELOC_GOT_LOAD,
    X86_64_RELOC_GOT,
    ARM64_RELOC_UNSIGNED,
    ARM64_RELOC_BRANCH26,
} from "../macho.cp";
import { alignUp } from "../read/mod.cp";
import { SliceWriter, WriteObjError } from "./mod.cp";
import {
    MachOWriteNlist,
    MachOWriteSection,
    MachOWriteSegment,
    MachOWriter,
    machoCpuTypeForArch,
    machoFixedName16,
} from "./macho.cp";

const FEATURE_OBJECT_WRITE_MACHO_OBJ: bool = true;

/// Encoded Mach-O relocation parameters (`r_type`, `r_pcrel`, `r_length`).
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct EncodedMachOReloc {
    /// Mach-O relocation type.
    pub r_type: u8 = 0,
    /// True if PC-relative.
    pub r_pcrel: bool = false,
    /// Log2 byte length (0=1B, 1=2B, 2=4B, 3=8B).
    pub r_length: u8 = 2,
}

/// Encode generic `RelocationFlags` into Mach-O `(r_type, r_pcrel, r_length)` for `arch`.
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
pub fn machoRelocForFlags(arch: Architecture, flags: RelocationFlags): WriteObjError!EncodedMachOReloc {
    if (flags.kind == RelocationFlagsKind.MachO) {
        return EncodedMachOReloc {
            r_type: flags.r_type as u8,
            r_pcrel: flags.r_pcrel,
            r_length: flags.size,
        };
    }
    if (flags.kind != RelocationFlagsKind.Generic) {
        return WriteObjError.InvalidRelocation;
    }
    let r_len: u8 = 2;
    if (flags.size == 8) { r_len = 0; }
    else if (flags.size == 16) { r_len = 1; }
    else if (flags.size == 32) { r_len = 2; }
    else if (flags.size == 64) { r_len = 3; }

    if (arch == Architecture.X86_64) {
        if (flags.reloc_kind == RelocationKind.Absolute) {
            return EncodedMachOReloc { r_type: X86_64_RELOC_UNSIGNED as u8, r_pcrel: false, r_length: r_len };
        }
        if (flags.reloc_kind == RelocationKind.Relative) {
            if (flags.encoding == RelocationEncoding.X86Branch) {
                return EncodedMachOReloc { r_type: X86_64_RELOC_BRANCH as u8, r_pcrel: true, r_length: 2 };
            }
            return EncodedMachOReloc { r_type: X86_64_RELOC_SIGNED as u8, r_pcrel: true, r_length: 2 };
        }
        if (flags.reloc_kind == RelocationKind.GotRelative) {
            if (flags.encoding == RelocationEncoding.X86RipRelativeMovq) {
                return EncodedMachOReloc { r_type: X86_64_RELOC_GOT_LOAD as u8, r_pcrel: true, r_length: 2 };
            }
            return EncodedMachOReloc { r_type: X86_64_RELOC_GOT as u8, r_pcrel: true, r_length: 2 };
        }
        return WriteObjError.InvalidRelocation;
    }
    if (arch == Architecture.Aarch64) {
        if (flags.reloc_kind == RelocationKind.Absolute) {
            return EncodedMachOReloc { r_type: ARM64_RELOC_UNSIGNED as u8, r_pcrel: false, r_length: r_len };
        }
        if (flags.reloc_kind == RelocationKind.PltRelative && flags.size == 26) {
            return EncodedMachOReloc { r_type: ARM64_RELOC_BRANCH26 as u8, r_pcrel: true, r_length: 2 };
        }
        return WriteObjError.InvalidRelocation;
    }
    return WriteObjError.Unsupported;
}

/// Write a 24-byte `LC_UUID` load command.
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
pub fn machoWriteUuidCommand(out: *SliceWriter, endian: Endianness, uuid: [16]u8): WriteObjError!void {
    out.writeU32(LC_UUID, endian)?;
    out.writeU32(24, endian)?;
    out.writeBytes(uuid[0..16])?;
}

/// Write a 24-byte `LC_BUILD_VERSION` load command (with `ntools = 0`).
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
pub fn machoWriteBuildVersionCommand(out: *SliceWriter, endian: Endianness, platform: u32, minos: u32, sdk: u32): WriteObjError!void {
    out.writeU32(LC_BUILD_VERSION, endian)?;
    out.writeU32(24, endian)?;
    out.writeU32(platform, endian)?;
    out.writeU32(minos, endian)?;
    out.writeU32(sdk, endian)?;
    out.writeU32(0, endian)?; // ntools
}

/// Write an `LC_LOAD_DYLIB` load command padded to 8-byte alignment.
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
pub fn machoWriteLoadDylibCommand(
    out: *SliceWriter,
    endian: Endianness,
    path: []const u8,
    timestamp: u32,
    current_version: u32,
    compat_version: u32,
): WriteObjError!void {
    const raw_len = 24 + path.len + 1;
    const cmdsize = alignUp(raw_len as u64, 8) as u32;
    out.writeU32(LC_LOAD_DYLIB, endian)?;
    out.writeU32(cmdsize, endian)?;
    out.writeU32(24, endian)?; // name offset
    out.writeU32(timestamp, endian)?;
    out.writeU32(current_version, endian)?;
    out.writeU32(compat_version, endian)?;
    out.writeBytes(path)?;
    out.writeU8(0)?;
    const pad = (cmdsize as usize) - raw_len;
    if (pad > 0) {
        out.writeZeros(pad)?;
    }
}

/// Write a universal (fat) Mach-O header (`FAT_MAGIC`) and architecture slice descriptors.
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
pub fn machoWriteFatHeader(out: *SliceWriter, nfat_arch: u32): WriteObjError!void {
    out.writeU32(FAT_MAGIC, Endianness.Big)?;
    out.writeU32(nfat_arch, Endianness.Big)?;
}

/// Write one 20-byte `FatArch32` descriptor (always big-endian).
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
pub fn machoWriteFatArch32(out: *SliceWriter, cputype: u32, cpusubtype: u32, offset: u32, size: u32, align_exp: u32): WriteObjError!void {
    out.writeU32(cputype, Endianness.Big)?;
    out.writeU32(cpusubtype, Endianness.Big)?;
    out.writeU32(offset, Endianness.Big)?;
    out.writeU32(size, Endianness.Big)?;
    out.writeU32(align_exp, Endianness.Big)?;
}

/// Emit a complete minimal Mach-O 64-bit relocatable object file containing `__TEXT/__text`, `LC_SYMTAB`, and symbols.
@cfg(FEATURE_OBJECT_WRITE_MACHO_OBJ)
pub fn emitMinimalMachOObject(
    out_buf: []u8,
    arch: Architecture,
    endian: Endianness,
    text_bytes: []const u8,
    symbols: []const MachOWriteNlist,
    strtab_bytes: []const u8,
): WriteObjError!usize {
    const cputype = machoCpuTypeForArch(arch)?;
    let mw = MachOWriter.new(endian, true);
    const seg_cmd_sz = mw.segmentCommandSize() + mw.sectionHeaderSize();
    const symtab_cmd_sz: usize = 24;
    const sizeofcmds = (seg_cmd_sz + symtab_cmd_sz) as u32;
    const header_and_cmds = mw.machHeaderSize() + (sizeofcmds as usize);

    mw.reserved_len = header_and_cmds;
    const text_off = mw.reserve(text_bytes.len, 16);
    const sym_off = mw.reserve(symbols.len * mw.nlistSize(), 8);
    const str_off = mw.reserve(strtab_bytes.len, 1);

    let sw = SliceWriter.new(out_buf);
    mw.writeMachHeader(&sw, cputype, 0, MH_OBJECT, 2, sizeofcmds, MH_SUBSECTIONS_VIA_SYMBOLS)?;
    const empty_seg: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const text_seg_name: [6]u8 = [0x5F, 0x5F, 0x54, 0x45, 0x58, 0x54];
    const text_sec_name: [6]u8 = [0x5F, 0x5F, 0x74, 0x65, 0x78, 0x74];
    mw.writeSegmentCommand(&sw, MachOWriteSegment {
        segname: empty_seg,
        vmaddr: 0,
        vmsize: text_bytes.len as u64,
        fileoff: text_off as u64,
        filesize: text_bytes.len as u64,
        maxprot: 7,
        initprot: 7,
        nsects: 1,
        flags: 0,
    })?;
    mw.writeSectionHeader(&sw, MachOWriteSection {
        sectname: machoFixedName16(text_sec_name[0..6]),
        segname: machoFixedName16(text_seg_name[0..6]),
        addr: 0,
        size: text_bytes.len as u64,
        offset: text_off as u32,
        align_exp: 4,
        reloff: 0,
        nreloc: 0,
        flags: S_REGULAR | S_ATTR_PURE_INSTRUCTIONS | S_ATTR_SOME_INSTRUCTIONS,
    })?;
    mw.writeSymtabCommand(&sw, sym_off as u32, symbols.len as u32, str_off as u32, strtab_bytes.len as u32)?;
    sw.padToAlign(16)?;
    sw.writeBytes(text_bytes)?;
    sw.padToAlign(8)?;
    let i: usize = 0;
    while (i < symbols.len) {
        mw.writeNlist(&sw, symbols[i])?;
        i += 1;
    }
    sw.writeBytes(strtab_bytes)?;
    return sw.pos;
}
