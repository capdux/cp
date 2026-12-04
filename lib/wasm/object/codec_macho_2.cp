// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for MACHO format structures (part 2).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { DyldCacheHeader, DyldCacheMappingInfo, DyldCacheMappingAndSlideInfo, DyldCacheImageInfo, DyldCacheSlideInfo2, DyldCacheSlideInfo3, DyldCacheSlidePointer3, DyldCacheSlideInfo5, DyldCacheSlidePointer5, DyldSubCacheEntryV1, DyldSubCacheEntryV2, FatHeader, FatArch32, FatArch64, MachHeader32, MachHeader64, MachOLoadCommand, MachOLcStr, MachOSegmentCommand32, MachOSegmentCommand64, MachOSection32, MachOSection64, MachOFvmlib, MachOFvmlibCommand, MachODylib, MachODylibCommand, MachOSubFrameworkCommand, MachOSubClientCommand, MachOSubUmbrellaCommand, MachOSubLibraryCommand, MachOPreboundDylibCommand, MachODylinkerCommand, MachOThreadCommand, MachORoutinesCommand32, MachORoutinesCommand64, MachOSymtabCommand, MachODysymtabCommand, MachODylibTableOfContents, MachODylibModule32, MachODylibModule64, MachODylibReference, MachOTwolevelHintsCommand, MachOTwolevelHint, MachOPrebindCksumCommand, MachOUuidCommand, MachORpathCommand, MachOLinkeditDataCommand, MachOFilesetEntryCommand, MachOEncryptionInfoCommand32, MachOEncryptionInfoCommand64, MachOVersionMinCommand, MachOBuildVersionCommand, MachOBuildToolVersion, DyldInfoCommand, MachOLinkerOptionCommand, MachOSymsegCommand, MachOIdentCommand, MachOFvmfileCommand, MachOEntryPointCommand, MachOSourceVersionCommand, MachODataInCodeEntry, MachONoteCommand, MachONlist32, MachONlist64, MachORelocation, MachORelocationInfo, MachOScatteredRelocationInfo } from "./macho_struct_1.cp";
import { decodeMachOLcStr, encodeMachOLcStr } from "./codec_macho_1.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `MachOSection64` (`80` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSection64(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSection64 {
    if (off + 80 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_sectname: [16]u8 = [0; 16];
    let f_sectname_i: usize = 0;
    while (f_sectname_i < 16) {
        f_sectname[f_sectname_i] = data[pos + f_sectname_i];
        f_sectname_i += 1;
    }
    pos += 16;
    let f_segname: [16]u8 = [0; 16];
    let f_segname_i: usize = 0;
    while (f_segname_i < 16) {
        f_segname[f_segname_i] = data[pos + f_segname_i];
        f_segname_i += 1;
    }
    pos += 16;
    const f_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_addr: U64 = U64 { bytes: f_addr_b };
    pos += 8;
    const f_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size: U64 = U64 { bytes: f_size_b };
    pos += 8;
    const f_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_offset: U32 = U32 { bytes: f_offset_b };
    pos += 4;
    const f_align__b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_align_: U32 = U32 { bytes: f_align__b };
    pos += 4;
    const f_reloff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reloff: U32 = U32 { bytes: f_reloff_b };
    pos += 4;
    const f_nreloc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nreloc: U32 = U32 { bytes: f_nreloc_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    const f_reserved1_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved1: U32 = U32 { bytes: f_reserved1_b };
    pos += 4;
    const f_reserved2_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved2: U32 = U32 { bytes: f_reserved2_b };
    pos += 4;
    const f_reserved3_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved3: U32 = U32 { bytes: f_reserved3_b };
    pos += 4;
    return MachOSection64 {
        sectname: f_sectname,
        segname: f_segname,
        addr: f_addr,
        size: f_size,
        offset: f_offset,
        align_: f_align_,
        reloff: f_reloff,
        nreloc: f_nreloc,
        flags: f_flags,
        reserved1: f_reserved1,
        reserved2: f_reserved2,
        reserved3: f_reserved3,
    };
}

/// Encode a `MachOSection64` (`80` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSection64(out: *SliceWriter, v: MachOSection64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sectname[0..16])?;
    out.writeBytes(v.segname[0..16])?;
    out.writeBytes(v.addr.bytes[0..8])?;
    out.writeBytes(v.size.bytes[0..8])?;
    out.writeBytes(v.offset.bytes[0..4])?;
    out.writeBytes(v.align_.bytes[0..4])?;
    out.writeBytes(v.reloff.bytes[0..4])?;
    out.writeBytes(v.nreloc.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.reserved1.bytes[0..4])?;
    out.writeBytes(v.reserved2.bytes[0..4])?;
    out.writeBytes(v.reserved3.bytes[0..4])?;
}

