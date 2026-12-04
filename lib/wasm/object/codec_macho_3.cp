// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for MACHO format structures (part 3).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { DyldCacheHeader, DyldCacheMappingInfo, DyldCacheMappingAndSlideInfo, DyldCacheImageInfo, DyldCacheSlideInfo2, DyldCacheSlideInfo3, DyldCacheSlidePointer3, DyldCacheSlideInfo5, DyldCacheSlidePointer5, DyldSubCacheEntryV1, DyldSubCacheEntryV2, FatHeader, FatArch32, FatArch64, MachHeader32, MachHeader64, MachOLoadCommand, MachOLcStr, MachOSegmentCommand32, MachOSegmentCommand64, MachOSection32, MachOSection64, MachOFvmlib, MachOFvmlibCommand, MachODylib, MachODylibCommand, MachOSubFrameworkCommand, MachOSubClientCommand, MachOSubUmbrellaCommand, MachOSubLibraryCommand, MachOPreboundDylibCommand, MachODylinkerCommand, MachOThreadCommand, MachORoutinesCommand32, MachORoutinesCommand64, MachOSymtabCommand, MachODysymtabCommand, MachODylibTableOfContents, MachODylibModule32, MachODylibModule64, MachODylibReference, MachOTwolevelHintsCommand, MachOTwolevelHint, MachOPrebindCksumCommand, MachOUuidCommand, MachORpathCommand, MachOLinkeditDataCommand, MachOFilesetEntryCommand, MachOEncryptionInfoCommand32, MachOEncryptionInfoCommand64, MachOVersionMinCommand, MachOBuildVersionCommand, MachOBuildToolVersion, DyldInfoCommand, MachOLinkerOptionCommand, MachOSymsegCommand, MachOIdentCommand, MachOFvmfileCommand, MachOEntryPointCommand, MachOSourceVersionCommand, MachODataInCodeEntry, MachONoteCommand, MachONlist32, MachONlist64, MachORelocation, MachORelocationInfo, MachOScatteredRelocationInfo } from "./macho_struct_1.cp";
import { decodeMachOLcStr, encodeMachOLcStr } from "./codec_macho_1.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `MachOVersionMinCommand` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOVersionMinCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOVersionMinCommand {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_version: U32 = U32 { bytes: f_version_b };
    pos += 4;
    const f_sdk_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sdk: U32 = U32 { bytes: f_sdk_b };
    pos += 4;
    return MachOVersionMinCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        version: f_version,
        sdk: f_sdk,
    };
}

/// Encode a `MachOVersionMinCommand` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOVersionMinCommand(out: *SliceWriter, v: MachOVersionMinCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.version.bytes[0..4])?;
    out.writeBytes(v.sdk.bytes[0..4])?;
}

/// Decode a `MachOBuildVersionCommand` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOBuildVersionCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOBuildVersionCommand {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_platform_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_platform: U32 = U32 { bytes: f_platform_b };
    pos += 4;
    const f_minos_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_minos: U32 = U32 { bytes: f_minos_b };
    pos += 4;
    const f_sdk_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sdk: U32 = U32 { bytes: f_sdk_b };
    pos += 4;
    const f_ntools_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ntools: U32 = U32 { bytes: f_ntools_b };
    pos += 4;
    return MachOBuildVersionCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        platform: f_platform,
        minos: f_minos,
        sdk: f_sdk,
        ntools: f_ntools,
    };
}

/// Encode a `MachOBuildVersionCommand` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOBuildVersionCommand(out: *SliceWriter, v: MachOBuildVersionCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.platform.bytes[0..4])?;
    out.writeBytes(v.minos.bytes[0..4])?;
    out.writeBytes(v.sdk.bytes[0..4])?;
    out.writeBytes(v.ntools.bytes[0..4])?;
}

/// Decode a `MachOBuildToolVersion` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOBuildToolVersion(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOBuildToolVersion {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_tool_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_tool: U32 = U32 { bytes: f_tool_b };
    pos += 4;
    const f_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_version: U32 = U32 { bytes: f_version_b };
    pos += 4;
    return MachOBuildToolVersion {
        tool: f_tool,
        version: f_version,
    };
}