/// Decode a `MachOFvmlib` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOFvmlib(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOFvmlib {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_name: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    const f_minor_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_minor_version: U32 = U32 { bytes: f_minor_version_b };
    pos += 4;
    const f_header_addr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_header_addr: U32 = U32 { bytes: f_header_addr_b };
    pos += 4;
    return MachOFvmlib {
        name: f_name,
        minor_version: f_minor_version,
        header_addr: f_header_addr,
    };
}

/// Encode a `MachOFvmlib` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOFvmlib(out: *SliceWriter, v: MachOFvmlib, endian: Endianness): WriteObjError!void {
    const _e = endian;
    encodeMachOLcStr(out, v.name, endian)?;
    out.writeBytes(v.minor_version.bytes[0..4])?;
    out.writeBytes(v.header_addr.bytes[0..4])?;
}

/// Decode a `MachOFvmlibCommand` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOFvmlibCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOFvmlibCommand {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_fvmlib: MachOFvmlib = decodeMachOFvmlib(data, pos, endian)?;
    pos += 12;
    return MachOFvmlibCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        fvmlib: f_fvmlib,
    };
}

/// Encode a `MachOFvmlibCommand` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOFvmlibCommand(out: *SliceWriter, v: MachOFvmlibCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOFvmlib(out, v.fvmlib, endian)?;
}

/// Decode a `MachODylib` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODylib(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODylib {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_name: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    const f_timestamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_timestamp: U32 = U32 { bytes: f_timestamp_b };
    pos += 4;
    const f_current_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_current_version: U32 = U32 { bytes: f_current_version_b };
    pos += 4;
    const f_compatibility_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_compatibility_version: U32 = U32 { bytes: f_compatibility_version_b };
    pos += 4;
    return MachODylib {
        name: f_name,
        timestamp: f_timestamp,
        current_version: f_current_version,
        compatibility_version: f_compatibility_version,
    };
}

/// Encode a `MachODylib` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODylib(out: *SliceWriter, v: MachODylib, endian: Endianness): WriteObjError!void {
    const _e = endian;
    encodeMachOLcStr(out, v.name, endian)?;
    out.writeBytes(v.timestamp.bytes[0..4])?;
    out.writeBytes(v.current_version.bytes[0..4])?;
    out.writeBytes(v.compatibility_version.bytes[0..4])?;
}

/// Decode a `MachODylibCommand` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODylibCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODylibCommand {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_dylib: MachODylib = decodeMachODylib(data, pos, endian)?;
    pos += 16;
    return MachODylibCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        dylib: f_dylib,
    };
}

/// Encode a `MachODylibCommand` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODylibCommand(out: *SliceWriter, v: MachODylibCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachODylib(out, v.dylib, endian)?;
}

/// Decode a `MachOSubFrameworkCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSubFrameworkCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSubFrameworkCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_umbrella: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    return MachOSubFrameworkCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        umbrella: f_umbrella,
    };
}

/// Encode a `MachOSubFrameworkCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSubFrameworkCommand(out: *SliceWriter, v: MachOSubFrameworkCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.umbrella, endian)?;
}

/// Decode a `MachOSubClientCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSubClientCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSubClientCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_client: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    return MachOSubClientCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        client: f_client,
    };
}

/// Encode a `MachOSubClientCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSubClientCommand(out: *SliceWriter, v: MachOSubClientCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.client, endian)?;
}

/// Decode a `MachOSubUmbrellaCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSubUmbrellaCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSubUmbrellaCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_sub_umbrella: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    return MachOSubUmbrellaCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        sub_umbrella: f_sub_umbrella,
    };
}

/// Encode a `MachOSubUmbrellaCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSubUmbrellaCommand(out: *SliceWriter, v: MachOSubUmbrellaCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.sub_umbrella, endian)?;
}

/// Decode a `MachOSubLibraryCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSubLibraryCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSubLibraryCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_sub_library: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    return MachOSubLibraryCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        sub_library: f_sub_library,
    };
}

/// Encode a `MachOSubLibraryCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSubLibraryCommand(out: *SliceWriter, v: MachOSubLibraryCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.sub_library, endian)?;
}

/// Decode a `MachOPreboundDylibCommand` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOPreboundDylibCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOPreboundDylibCommand {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_name: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    const f_nmodules_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nmodules: U32 = U32 { bytes: f_nmodules_b };
    pos += 4;
    const f_linked_modules: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    return MachOPreboundDylibCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        name: f_name,
        nmodules: f_nmodules,
        linked_modules: f_linked_modules,
    };
}

/// Encode a `MachOPreboundDylibCommand` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOPreboundDylibCommand(out: *SliceWriter, v: MachOPreboundDylibCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.name, endian)?;
    out.writeBytes(v.nmodules.bytes[0..4])?;
    encodeMachOLcStr(out, v.linked_modules, endian)?;
}

/// Decode a `MachODylinkerCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODylinkerCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODylinkerCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_name: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    return MachODylinkerCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        name: f_name,
    };
}

/// Encode a `MachODylinkerCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODylinkerCommand(out: *SliceWriter, v: MachODylinkerCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.name, endian)?;
}

/// Decode a `MachOThreadCommand` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOThreadCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOThreadCommand {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    return MachOThreadCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
    };
}

/// Encode a `MachOThreadCommand` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOThreadCommand(out: *SliceWriter, v: MachOThreadCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
}

/// Decode a `MachORoutinesCommand32` (`36` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachORoutinesCommand32(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachORoutinesCommand32 {
    if (off + 36 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_init_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_init_address: U32 = U32 { bytes: f_init_address_b };
    pos += 4;
    const f_init_module_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_init_module: U32 = U32 { bytes: f_init_module_b };
    pos += 4;
    const f_reserved1_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved1: U32 = U32 { bytes: f_reserved1_b };
    pos += 4;
    const f_reserved2_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved2: U32 = U32 { bytes: f_reserved2_b };
    pos += 4;
    const f_reserved3_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved3: U32 = U32 { bytes: f_reserved3_b };
    pos += 4;
    const f_reserved4_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved4: U32 = U32 { bytes: f_reserved4_b };
    pos += 4;
    const f_reserved5_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved5: U32 = U32 { bytes: f_reserved5_b };
    pos += 4;
    const f_reserved6_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved6: U32 = U32 { bytes: f_reserved6_b };
    pos += 4;
    return MachORoutinesCommand32 {
        cmdsize: f_cmdsize,
        init_address: f_init_address,
        init_module: f_init_module,
        reserved1: f_reserved1,
        reserved2: f_reserved2,
        reserved3: f_reserved3,
        reserved4: f_reserved4,
        reserved5: f_reserved5,
        reserved6: f_reserved6,
    };
}

/// Encode a `MachORoutinesCommand32` (`36` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachORoutinesCommand32(out: *SliceWriter, v: MachORoutinesCommand32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.init_address.bytes[0..4])?;
    out.writeBytes(v.init_module.bytes[0..4])?;
    out.writeBytes(v.reserved1.bytes[0..4])?;
    out.writeBytes(v.reserved2.bytes[0..4])?;
    out.writeBytes(v.reserved3.bytes[0..4])?;
    out.writeBytes(v.reserved4.bytes[0..4])?;
    out.writeBytes(v.reserved5.bytes[0..4])?;
    out.writeBytes(v.reserved6.bytes[0..4])?;
}