/// Encode a `MachOBuildToolVersion` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOBuildToolVersion(out: *SliceWriter, v: MachOBuildToolVersion, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.tool.bytes[0..4])?;
    out.writeBytes(v.version.bytes[0..4])?;
}

/// Decode a `DyldInfoCommand` (`28` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldInfoCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldInfoCommand {
    if (off + 28 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_rebase_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_rebase_size: U32 = U32 { bytes: f_rebase_size_b };
    pos += 4;
    const f_bind_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_bind_size: U32 = U32 { bytes: f_bind_size_b };
    pos += 4;
    const f_weak_bind_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_weak_bind_size: U32 = U32 { bytes: f_weak_bind_size_b };
    pos += 4;
    const f_lazy_bind_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_lazy_bind_size: U32 = U32 { bytes: f_lazy_bind_size_b };
    pos += 4;
    const f_export_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_export_size: U32 = U32 { bytes: f_export_size_b };
    pos += 4;
    return DyldInfoCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        rebase_size: f_rebase_size,
        bind_size: f_bind_size,
        weak_bind_size: f_weak_bind_size,
        lazy_bind_size: f_lazy_bind_size,
        export_size: f_export_size,
    };
}

/// Encode a `DyldInfoCommand` (`28` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldInfoCommand(out: *SliceWriter, v: DyldInfoCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.rebase_size.bytes[0..4])?;
    out.writeBytes(v.bind_size.bytes[0..4])?;
    out.writeBytes(v.weak_bind_size.bytes[0..4])?;
    out.writeBytes(v.lazy_bind_size.bytes[0..4])?;
    out.writeBytes(v.export_size.bytes[0..4])?;
}

/// Decode a `MachOLinkerOptionCommand` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOLinkerOptionCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOLinkerOptionCommand {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_count: U32 = U32 { bytes: f_count_b };
    pos += 4;
    return MachOLinkerOptionCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        count: f_count,
    };
}

/// Encode a `MachOLinkerOptionCommand` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOLinkerOptionCommand(out: *SliceWriter, v: MachOLinkerOptionCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.count.bytes[0..4])?;
}

/// Decode a `MachOSymsegCommand` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSymsegCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSymsegCommand {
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
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    return MachOSymsegCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        offset: f_offset,
        size: f_size,
    };
}

/// Encode a `MachOSymsegCommand` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSymsegCommand(out: *SliceWriter, v: MachOSymsegCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.offset.bytes[0..4])?;
    out.writeBytes(v.size.bytes[0..4])?;
}

/// Decode a `MachOIdentCommand` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOIdentCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOIdentCommand {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    return MachOIdentCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
    };
}

/// Encode a `MachOIdentCommand` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOIdentCommand(out: *SliceWriter, v: MachOIdentCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
}

/// Decode a `MachOFvmfileCommand` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOFvmfileCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOFvmfileCommand {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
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
    const f_header_addr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_header_addr: U32 = U32 { bytes: f_header_addr_b };
    pos += 4;
    return MachOFvmfileCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        name: f_name,
        header_addr: f_header_addr,
    };
}

/// Encode a `MachOFvmfileCommand` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOFvmfileCommand(out: *SliceWriter, v: MachOFvmfileCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    encodeMachOLcStr(out, v.name, endian)?;
    out.writeBytes(v.header_addr.bytes[0..4])?;
}

/// Decode a `MachOEntryPointCommand` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOEntryPointCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOEntryPointCommand {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_entryoff_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_entryoff: U64 = U64 { bytes: f_entryoff_b };
    pos += 8;
    const f_stacksize_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_stacksize: U64 = U64 { bytes: f_stacksize_b };
    pos += 8;
    return MachOEntryPointCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        entryoff: f_entryoff,
        stacksize: f_stacksize,
    };
}