/// Decode a `MachORoutinesCommand64` (`68` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachORoutinesCommand64(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachORoutinesCommand64 {
    if (off + 68 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_init_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_init_address: U64 = U64 { bytes: f_init_address_b };
    pos += 8;
    const f_init_module_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_init_module: U64 = U64 { bytes: f_init_module_b };
    pos += 8;
    const f_reserved1_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_reserved1: U64 = U64 { bytes: f_reserved1_b };
    pos += 8;
    const f_reserved2_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_reserved2: U64 = U64 { bytes: f_reserved2_b };
    pos += 8;
    const f_reserved3_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_reserved3: U64 = U64 { bytes: f_reserved3_b };
    pos += 8;
    const f_reserved4_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_reserved4: U64 = U64 { bytes: f_reserved4_b };
    pos += 8;
    const f_reserved5_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_reserved5: U64 = U64 { bytes: f_reserved5_b };
    pos += 8;
    const f_reserved6_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_reserved6: U64 = U64 { bytes: f_reserved6_b };
    pos += 8;
    return MachORoutinesCommand64 {
        cmdsize: f_cmdsize,
        init_address: f_init_address,
        init_module: f_init_module,
        reserved1: f_reserved1,
        reserved2: f_reserved2,
        reserved3: f_reserved3,
        reserved4: f_reserved4,
        reserved5: f_reserved5,
        reserved6: f_reserved6,
    };
}

/// Encode a `MachORoutinesCommand64` (`68` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachORoutinesCommand64(out: *SliceWriter, v: MachORoutinesCommand64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.init_address.bytes[0..8])?;
    out.writeBytes(v.init_module.bytes[0..8])?;
    out.writeBytes(v.reserved1.bytes[0..8])?;
    out.writeBytes(v.reserved2.bytes[0..8])?;
    out.writeBytes(v.reserved3.bytes[0..8])?;
    out.writeBytes(v.reserved4.bytes[0..8])?;
    out.writeBytes(v.reserved5.bytes[0..8])?;
    out.writeBytes(v.reserved6.bytes[0..8])?;
}

/// Decode a `MachOSymtabCommand` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSymtabCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSymtabCommand {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_symoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symoff: U32 = U32 { bytes: f_symoff_b };
    pos += 4;
    const f_nsyms_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nsyms: U32 = U32 { bytes: f_nsyms_b };
    pos += 4;
    const f_stroff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_stroff: U32 = U32 { bytes: f_stroff_b };
    pos += 4;
    const f_strsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_strsize: U32 = U32 { bytes: f_strsize_b };
    pos += 4;
    return MachOSymtabCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        symoff: f_symoff,
        nsyms: f_nsyms,
        stroff: f_stroff,
        strsize: f_strsize,
    };
}

/// Encode a `MachOSymtabCommand` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSymtabCommand(out: *SliceWriter, v: MachOSymtabCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.symoff.bytes[0..4])?;
    out.writeBytes(v.nsyms.bytes[0..4])?;
    out.writeBytes(v.stroff.bytes[0..4])?;
    out.writeBytes(v.strsize.bytes[0..4])?;
}

/// Decode a `MachODysymtabCommand` (`52` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODysymtabCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODysymtabCommand {
    if (off + 52 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_nlocalsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nlocalsym: U32 = U32 { bytes: f_nlocalsym_b };
    pos += 4;
    const f_iextdefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iextdefsym: U32 = U32 { bytes: f_iextdefsym_b };
    pos += 4;
    const f_nextdefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nextdefsym: U32 = U32 { bytes: f_nextdefsym_b };
    pos += 4;
    const f_iundefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iundefsym: U32 = U32 { bytes: f_iundefsym_b };
    pos += 4;
    const f_nundefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nundefsym: U32 = U32 { bytes: f_nundefsym_b };
    pos += 4;
    const f_ntoc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ntoc: U32 = U32 { bytes: f_ntoc_b };
    pos += 4;
    const f_nmodtab_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nmodtab: U32 = U32 { bytes: f_nmodtab_b };
    pos += 4;
    const f_nextrefsyms_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nextrefsyms: U32 = U32 { bytes: f_nextrefsyms_b };
    pos += 4;
    const f_nindirectsyms_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nindirectsyms: U32 = U32 { bytes: f_nindirectsyms_b };
    pos += 4;
    const f_nextrel_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nextrel: U32 = U32 { bytes: f_nextrel_b };
    pos += 4;
    const f_nlocrel_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nlocrel: U32 = U32 { bytes: f_nlocrel_b };
    pos += 4;
    return MachODysymtabCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        nlocalsym: f_nlocalsym,
        iextdefsym: f_iextdefsym,
        nextdefsym: f_nextdefsym,
        iundefsym: f_iundefsym,
        nundefsym: f_nundefsym,
        ntoc: f_ntoc,
        nmodtab: f_nmodtab,
        nextrefsyms: f_nextrefsyms,
        nindirectsyms: f_nindirectsyms,
        nextrel: f_nextrel,
        nlocrel: f_nlocrel,
    };
}

/// Encode a `MachODysymtabCommand` (`52` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODysymtabCommand(out: *SliceWriter, v: MachODysymtabCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.nlocalsym.bytes[0..4])?;
    out.writeBytes(v.iextdefsym.bytes[0..4])?;
    out.writeBytes(v.nextdefsym.bytes[0..4])?;
    out.writeBytes(v.iundefsym.bytes[0..4])?;
    out.writeBytes(v.nundefsym.bytes[0..4])?;
    out.writeBytes(v.ntoc.bytes[0..4])?;
    out.writeBytes(v.nmodtab.bytes[0..4])?;
    out.writeBytes(v.nextrefsyms.bytes[0..4])?;
    out.writeBytes(v.nindirectsyms.bytes[0..4])?;
    out.writeBytes(v.nextrel.bytes[0..4])?;
    out.writeBytes(v.nlocrel.bytes[0..4])?;
}

/// Decode a `MachODylibTableOfContents` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODylibTableOfContents(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODylibTableOfContents {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_symbol_index_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol_index: U32 = U32 { bytes: f_symbol_index_b };
    pos += 4;
    const f_module_index_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_module_index: U32 = U32 { bytes: f_module_index_b };
    pos += 4;
    return MachODylibTableOfContents {
        symbol_index: f_symbol_index,
        module_index: f_module_index,
    };
}

/// Encode a `MachODylibTableOfContents` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODylibTableOfContents(out: *SliceWriter, v: MachODylibTableOfContents, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.symbol_index.bytes[0..4])?;
    out.writeBytes(v.module_index.bytes[0..4])?;
}

/// Decode a `MachODylibModule32` (`52` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODylibModule32(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODylibModule32 {
    if (off + 52 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_module_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_module_name: U32 = U32 { bytes: f_module_name_b };
    pos += 4;
    const f_iextdefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iextdefsym: U32 = U32 { bytes: f_iextdefsym_b };
    pos += 4;
    const f_nextdefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nextdefsym: U32 = U32 { bytes: f_nextdefsym_b };
    pos += 4;
    const f_irefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_irefsym: U32 = U32 { bytes: f_irefsym_b };
    pos += 4;
    const f_nrefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nrefsym: U32 = U32 { bytes: f_nrefsym_b };
    pos += 4;
    const f_ilocalsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ilocalsym: U32 = U32 { bytes: f_ilocalsym_b };
    pos += 4;
    const f_nlocalsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nlocalsym: U32 = U32 { bytes: f_nlocalsym_b };
    pos += 4;
    const f_iextrel_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iextrel: U32 = U32 { bytes: f_iextrel_b };
    pos += 4;
    const f_nextrel_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nextrel: U32 = U32 { bytes: f_nextrel_b };
    pos += 4;
    const f_iinit_iterm_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iinit_iterm: U32 = U32 { bytes: f_iinit_iterm_b };
    pos += 4;
    const f_ninit_nterm_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ninit_nterm: U32 = U32 { bytes: f_ninit_nterm_b };
    pos += 4;
    const f_objc_module_info_addr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_objc_module_info_addr: U32 = U32 { bytes: f_objc_module_info_addr_b };
    pos += 4;
    const f_objc_module_info_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_objc_module_info_size: U32 = U32 { bytes: f_objc_module_info_size_b };
    pos += 4;
    return MachODylibModule32 {
        module_name: f_module_name,
        iextdefsym: f_iextdefsym,
        nextdefsym: f_nextdefsym,
        irefsym: f_irefsym,
        nrefsym: f_nrefsym,
        ilocalsym: f_ilocalsym,
        nlocalsym: f_nlocalsym,
        iextrel: f_iextrel,
        nextrel: f_nextrel,
        iinit_iterm: f_iinit_iterm,
        ninit_nterm: f_ninit_nterm,
        objc_module_info_addr: f_objc_module_info_addr,
        objc_module_info_size: f_objc_module_info_size,
    };
}