/// Encode a `MachOEntryPointCommand` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOEntryPointCommand(out: *SliceWriter, v: MachOEntryPointCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.entryoff.bytes[0..8])?;
    out.writeBytes(v.stacksize.bytes[0..8])?;
}

/// Decode a `MachOSourceVersionCommand` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSourceVersionCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSourceVersionCommand {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    const f_version_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_version: U64 = U64 { bytes: f_version_b };
    pos += 8;
    return MachOSourceVersionCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        version: f_version,
    };
}

/// Encode a `MachOSourceVersionCommand` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSourceVersionCommand(out: *SliceWriter, v: MachOSourceVersionCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.version.bytes[0..8])?;
}

/// Decode a `MachODataInCodeEntry` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachODataInCodeEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachODataInCodeEntry {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_offset: U32 = U32 { bytes: f_offset_b };
    pos += 4;
    const f_length_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_length: U16 = U16 { bytes: f_length_b };
    pos += 2;
    const f_kind_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_kind: U16 = U16 { bytes: f_kind_b };
    pos += 2;
    return MachODataInCodeEntry {
        offset: f_offset,
        length: f_length,
        kind: f_kind,
    };
}

/// Encode a `MachODataInCodeEntry` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachODataInCodeEntry(out: *SliceWriter, v: MachODataInCodeEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.offset.bytes[0..4])?;
    out.writeBytes(v.length.bytes[0..2])?;
    out.writeBytes(v.kind.bytes[0..2])?;
}

/// Decode a `MachONoteCommand` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachONoteCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachONoteCommand {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    let f_data_owner: [16]u8 = [0; 16];
    let f_data_owner_i: usize = 0;
    while (f_data_owner_i < 16) {
        f_data_owner[f_data_owner_i] = data[pos + f_data_owner_i];
        f_data_owner_i += 1;
    }
    pos += 16;
    const f_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_offset: U64 = U64 { bytes: f_offset_b };
    pos += 8;
    const f_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size: U64 = U64 { bytes: f_size_b };
    pos += 8;
    return MachONoteCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        data_owner: f_data_owner,
        offset: f_offset,
        size: f_size,
    };
}

/// Encode a `MachONoteCommand` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachONoteCommand(out: *SliceWriter, v: MachONoteCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.data_owner[0..16])?;
    out.writeBytes(v.offset.bytes[0..8])?;
    out.writeBytes(v.size.bytes[0..8])?;
}

/// Decode a `MachONlist32` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachONlist32(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachONlist32 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_n_strx_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_strx: U32 = U32 { bytes: f_n_strx_b };
    pos += 4;
    const f_n_type: u8 = data[pos];
    pos += 1;
    const f_n_sect: u8 = data[pos];
    pos += 1;
    const f_n_desc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_n_desc: U16 = U16 { bytes: f_n_desc_b };
    pos += 2;
    const f_n_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_value: U32 = U32 { bytes: f_n_value_b };
    pos += 4;
    return MachONlist32 {
        n_strx: f_n_strx,
        n_type: f_n_type,
        n_sect: f_n_sect,
        n_desc: f_n_desc,
        n_value: f_n_value,
    };
}

/// Encode a `MachONlist32` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachONlist32(out: *SliceWriter, v: MachONlist32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.n_strx.bytes[0..4])?;
    out.writeU8(v.n_type)?;
    out.writeU8(v.n_sect)?;
    out.writeBytes(v.n_desc.bytes[0..2])?;
    out.writeBytes(v.n_value.bytes[0..4])?;
}

/// Decode a `MachONlist64` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachONlist64(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachONlist64 {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_n_strx_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_n_strx: U32 = U32 { bytes: f_n_strx_b };
    pos += 4;
    const f_n_type: u8 = data[pos];
    pos += 1;
    const f_n_sect: u8 = data[pos];
    pos += 1;
    const f_n_desc_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_n_desc: U16 = U16 { bytes: f_n_desc_b };
    pos += 2;
    const f_n_value_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_n_value: U64Bytes = U64Bytes { bytes: f_n_value_b };
    pos += 8;
    return MachONlist64 {
        n_strx: f_n_strx,
        n_type: f_n_type,
        n_sect: f_n_sect,
        n_desc: f_n_desc,
        n_value: f_n_value,
    };
}