/// Encode a `MachODylibModule32` (`52` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODylibModule32(out: *SliceWriter, v: MachODylibModule32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.module_name.bytes[0..4])?;
    out.writeBytes(v.iextdefsym.bytes[0..4])?;
    out.writeBytes(v.nextdefsym.bytes[0..4])?;
    out.writeBytes(v.irefsym.bytes[0..4])?;
    out.writeBytes(v.nrefsym.bytes[0..4])?;
    out.writeBytes(v.ilocalsym.bytes[0..4])?;
    out.writeBytes(v.nlocalsym.bytes[0..4])?;
    out.writeBytes(v.iextrel.bytes[0..4])?;
    out.writeBytes(v.nextrel.bytes[0..4])?;
    out.writeBytes(v.iinit_iterm.bytes[0..4])?;
    out.writeBytes(v.ninit_nterm.bytes[0..4])?;
    out.writeBytes(v.objc_module_info_addr.bytes[0..4])?;
    out.writeBytes(v.objc_module_info_size.bytes[0..4])?;
}

/// Decode a `MachODylibModule64` (`56` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODylibModule64(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODylibModule64 {
    if (off + 56 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_module_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_module_name: U32 = U32 { bytes: f_module_name_b };
    pos += 4;
    const f_iextdefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iextdefsym: U32 = U32 { bytes: f_iextdefsym_b };
    pos += 4;
    const f_nextdefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nextdefsym: U32 = U32 { bytes: f_nextdefsym_b };
    pos += 4;
    const f_irefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_irefsym: U32 = U32 { bytes: f_irefsym_b };
    pos += 4;
    const f_nrefsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nrefsym: U32 = U32 { bytes: f_nrefsym_b };
    pos += 4;
    const f_ilocalsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ilocalsym: U32 = U32 { bytes: f_ilocalsym_b };
    pos += 4;
    const f_nlocalsym_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nlocalsym: U32 = U32 { bytes: f_nlocalsym_b };
    pos += 4;
    const f_iextrel_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iextrel: U32 = U32 { bytes: f_iextrel_b };
    pos += 4;
    const f_nextrel_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nextrel: U32 = U32 { bytes: f_nextrel_b };
    pos += 4;
    const f_iinit_iterm_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_iinit_iterm: U32 = U32 { bytes: f_iinit_iterm_b };
    pos += 4;
    const f_ninit_nterm_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ninit_nterm: U32 = U32 { bytes: f_ninit_nterm_b };
    pos += 4;
    const f_objc_module_info_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_objc_module_info_size: U32 = U32 { bytes: f_objc_module_info_size_b };
    pos += 4;
    const f_objc_module_info_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_objc_module_info_addr: U64 = U64 { bytes: f_objc_module_info_addr_b };
    pos += 8;
    return MachODylibModule64 {
        module_name: f_module_name,
        iextdefsym: f_iextdefsym,
        nextdefsym: f_nextdefsym,
        irefsym: f_irefsym,
        nrefsym: f_nrefsym,
        ilocalsym: f_ilocalsym,
        nlocalsym: f_nlocalsym,
        iextrel: f_iextrel,
        nextrel: f_nextrel,
        iinit_iterm: f_iinit_iterm,
        ninit_nterm: f_ninit_nterm,
        objc_module_info_size: f_objc_module_info_size,
        objc_module_info_addr: f_objc_module_info_addr,
    };
}

/// Encode a `MachODylibModule64` (`56` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODylibModule64(out: *SliceWriter, v: MachODylibModule64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.module_name.bytes[0..4])?;
    out.writeBytes(v.iextdefsym.bytes[0..4])?;
    out.writeBytes(v.nextdefsym.bytes[0..4])?;
    out.writeBytes(v.irefsym.bytes[0..4])?;
    out.writeBytes(v.nrefsym.bytes[0..4])?;
    out.writeBytes(v.ilocalsym.bytes[0..4])?;
    out.writeBytes(v.nlocalsym.bytes[0..4])?;
    out.writeBytes(v.iextrel.bytes[0..4])?;
    out.writeBytes(v.nextrel.bytes[0..4])?;
    out.writeBytes(v.iinit_iterm.bytes[0..4])?;
    out.writeBytes(v.ninit_nterm.bytes[0..4])?;
    out.writeBytes(v.objc_module_info_size.bytes[0..4])?;
    out.writeBytes(v.objc_module_info_addr.bytes[0..8])?;
}

/// Decode a `MachODylibReference` (`1` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODylibReference(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODylibReference {
    if (off + 1 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    return MachODylibReference {
    };
}

/// Encode a `MachODylibReference` (`1` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODylibReference(out: *SliceWriter, v: MachODylibReference, endian: Endianness): WriteObjError!void {
    const _e = endian;
}

/// Decode a `MachOTwolevelHintsCommand` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOTwolevelHintsCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOTwolevelHintsCommand {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_offset: U32 = U32 { bytes: f_offset_b };
    pos += 4;
    const f_nhints_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nhints: U32 = U32 { bytes: f_nhints_b };
    pos += 4;
    return MachOTwolevelHintsCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        offset: f_offset,
        nhints: f_nhints,
    };
}

/// Encode a `MachOTwolevelHintsCommand` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOTwolevelHintsCommand(out: *SliceWriter, v: MachOTwolevelHintsCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.offset.bytes[0..4])?;
    out.writeBytes(v.nhints.bytes[0..4])?;
}

/// Decode a `MachOTwolevelHint` (`1` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOTwolevelHint(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOTwolevelHint {
    if (off + 1 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    return MachOTwolevelHint {
    };
}

/// Encode a `MachOTwolevelHint` (`1` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOTwolevelHint(out: *SliceWriter, v: MachOTwolevelHint, endian: Endianness): WriteObjError!void {
    const _e = endian;
}

/// Decode a `MachOPrebindCksumCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOPrebindCksumCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOPrebindCksumCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_cksum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cksum: U32 = U32 { bytes: f_cksum_b };
    pos += 4;
    return MachOPrebindCksumCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        cksum: f_cksum,
    };
}

/// Encode a `MachOPrebindCksumCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOPrebindCksumCommand(out: *SliceWriter, v: MachOPrebindCksumCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.cksum.bytes[0..4])?;
}

/// Decode a `MachOUuidCommand` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOUuidCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOUuidCommand {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    let f_uuid: [16]u8 = [0; 16];
    let f_uuid_i: usize = 0;
    while (f_uuid_i < 16) {
        f_uuid[f_uuid_i] = data[pos + f_uuid_i];
        f_uuid_i += 1;
    }
    pos += 16;
    return MachOUuidCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        uuid: f_uuid,
    };
}

/// Encode a `MachOUuidCommand` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOUuidCommand(out: *SliceWriter, v: MachOUuidCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.uuid[0..16])?;
}

/// Decode a `MachORpathCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachORpathCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachORpathCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_path: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    return MachORpathCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        path: f_path,
    };
}

/// Encode a `MachORpathCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachORpathCommand(out: *SliceWriter, v: MachORpathCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.path, endian)?;
}