/// Encode a `MachONlist64` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachONlist64(out: *SliceWriter, v: MachONlist64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.n_strx.bytes[0..4])?;
    out.writeU8(v.n_type)?;
    out.writeU8(v.n_sect)?;
    out.writeBytes(v.n_desc.bytes[0..2])?;
    out.writeBytes(v.n_value.bytes[0..8])?;
}

/// Decode a `MachORelocation` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachORelocation(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachORelocation {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_word0_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_word0: U32 = U32 { bytes: f_r_word0_b };
    pos += 4;
    const f_r_word1_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_word1: U32 = U32 { bytes: f_r_word1_b };
    pos += 4;
    return MachORelocation {
        r_word0: f_r_word0,
        r_word1: f_r_word1,
    };
}

/// Encode a `MachORelocation` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachORelocation(out: *SliceWriter, v: MachORelocation, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.r_word0.bytes[0..4])?;
    out.writeBytes(v.r_word1.bytes[0..4])?;
}

/// Decode a `MachORelocationInfo` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachORelocationInfo(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachORelocationInfo {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_address_b: [4]u8 = [data[pos], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_address: u32 = endian.readU32Bytes(f_r_address_b) as u32;
    pos += 4;
    const f_r_symbolnum_b: [4]u8 = [data[pos], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_symbolnum: u32 = endian.readU32Bytes(f_r_symbolnum_b) as u32;
    pos += 4;
    const f_r_pcrel: bool = data[pos] != 0;
    pos += 1;
    const f_r_length: u8 = data[pos];
    pos += 1;
    const f_r_extern: bool = data[pos] != 0;
    pos += 1;
    const f_r_type: u8 = data[pos];
    pos += 1;
    return MachORelocationInfo {
        r_address: f_r_address,
        r_symbolnum: f_r_symbolnum,
        r_pcrel: f_r_pcrel,
        r_length: f_r_length,
        r_extern: f_r_extern,
        r_type: f_r_type,
    };
}

/// Encode a `MachORelocationInfo` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachORelocationInfo(out: *SliceWriter, v: MachORelocationInfo, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeU32(v.r_address as u32, endian)?;
    out.writeU32(v.r_symbolnum as u32, endian)?;
    out.writeU8(if (v.r_pcrel) 1 else 0)?;
    out.writeU8(v.r_length)?;
    out.writeU8(if (v.r_extern) 1 else 0)?;
    out.writeU8(v.r_type)?;
}

/// Decode a `MachOScatteredRelocationInfo` (`11` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOScatteredRelocationInfo(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOScatteredRelocationInfo {
    if (off + 11 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_r_address_b: [4]u8 = [data[pos], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_address: u32 = endian.readU32Bytes(f_r_address_b) as u32;
    pos += 4;
    const f_r_type: u8 = data[pos];
    pos += 1;
    const f_r_length: u8 = data[pos];
    pos += 1;
    const f_r_pcrel: bool = data[pos] != 0;
    pos += 1;
    const f_r_value_b: [4]u8 = [data[pos], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_r_value: u32 = endian.readU32Bytes(f_r_value_b) as u32;
    pos += 4;
    return MachOScatteredRelocationInfo {
        r_address: f_r_address,
        r_type: f_r_type,
        r_length: f_r_length,
        r_pcrel: f_r_pcrel,
        r_value: f_r_value,
    };
}

/// Encode a `MachOScatteredRelocationInfo` (`11` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOScatteredRelocationInfo(out: *SliceWriter, v: MachOScatteredRelocationInfo, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeU32(v.r_address as u32, endian)?;
    out.writeU8(v.r_type)?;
    out.writeU8(v.r_length)?;
    out.writeU8(if (v.r_pcrel) 1 else 0)?;
    out.writeU32(v.r_value as u32, endian)?;
}