/// Decode a `MachOLinkeditDataCommand` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOLinkeditDataCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOLinkeditDataCommand {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_dataoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_dataoff: U32 = U32 { bytes: f_dataoff_b };
    pos += 4;
    const f_datasize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_datasize: U32 = U32 { bytes: f_datasize_b };
    pos += 4;
    return MachOLinkeditDataCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        dataoff: f_dataoff,
        datasize: f_datasize,
    };
}

/// Encode a `MachOLinkeditDataCommand` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOLinkeditDataCommand(out: *SliceWriter, v: MachOLinkeditDataCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.dataoff.bytes[0..4])?;
    out.writeBytes(v.datasize.bytes[0..4])?;
}

/// Decode a `MachOFilesetEntryCommand` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOFilesetEntryCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOFilesetEntryCommand {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_vmaddr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_vmaddr: U64 = U64 { bytes: f_vmaddr_b };
    pos += 8;
    const f_fileoff_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_fileoff: U64 = U64 { bytes: f_fileoff_b };
    pos += 8;
    const f_entry_id: MachOLcStr = decodeMachOLcStr(data, pos, endian)?;
    pos += 4;
    const f_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved: U32 = U32 { bytes: f_reserved_b };
    pos += 4;
    return MachOFilesetEntryCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        vmaddr: f_vmaddr,
        fileoff: f_fileoff,
        entry_id: f_entry_id,
        reserved: f_reserved,
    };
}

/// Encode a `MachOFilesetEntryCommand` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOFilesetEntryCommand(out: *SliceWriter, v: MachOFilesetEntryCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.vmaddr.bytes[0..8])?;
    out.writeBytes(v.fileoff.bytes[0..8])?;
    encodeMachOLcStr(out, v.entry_id, endian)?;
    out.writeBytes(v.reserved.bytes[0..4])?;
}

/// Decode a `MachOEncryptionInfoCommand32` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOEncryptionInfoCommand32(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOEncryptionInfoCommand32 {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_cryptoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cryptoff: U32 = U32 { bytes: f_cryptoff_b };
    pos += 4;
    const f_cryptsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cryptsize: U32 = U32 { bytes: f_cryptsize_b };
    pos += 4;
    const f_cryptid_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cryptid: U32 = U32 { bytes: f_cryptid_b };
    pos += 4;
    return MachOEncryptionInfoCommand32 {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        cryptoff: f_cryptoff,
        cryptsize: f_cryptsize,
        cryptid: f_cryptid,
    };
}

/// Encode a `MachOEncryptionInfoCommand32` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOEncryptionInfoCommand32(out: *SliceWriter, v: MachOEncryptionInfoCommand32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.cryptoff.bytes[0..4])?;
    out.writeBytes(v.cryptsize.bytes[0..4])?;
    out.writeBytes(v.cryptid.bytes[0..4])?;
}

/// Decode a `MachOEncryptionInfoCommand64` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOEncryptionInfoCommand64(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOEncryptionInfoCommand64 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_cryptoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cryptoff: U32 = U32 { bytes: f_cryptoff_b };
    pos += 4;
    const f_cryptsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cryptsize: U32 = U32 { bytes: f_cryptsize_b };
    pos += 4;
    const f_cryptid_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cryptid: U32 = U32 { bytes: f_cryptid_b };
    pos += 4;
    const f_pad_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pad: U32 = U32 { bytes: f_pad_b };
    pos += 4;
    return MachOEncryptionInfoCommand64 {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        cryptoff: f_cryptoff,
        cryptsize: f_cryptsize,
        cryptid: f_cryptid,
        pad: f_pad,
    };
}

/// Encode a `MachOEncryptionInfoCommand64` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOEncryptionInfoCommand64(out: *SliceWriter, v: MachOEncryptionInfoCommand64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.cryptoff.bytes[0..4])?;
    out.writeBytes(v.cryptsize.bytes[0..4])?;
    out.writeBytes(v.cryptid.bytes[0..4])?;
    out.writeBytes(v.pad.bytes[0..4])?;
}
