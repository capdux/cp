// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for PE format structures (part 3).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { ImageDosHeader, ImageOs2Header, ImageVxdHeader, MaskedRichHeaderEntry, ImageFileHeader, ImageDataDirectory, ImageOptionalHeader32, ImageRomOptionalHeader, ImageOptionalHeader64, ImageNtHeaders64, ImageNtHeaders32, ImageRomHeaders, Guid, AnonObjectHeader, AnonObjectHeaderV2, AnonObjectHeaderBigobj, ImageSectionHeader, ImageSymbol, ImageSymbolBytes, ImageSymbolEx, ImageSymbolExBytes, ImageAuxSymbolTokenDef, ImageAuxSymbolFunction, ImageAuxSymbolFunctionBeginEnd, ImageAuxSymbolWeak, ImageAuxSymbolSection, ImageAuxSymbolCrc, ImageRelocation, ImageLinenumber, ImageBaseRelocation, ImageArchiveMemberHeader, ImageExportDirectory, ImageImportByName, ImageThunkData64, ImageThunkData32, ImageTlsDirectory64, ImageTlsDirectory32, ImageImportDescriptor, ImageBoundImportDescriptor, ImageBoundForwarderRef, ImageDelayloadDescriptor, ImageResourceDirectory, ImageResourceDirectoryEntry, ImageResourceDirectoryString, ImageResourceDirStringU, ImageResourceDataEntry, ImageLoadConfigCodeIntegrity, ImageDynamicRelocationTable, ImageDynamicRelocation32, ImageDynamicRelocation64, ImageDynamicRelocation32V2, ImageDynamicRelocation64V2, ImagePrologueDynamicRelocationHeader, ImageEpilogueDynamicRelocationHeader, ImageImportControlTransferDynamicRelocation, ImageIndirControlTransferDynamicRelocation, ImageSwitchtableBranchDynamicRelocation, ImageLoadConfigDirectory32, ImageLoadConfigDirectory64, ImageHotPatchInfo, ImageHotPatchBase, ImageHotPatchHashes, ImageCeRuntimeFunctionEntry, ImageArmRuntimeFunctionEntry, ImageArm64RuntimeFunctionEntry, ImageAlpha64RuntimeFunctionEntry, ImageAlphaRuntimeFunctionEntry, ImageRuntimeFunctionEntry, ImageEnclaveConfig32, ImageEnclaveConfig64, ImageEnclaveImport, ImageDebugDirectory, ImageCoffSymbolsHeader, FpoData, ImageDebugMisc, ImageFunctionEntry, ImageFunctionEntry64, ImageSeparateDebugHeader, NonPagedDebugInfo, ImageArchitectureHeader, ImageArchitectureEntry, ImportObjectHeader, ImageCor20Header } from "./pe_struct_1.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `ImageResourceDirectory` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageResourceDirectory(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageResourceDirectory {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_characteristics_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_characteristics: U32 = U32 { bytes: f_characteristics_b };
    pos += 4;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_major_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_version: U16 = U16 { bytes: f_major_version_b };
    pos += 2;
    const f_minor_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_version: U16 = U16 { bytes: f_minor_version_b };
    pos += 2;
    const f_number_of_named_entries_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_named_entries: U16 = U16 { bytes: f_number_of_named_entries_b };
    pos += 2;
    const f_number_of_id_entries_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_id_entries: U16 = U16 { bytes: f_number_of_id_entries_b };
    pos += 2;
    return ImageResourceDirectory {
        characteristics: f_characteristics,
        time_date_stamp: f_time_date_stamp,
        major_version: f_major_version,
        minor_version: f_minor_version,
        number_of_named_entries: f_number_of_named_entries,
        number_of_id_entries: f_number_of_id_entries,
    };
}

/// Encode a `ImageResourceDirectory` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageResourceDirectory(out: *SliceWriter, v: ImageResourceDirectory, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.characteristics.bytes[0..4])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.major_version.bytes[0..2])?;
    out.writeBytes(v.minor_version.bytes[0..2])?;
    out.writeBytes(v.number_of_named_entries.bytes[0..2])?;
    out.writeBytes(v.number_of_id_entries.bytes[0..2])?;
}

/// Decode a `ImageResourceDirectoryEntry` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageResourceDirectoryEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageResourceDirectoryEntry {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_name_or_id_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_name_or_id: U32 = U32 { bytes: f_name_or_id_b };
    pos += 4;
    const f_offset_to_data_or_directory_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_offset_to_data_or_directory: U32 = U32 { bytes: f_offset_to_data_or_directory_b };
    pos += 4;
    return ImageResourceDirectoryEntry {
        name_or_id: f_name_or_id,
        offset_to_data_or_directory: f_offset_to_data_or_directory,
    };
}

/// Encode a `ImageResourceDirectoryEntry` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageResourceDirectoryEntry(out: *SliceWriter, v: ImageResourceDirectoryEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.name_or_id.bytes[0..4])?;
    out.writeBytes(v.offset_to_data_or_directory.bytes[0..4])?;
}

/// Decode a `ImageResourceDirectoryString` (`2` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageResourceDirectoryString(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageResourceDirectoryString {
    if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_length_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_length: U16 = U16 { bytes: f_length_b };
    pos += 2;
    return ImageResourceDirectoryString {
        length: f_length,
    };
}

/// Encode a `ImageResourceDirectoryString` (`2` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageResourceDirectoryString(out: *SliceWriter, v: ImageResourceDirectoryString, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.length.bytes[0..2])?;
}

/// Decode a `ImageResourceDirStringU` (`2` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageResourceDirStringU(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageResourceDirStringU {
    if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_length_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_length: U16 = U16 { bytes: f_length_b };
    pos += 2;
    return ImageResourceDirStringU {
        length: f_length,
    };
}

/// Encode a `ImageResourceDirStringU` (`2` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageResourceDirStringU(out: *SliceWriter, v: ImageResourceDirStringU, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.length.bytes[0..2])?;
}

/// Decode a `ImageResourceDataEntry` (`16` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageResourceDataEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageResourceDataEntry {
    if (off + 16 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_offset_to_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_offset_to_data: U32 = U32 { bytes: f_offset_to_data_b };
    pos += 4;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_code_page_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_code_page: U32 = U32 { bytes: f_code_page_b };
    pos += 4;
    const f_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved: U32 = U32 { bytes: f_reserved_b };
    pos += 4;
    return ImageResourceDataEntry {
        offset_to_data: f_offset_to_data,
        size: f_size,
        code_page: f_code_page,
        reserved: f_reserved,
    };
}

/// Encode a `ImageResourceDataEntry` (`16` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageResourceDataEntry(out: *SliceWriter, v: ImageResourceDataEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.offset_to_data.bytes[0..4])?;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.code_page.bytes[0..4])?;
    out.writeBytes(v.reserved.bytes[0..4])?;
}

/// Decode a `ImageLoadConfigCodeIntegrity` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageLoadConfigCodeIntegrity(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageLoadConfigCodeIntegrity {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_flags: U16 = U16 { bytes: f_flags_b };
    pos += 2;
    const f_catalog_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_catalog: U16 = U16 { bytes: f_catalog_b };
    pos += 2;
    const f_catalog_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_catalog_offset: U32 = U32 { bytes: f_catalog_offset_b };
    pos += 4;
    const f_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved: U32 = U32 { bytes: f_reserved_b };
    pos += 4;
    return ImageLoadConfigCodeIntegrity {
        flags: f_flags,
        catalog: f_catalog,
        catalog_offset: f_catalog_offset,
        reserved: f_reserved,
    };
}

/// Encode a `ImageLoadConfigCodeIntegrity` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageLoadConfigCodeIntegrity(out: *SliceWriter, v: ImageLoadConfigCodeIntegrity, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.flags.bytes[0..2])?;
    out.writeBytes(v.catalog.bytes[0..2])?;
    out.writeBytes(v.catalog_offset.bytes[0..4])?;
    out.writeBytes(v.reserved.bytes[0..4])?;
}

/// Decode a `ImageDynamicRelocationTable` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDynamicRelocationTable(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDynamicRelocationTable {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_version: U32 = U32 { bytes: f_version_b };
    pos += 4;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    return ImageDynamicRelocationTable {
        version: f_version,
        size: f_size,
    };
}

/// Encode a `ImageDynamicRelocationTable` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDynamicRelocationTable(out: *SliceWriter, v: ImageDynamicRelocationTable, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.version.bytes[0..4])?;
    out.writeBytes(v.size.bytes[0..4])?;
}

/// Decode a `ImageDynamicRelocation32` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDynamicRelocation32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDynamicRelocation32 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_symbol_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol: U32 = U32 { bytes: f_symbol_b };
    pos += 4;
    const f_base_reloc_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_reloc_size: U32 = U32 { bytes: f_base_reloc_size_b };
    pos += 4;
    return ImageDynamicRelocation32 {
        symbol: f_symbol,
        base_reloc_size: f_base_reloc_size,
    };
}

/// Encode a `ImageDynamicRelocation32` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDynamicRelocation32(out: *SliceWriter, v: ImageDynamicRelocation32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.symbol.bytes[0..4])?;
    out.writeBytes(v.base_reloc_size.bytes[0..4])?;
}

/// Decode a `ImageDynamicRelocation64` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDynamicRelocation64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDynamicRelocation64 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_symbol_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_symbol: U64 = U64 { bytes: f_symbol_b };
    pos += 8;
    const f_base_reloc_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_reloc_size: U32 = U32 { bytes: f_base_reloc_size_b };
    pos += 4;
    return ImageDynamicRelocation64 {
        symbol: f_symbol,
        base_reloc_size: f_base_reloc_size,
    };
}

/// Encode a `ImageDynamicRelocation64` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDynamicRelocation64(out: *SliceWriter, v: ImageDynamicRelocation64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.symbol.bytes[0..8])?;
    out.writeBytes(v.base_reloc_size.bytes[0..4])?;
}

/// Decode a `ImageDynamicRelocation32V2` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDynamicRelocation32V2(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDynamicRelocation32V2 {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_header_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_header_size: U32 = U32 { bytes: f_header_size_b };
    pos += 4;
    const f_fixup_info_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_fixup_info_size: U32 = U32 { bytes: f_fixup_info_size_b };
    pos += 4;
    const f_symbol_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol: U32 = U32 { bytes: f_symbol_b };
    pos += 4;
    const f_symbol_group_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol_group: U32 = U32 { bytes: f_symbol_group_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    return ImageDynamicRelocation32V2 {
        header_size: f_header_size,
        fixup_info_size: f_fixup_info_size,
        symbol: f_symbol,
        symbol_group: f_symbol_group,
        flags: f_flags,
    };
}

/// Encode a `ImageDynamicRelocation32V2` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDynamicRelocation32V2(out: *SliceWriter, v: ImageDynamicRelocation32V2, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.header_size.bytes[0..4])?;
    out.writeBytes(v.fixup_info_size.bytes[0..4])?;
    out.writeBytes(v.symbol.bytes[0..4])?;
    out.writeBytes(v.symbol_group.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
}

/// Decode a `ImageDynamicRelocation64V2` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDynamicRelocation64V2(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDynamicRelocation64V2 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_header_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_header_size: U32 = U32 { bytes: f_header_size_b };
    pos += 4;
    const f_fixup_info_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_fixup_info_size: U32 = U32 { bytes: f_fixup_info_size_b };
    pos += 4;
    const f_symbol_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_symbol: U64 = U64 { bytes: f_symbol_b };
    pos += 8;
    const f_symbol_group_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol_group: U32 = U32 { bytes: f_symbol_group_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    return ImageDynamicRelocation64V2 {
        header_size: f_header_size,
        fixup_info_size: f_fixup_info_size,
        symbol: f_symbol,
        symbol_group: f_symbol_group,
        flags: f_flags,
    };
}

/// Encode a `ImageDynamicRelocation64V2` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDynamicRelocation64V2(out: *SliceWriter, v: ImageDynamicRelocation64V2, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.header_size.bytes[0..4])?;
    out.writeBytes(v.fixup_info_size.bytes[0..4])?;
    out.writeBytes(v.symbol.bytes[0..8])?;
    out.writeBytes(v.symbol_group.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
}

/// Decode a `ImagePrologueDynamicRelocationHeader` (`1` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImagePrologueDynamicRelocationHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImagePrologueDynamicRelocationHeader {
    if (off + 1 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_prologue_byte_count: u8 = data[pos];
    pos += 1;
    return ImagePrologueDynamicRelocationHeader {
        prologue_byte_count: f_prologue_byte_count,
    };
}

/// Encode a `ImagePrologueDynamicRelocationHeader` (`1` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImagePrologueDynamicRelocationHeader(out: *SliceWriter, v: ImagePrologueDynamicRelocationHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeU8(v.prologue_byte_count)?;
}

/// Decode a `ImageEpilogueDynamicRelocationHeader` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageEpilogueDynamicRelocationHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageEpilogueDynamicRelocationHeader {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_epilogue_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_epilogue_count: U32Bytes = U32Bytes { bytes: f_epilogue_count_b };
    pos += 4;
    const f_epilogue_byte_count: u8 = data[pos];
    pos += 1;
    const f_branch_descriptor_element_size: u8 = data[pos];
    pos += 1;
    const f_branch_descriptor_count_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_branch_descriptor_count: U16Bytes = U16Bytes { bytes: f_branch_descriptor_count_b };
    pos += 2;
    return ImageEpilogueDynamicRelocationHeader {
        epilogue_count: f_epilogue_count,
        epilogue_byte_count: f_epilogue_byte_count,
        branch_descriptor_element_size: f_branch_descriptor_element_size,
        branch_descriptor_count: f_branch_descriptor_count,
    };
}

/// Encode a `ImageEpilogueDynamicRelocationHeader` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageEpilogueDynamicRelocationHeader(out: *SliceWriter, v: ImageEpilogueDynamicRelocationHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.epilogue_count.bytes[0..4])?;
    out.writeU8(v.epilogue_byte_count)?;
    out.writeU8(v.branch_descriptor_element_size)?;
    out.writeBytes(v.branch_descriptor_count.bytes[0..2])?;
}

/// Decode a `ImageImportControlTransferDynamicRelocation` (`1` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageImportControlTransferDynamicRelocation(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageImportControlTransferDynamicRelocation {
    if (off + 1 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    return ImageImportControlTransferDynamicRelocation {
    };
}

/// Encode a `ImageImportControlTransferDynamicRelocation` (`1` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageImportControlTransferDynamicRelocation(out: *SliceWriter, v: ImageImportControlTransferDynamicRelocation, endian: Endianness): WriteObjError!void {
    const _e = endian;
}

/// Decode a `ImageIndirControlTransferDynamicRelocation` (`1` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageIndirControlTransferDynamicRelocation(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageIndirControlTransferDynamicRelocation {
    if (off + 1 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    return ImageIndirControlTransferDynamicRelocation {
    };
}

/// Encode a `ImageIndirControlTransferDynamicRelocation` (`1` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageIndirControlTransferDynamicRelocation(out: *SliceWriter, v: ImageIndirControlTransferDynamicRelocation, endian: Endianness): WriteObjError!void {
    const _e = endian;
}

/// Decode a `ImageSwitchtableBranchDynamicRelocation` (`1` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageSwitchtableBranchDynamicRelocation(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageSwitchtableBranchDynamicRelocation {
    if (off + 1 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    return ImageSwitchtableBranchDynamicRelocation {
    };
}

/// Encode a `ImageSwitchtableBranchDynamicRelocation` (`1` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageSwitchtableBranchDynamicRelocation(out: *SliceWriter, v: ImageSwitchtableBranchDynamicRelocation, endian: Endianness): WriteObjError!void {
    const _e = endian;
}

/// Decode a `ImageLoadConfigDirectory32` (`164` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageLoadConfigDirectory32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageLoadConfigDirectory32 {
    if (off + 164 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_major_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_version: U16 = U16 { bytes: f_major_version_b };
    pos += 2;
    const f_minor_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_version: U16 = U16 { bytes: f_minor_version_b };
    pos += 2;
    const f_global_flags_clear_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_global_flags_clear: U32 = U32 { bytes: f_global_flags_clear_b };
    pos += 4;
    const f_global_flags_set_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_global_flags_set: U32 = U32 { bytes: f_global_flags_set_b };
    pos += 4;
    const f_critical_section_default_timeout_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_critical_section_default_timeout: U32 = U32 { bytes: f_critical_section_default_timeout_b };
    pos += 4;
    const f_de_commit_free_block_threshold_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_de_commit_free_block_threshold: U32 = U32 { bytes: f_de_commit_free_block_threshold_b };
    pos += 4;
    const f_de_commit_total_free_threshold_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_de_commit_total_free_threshold: U32 = U32 { bytes: f_de_commit_total_free_threshold_b };
    pos += 4;
    const f_lock_prefix_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_lock_prefix_table: U32 = U32 { bytes: f_lock_prefix_table_b };
    pos += 4;
    const f_maximum_allocation_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_maximum_allocation_size: U32 = U32 { bytes: f_maximum_allocation_size_b };
    pos += 4;
    const f_virtual_memory_threshold_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_virtual_memory_threshold: U32 = U32 { bytes: f_virtual_memory_threshold_b };
    pos += 4;
    const f_process_heap_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_process_heap_flags: U32 = U32 { bytes: f_process_heap_flags_b };
    pos += 4;
    const f_process_affinity_mask_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_process_affinity_mask: U32 = U32 { bytes: f_process_affinity_mask_b };
    pos += 4;
    const f_csd_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_csd_version: U16 = U16 { bytes: f_csd_version_b };
    pos += 2;
    const f_dependent_load_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_dependent_load_flags: U16 = U16 { bytes: f_dependent_load_flags_b };
    pos += 2;
    const f_edit_list_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_edit_list: U32 = U32 { bytes: f_edit_list_b };
    pos += 4;
    const f_security_cookie_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_security_cookie: U32 = U32 { bytes: f_security_cookie_b };
    pos += 4;
    const f_sehandler_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sehandler_table: U32 = U32 { bytes: f_sehandler_table_b };
    pos += 4;
    const f_sehandler_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sehandler_count: U32 = U32 { bytes: f_sehandler_count_b };
    pos += 4;
    const f_guard_cf_check_function_pointer_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_cf_check_function_pointer: U32 = U32 { bytes: f_guard_cf_check_function_pointer_b };
    pos += 4;
    const f_guard_cf_dispatch_function_pointer_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_cf_dispatch_function_pointer: U32 = U32 { bytes: f_guard_cf_dispatch_function_pointer_b };
    pos += 4;
    const f_guard_cf_function_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_cf_function_table: U32 = U32 { bytes: f_guard_cf_function_table_b };
    pos += 4;
    const f_guard_cf_function_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_cf_function_count: U32 = U32 { bytes: f_guard_cf_function_count_b };
    pos += 4;
    const f_guard_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_flags: U32 = U32 { bytes: f_guard_flags_b };
    pos += 4;
    const f_code_integrity: ImageLoadConfigCodeIntegrity = decodeImageLoadConfigCodeIntegrity(data, pos, endian)?;
    pos += 12;
    const f_guard_address_taken_iat_entry_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_address_taken_iat_entry_table: U32 = U32 { bytes: f_guard_address_taken_iat_entry_table_b };
    pos += 4;
    const f_guard_address_taken_iat_entry_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_address_taken_iat_entry_count: U32 = U32 { bytes: f_guard_address_taken_iat_entry_count_b };
    pos += 4;
    const f_guard_long_jump_target_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_long_jump_target_table: U32 = U32 { bytes: f_guard_long_jump_target_table_b };
    pos += 4;
    const f_guard_long_jump_target_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_long_jump_target_count: U32 = U32 { bytes: f_guard_long_jump_target_count_b };
    pos += 4;
    const f_dynamic_value_reloc_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_dynamic_value_reloc_table: U32 = U32 { bytes: f_dynamic_value_reloc_table_b };
    pos += 4;
    const f_chpe_metadata_pointer_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_chpe_metadata_pointer: U32 = U32 { bytes: f_chpe_metadata_pointer_b };
    pos += 4;
    const f_guard_rf_failure_routine_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_rf_failure_routine: U32 = U32 { bytes: f_guard_rf_failure_routine_b };
    pos += 4;
    const f_guard_rf_failure_routine_function_pointer_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_rf_failure_routine_function_pointer: U32 = U32 { bytes: f_guard_rf_failure_routine_function_pointer_b };
    pos += 4;
    const f_dynamic_value_reloc_table_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_dynamic_value_reloc_table_offset: U32 = U32 { bytes: f_dynamic_value_reloc_table_offset_b };
    pos += 4;
    const f_dynamic_value_reloc_table_section_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_dynamic_value_reloc_table_section: U16 = U16 { bytes: f_dynamic_value_reloc_table_section_b };
    pos += 2;
    const f_reserved2_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_reserved2: U16 = U16 { bytes: f_reserved2_b };
    pos += 2;
    const f_guard_rf_verify_stack_pointer_function_pointer_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_rf_verify_stack_pointer_function_pointer: U32 = U32 { bytes: f_guard_rf_verify_stack_pointer_function_pointer_b };
    pos += 4;
    const f_hot_patch_table_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_hot_patch_table_offset: U32 = U32 { bytes: f_hot_patch_table_offset_b };
    pos += 4;
    const f_reserved3_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved3: U32 = U32 { bytes: f_reserved3_b };
    pos += 4;
    const f_enclave_configuration_pointer_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_enclave_configuration_pointer: U32 = U32 { bytes: f_enclave_configuration_pointer_b };
    pos += 4;
    const f_volatile_metadata_pointer_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_volatile_metadata_pointer: U32 = U32 { bytes: f_volatile_metadata_pointer_b };
    pos += 4;
    return ImageLoadConfigDirectory32 {
        size: f_size,
        time_date_stamp: f_time_date_stamp,
        major_version: f_major_version,
        minor_version: f_minor_version,
        global_flags_clear: f_global_flags_clear,
        global_flags_set: f_global_flags_set,
        critical_section_default_timeout: f_critical_section_default_timeout,
        de_commit_free_block_threshold: f_de_commit_free_block_threshold,
        de_commit_total_free_threshold: f_de_commit_total_free_threshold,
        lock_prefix_table: f_lock_prefix_table,
        maximum_allocation_size: f_maximum_allocation_size,
        virtual_memory_threshold: f_virtual_memory_threshold,
        process_heap_flags: f_process_heap_flags,
        process_affinity_mask: f_process_affinity_mask,
        csd_version: f_csd_version,
        dependent_load_flags: f_dependent_load_flags,
        edit_list: f_edit_list,
        security_cookie: f_security_cookie,
        sehandler_table: f_sehandler_table,
        sehandler_count: f_sehandler_count,
        guard_cf_check_function_pointer: f_guard_cf_check_function_pointer,
        guard_cf_dispatch_function_pointer: f_guard_cf_dispatch_function_pointer,
        guard_cf_function_table: f_guard_cf_function_table,
        guard_cf_function_count: f_guard_cf_function_count,
        guard_flags: f_guard_flags,
        code_integrity: f_code_integrity,
        guard_address_taken_iat_entry_table: f_guard_address_taken_iat_entry_table,
        guard_address_taken_iat_entry_count: f_guard_address_taken_iat_entry_count,
        guard_long_jump_target_table: f_guard_long_jump_target_table,
        guard_long_jump_target_count: f_guard_long_jump_target_count,
        dynamic_value_reloc_table: f_dynamic_value_reloc_table,
        chpe_metadata_pointer: f_chpe_metadata_pointer,
        guard_rf_failure_routine: f_guard_rf_failure_routine,
        guard_rf_failure_routine_function_pointer: f_guard_rf_failure_routine_function_pointer,
        dynamic_value_reloc_table_offset: f_dynamic_value_reloc_table_offset,
        dynamic_value_reloc_table_section: f_dynamic_value_reloc_table_section,
        reserved2: f_reserved2,
        guard_rf_verify_stack_pointer_function_pointer: f_guard_rf_verify_stack_pointer_function_pointer,
        hot_patch_table_offset: f_hot_patch_table_offset,
        reserved3: f_reserved3,
        enclave_configuration_pointer: f_enclave_configuration_pointer,
        volatile_metadata_pointer: f_volatile_metadata_pointer,
    };
}

/// Encode a `ImageLoadConfigDirectory32` (`164` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageLoadConfigDirectory32(out: *SliceWriter, v: ImageLoadConfigDirectory32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.major_version.bytes[0..2])?;
    out.writeBytes(v.minor_version.bytes[0..2])?;
    out.writeBytes(v.global_flags_clear.bytes[0..4])?;
    out.writeBytes(v.global_flags_set.bytes[0..4])?;
    out.writeBytes(v.critical_section_default_timeout.bytes[0..4])?;
    out.writeBytes(v.de_commit_free_block_threshold.bytes[0..4])?;
    out.writeBytes(v.de_commit_total_free_threshold.bytes[0..4])?;
    out.writeBytes(v.lock_prefix_table.bytes[0..4])?;
    out.writeBytes(v.maximum_allocation_size.bytes[0..4])?;
    out.writeBytes(v.virtual_memory_threshold.bytes[0..4])?;
    out.writeBytes(v.process_heap_flags.bytes[0..4])?;
    out.writeBytes(v.process_affinity_mask.bytes[0..4])?;
    out.writeBytes(v.csd_version.bytes[0..2])?;
    out.writeBytes(v.dependent_load_flags.bytes[0..2])?;
    out.writeBytes(v.edit_list.bytes[0..4])?;
    out.writeBytes(v.security_cookie.bytes[0..4])?;
    out.writeBytes(v.sehandler_table.bytes[0..4])?;
    out.writeBytes(v.sehandler_count.bytes[0..4])?;
    out.writeBytes(v.guard_cf_check_function_pointer.bytes[0..4])?;
    out.writeBytes(v.guard_cf_dispatch_function_pointer.bytes[0..4])?;
    out.writeBytes(v.guard_cf_function_table.bytes[0..4])?;
    out.writeBytes(v.guard_cf_function_count.bytes[0..4])?;
    out.writeBytes(v.guard_flags.bytes[0..4])?;
    encodeImageLoadConfigCodeIntegrity(out, v.code_integrity, endian)?;
    out.writeBytes(v.guard_address_taken_iat_entry_table.bytes[0..4])?;
    out.writeBytes(v.guard_address_taken_iat_entry_count.bytes[0..4])?;
    out.writeBytes(v.guard_long_jump_target_table.bytes[0..4])?;
    out.writeBytes(v.guard_long_jump_target_count.bytes[0..4])?;
    out.writeBytes(v.dynamic_value_reloc_table.bytes[0..4])?;
    out.writeBytes(v.chpe_metadata_pointer.bytes[0..4])?;
    out.writeBytes(v.guard_rf_failure_routine.bytes[0..4])?;
    out.writeBytes(v.guard_rf_failure_routine_function_pointer.bytes[0..4])?;
    out.writeBytes(v.dynamic_value_reloc_table_offset.bytes[0..4])?;
    out.writeBytes(v.dynamic_value_reloc_table_section.bytes[0..2])?;
    out.writeBytes(v.reserved2.bytes[0..2])?;
    out.writeBytes(v.guard_rf_verify_stack_pointer_function_pointer.bytes[0..4])?;
    out.writeBytes(v.hot_patch_table_offset.bytes[0..4])?;
    out.writeBytes(v.reserved3.bytes[0..4])?;
    out.writeBytes(v.enclave_configuration_pointer.bytes[0..4])?;
    out.writeBytes(v.volatile_metadata_pointer.bytes[0..4])?;
}

/// Decode a `ImageLoadConfigDirectory64` (`264` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageLoadConfigDirectory64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageLoadConfigDirectory64 {
    if (off + 264 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_major_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_version: U16 = U16 { bytes: f_major_version_b };
    pos += 2;
    const f_minor_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_version: U16 = U16 { bytes: f_minor_version_b };
    pos += 2;
    const f_global_flags_clear_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_global_flags_clear: U32 = U32 { bytes: f_global_flags_clear_b };
    pos += 4;
    const f_global_flags_set_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_global_flags_set: U32 = U32 { bytes: f_global_flags_set_b };
    pos += 4;
    const f_critical_section_default_timeout_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_critical_section_default_timeout: U32 = U32 { bytes: f_critical_section_default_timeout_b };
    pos += 4;
    const f_de_commit_free_block_threshold_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_de_commit_free_block_threshold: U64 = U64 { bytes: f_de_commit_free_block_threshold_b };
    pos += 8;
    const f_de_commit_total_free_threshold_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_de_commit_total_free_threshold: U64 = U64 { bytes: f_de_commit_total_free_threshold_b };
    pos += 8;
    const f_lock_prefix_table_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_lock_prefix_table: U64 = U64 { bytes: f_lock_prefix_table_b };
    pos += 8;
    const f_maximum_allocation_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_maximum_allocation_size: U64 = U64 { bytes: f_maximum_allocation_size_b };
    pos += 8;
    const f_virtual_memory_threshold_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_virtual_memory_threshold: U64 = U64 { bytes: f_virtual_memory_threshold_b };
    pos += 8;
    const f_process_affinity_mask_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_process_affinity_mask: U64 = U64 { bytes: f_process_affinity_mask_b };
    pos += 8;
    const f_process_heap_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_process_heap_flags: U32 = U32 { bytes: f_process_heap_flags_b };
    pos += 4;
    const f_csd_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_csd_version: U16 = U16 { bytes: f_csd_version_b };
    pos += 2;
    const f_dependent_load_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_dependent_load_flags: U16 = U16 { bytes: f_dependent_load_flags_b };
    pos += 2;
    const f_edit_list_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_edit_list: U64 = U64 { bytes: f_edit_list_b };
    pos += 8;
    const f_security_cookie_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_security_cookie: U64 = U64 { bytes: f_security_cookie_b };
    pos += 8;
    const f_sehandler_table_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sehandler_table: U64 = U64 { bytes: f_sehandler_table_b };
    pos += 8;
    const f_sehandler_count_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_sehandler_count: U64 = U64 { bytes: f_sehandler_count_b };
    pos += 8;
    const f_guard_cf_check_function_pointer_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_cf_check_function_pointer: U64 = U64 { bytes: f_guard_cf_check_function_pointer_b };
    pos += 8;
    const f_guard_cf_dispatch_function_pointer_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_cf_dispatch_function_pointer: U64 = U64 { bytes: f_guard_cf_dispatch_function_pointer_b };
    pos += 8;
    const f_guard_cf_function_table_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_cf_function_table: U64 = U64 { bytes: f_guard_cf_function_table_b };
    pos += 8;
    const f_guard_cf_function_count_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_cf_function_count: U64 = U64 { bytes: f_guard_cf_function_count_b };
    pos += 8;
    const f_guard_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_guard_flags: U32 = U32 { bytes: f_guard_flags_b };
    pos += 4;
    const f_code_integrity: ImageLoadConfigCodeIntegrity = decodeImageLoadConfigCodeIntegrity(data, pos, endian)?;
    pos += 12;
    const f_guard_address_taken_iat_entry_table_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_address_taken_iat_entry_table: U64 = U64 { bytes: f_guard_address_taken_iat_entry_table_b };
    pos += 8;
    const f_guard_address_taken_iat_entry_count_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_address_taken_iat_entry_count: U64 = U64 { bytes: f_guard_address_taken_iat_entry_count_b };
    pos += 8;
    const f_guard_long_jump_target_table_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_long_jump_target_table: U64 = U64 { bytes: f_guard_long_jump_target_table_b };
    pos += 8;
    const f_guard_long_jump_target_count_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_long_jump_target_count: U64 = U64 { bytes: f_guard_long_jump_target_count_b };
    pos += 8;
    const f_dynamic_value_reloc_table_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dynamic_value_reloc_table: U64 = U64 { bytes: f_dynamic_value_reloc_table_b };
    pos += 8;
    const f_chpe_metadata_pointer_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_chpe_metadata_pointer: U64 = U64 { bytes: f_chpe_metadata_pointer_b };
    pos += 8;
    const f_guard_rf_failure_routine_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_rf_failure_routine: U64 = U64 { bytes: f_guard_rf_failure_routine_b };
    pos += 8;
    const f_guard_rf_failure_routine_function_pointer_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_rf_failure_routine_function_pointer: U64 = U64 { bytes: f_guard_rf_failure_routine_function_pointer_b };
    pos += 8;
    const f_dynamic_value_reloc_table_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_dynamic_value_reloc_table_offset: U32 = U32 { bytes: f_dynamic_value_reloc_table_offset_b };
    pos += 4;
    const f_dynamic_value_reloc_table_section_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_dynamic_value_reloc_table_section: U16 = U16 { bytes: f_dynamic_value_reloc_table_section_b };
    pos += 2;
    const f_reserved2_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_reserved2: U16 = U16 { bytes: f_reserved2_b };
    pos += 2;
    const f_guard_rf_verify_stack_pointer_function_pointer_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_guard_rf_verify_stack_pointer_function_pointer: U64 = U64 { bytes: f_guard_rf_verify_stack_pointer_function_pointer_b };
    pos += 8;
    const f_hot_patch_table_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_hot_patch_table_offset: U32 = U32 { bytes: f_hot_patch_table_offset_b };
    pos += 4;
    const f_reserved3_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved3: U32 = U32 { bytes: f_reserved3_b };
    pos += 4;
    const f_enclave_configuration_pointer_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_enclave_configuration_pointer: U64 = U64 { bytes: f_enclave_configuration_pointer_b };
    pos += 8;
    const f_volatile_metadata_pointer_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_volatile_metadata_pointer: U64 = U64 { bytes: f_volatile_metadata_pointer_b };
    pos += 8;
    return ImageLoadConfigDirectory64 {
        size: f_size,
        time_date_stamp: f_time_date_stamp,
        major_version: f_major_version,
        minor_version: f_minor_version,
        global_flags_clear: f_global_flags_clear,
        global_flags_set: f_global_flags_set,
        critical_section_default_timeout: f_critical_section_default_timeout,
        de_commit_free_block_threshold: f_de_commit_free_block_threshold,
        de_commit_total_free_threshold: f_de_commit_total_free_threshold,
        lock_prefix_table: f_lock_prefix_table,
        maximum_allocation_size: f_maximum_allocation_size,
        virtual_memory_threshold: f_virtual_memory_threshold,
        process_affinity_mask: f_process_affinity_mask,
        process_heap_flags: f_process_heap_flags,
        csd_version: f_csd_version,
        dependent_load_flags: f_dependent_load_flags,
        edit_list: f_edit_list,
        security_cookie: f_security_cookie,
        sehandler_table: f_sehandler_table,
        sehandler_count: f_sehandler_count,
        guard_cf_check_function_pointer: f_guard_cf_check_function_pointer,
        guard_cf_dispatch_function_pointer: f_guard_cf_dispatch_function_pointer,
        guard_cf_function_table: f_guard_cf_function_table,
        guard_cf_function_count: f_guard_cf_function_count,
        guard_flags: f_guard_flags,
        code_integrity: f_code_integrity,
        guard_address_taken_iat_entry_table: f_guard_address_taken_iat_entry_table,
        guard_address_taken_iat_entry_count: f_guard_address_taken_iat_entry_count,
        guard_long_jump_target_table: f_guard_long_jump_target_table,
        guard_long_jump_target_count: f_guard_long_jump_target_count,
        dynamic_value_reloc_table: f_dynamic_value_reloc_table,
        chpe_metadata_pointer: f_chpe_metadata_pointer,
        guard_rf_failure_routine: f_guard_rf_failure_routine,
        guard_rf_failure_routine_function_pointer: f_guard_rf_failure_routine_function_pointer,
        dynamic_value_reloc_table_offset: f_dynamic_value_reloc_table_offset,
        dynamic_value_reloc_table_section: f_dynamic_value_reloc_table_section,
        reserved2: f_reserved2,
        guard_rf_verify_stack_pointer_function_pointer: f_guard_rf_verify_stack_pointer_function_pointer,
        hot_patch_table_offset: f_hot_patch_table_offset,
        reserved3: f_reserved3,
        enclave_configuration_pointer: f_enclave_configuration_pointer,
        volatile_metadata_pointer: f_volatile_metadata_pointer,
    };
}

/// Encode a `ImageLoadConfigDirectory64` (`264` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageLoadConfigDirectory64(out: *SliceWriter, v: ImageLoadConfigDirectory64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.major_version.bytes[0..2])?;
    out.writeBytes(v.minor_version.bytes[0..2])?;
    out.writeBytes(v.global_flags_clear.bytes[0..4])?;
    out.writeBytes(v.global_flags_set.bytes[0..4])?;
    out.writeBytes(v.critical_section_default_timeout.bytes[0..4])?;
    out.writeBytes(v.de_commit_free_block_threshold.bytes[0..8])?;
    out.writeBytes(v.de_commit_total_free_threshold.bytes[0..8])?;
    out.writeBytes(v.lock_prefix_table.bytes[0..8])?;
    out.writeBytes(v.maximum_allocation_size.bytes[0..8])?;
    out.writeBytes(v.virtual_memory_threshold.bytes[0..8])?;
    out.writeBytes(v.process_affinity_mask.bytes[0..8])?;
    out.writeBytes(v.process_heap_flags.bytes[0..4])?;
    out.writeBytes(v.csd_version.bytes[0..2])?;
    out.writeBytes(v.dependent_load_flags.bytes[0..2])?;
    out.writeBytes(v.edit_list.bytes[0..8])?;
    out.writeBytes(v.security_cookie.bytes[0..8])?;
    out.writeBytes(v.sehandler_table.bytes[0..8])?;
    out.writeBytes(v.sehandler_count.bytes[0..8])?;
    out.writeBytes(v.guard_cf_check_function_pointer.bytes[0..8])?;
    out.writeBytes(v.guard_cf_dispatch_function_pointer.bytes[0..8])?;
    out.writeBytes(v.guard_cf_function_table.bytes[0..8])?;
    out.writeBytes(v.guard_cf_function_count.bytes[0..8])?;
    out.writeBytes(v.guard_flags.bytes[0..4])?;
    encodeImageLoadConfigCodeIntegrity(out, v.code_integrity, endian)?;
    out.writeBytes(v.guard_address_taken_iat_entry_table.bytes[0..8])?;
    out.writeBytes(v.guard_address_taken_iat_entry_count.bytes[0..8])?;
    out.writeBytes(v.guard_long_jump_target_table.bytes[0..8])?;
    out.writeBytes(v.guard_long_jump_target_count.bytes[0..8])?;
    out.writeBytes(v.dynamic_value_reloc_table.bytes[0..8])?;
    out.writeBytes(v.chpe_metadata_pointer.bytes[0..8])?;
    out.writeBytes(v.guard_rf_failure_routine.bytes[0..8])?;
    out.writeBytes(v.guard_rf_failure_routine_function_pointer.bytes[0..8])?;
    out.writeBytes(v.dynamic_value_reloc_table_offset.bytes[0..4])?;
    out.writeBytes(v.dynamic_value_reloc_table_section.bytes[0..2])?;
    out.writeBytes(v.reserved2.bytes[0..2])?;
    out.writeBytes(v.guard_rf_verify_stack_pointer_function_pointer.bytes[0..8])?;
    out.writeBytes(v.hot_patch_table_offset.bytes[0..4])?;
    out.writeBytes(v.reserved3.bytes[0..4])?;
    out.writeBytes(v.enclave_configuration_pointer.bytes[0..8])?;
    out.writeBytes(v.volatile_metadata_pointer.bytes[0..8])?;
}

/// Decode a `ImageHotPatchInfo` (`28` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageHotPatchInfo(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageHotPatchInfo {
    if (off + 28 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_version: U32 = U32 { bytes: f_version_b };
    pos += 4;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_sequence_number_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sequence_number: U32 = U32 { bytes: f_sequence_number_b };
    pos += 4;
    const f_base_image_list_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_image_list: U32 = U32 { bytes: f_base_image_list_b };
    pos += 4;
    const f_base_image_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base_image_count: U32 = U32 { bytes: f_base_image_count_b };
    pos += 4;
    const f_buffer_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_buffer_offset: U32 = U32 { bytes: f_buffer_offset_b };
    pos += 4;
    const f_extra_patch_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_extra_patch_size: U32 = U32 { bytes: f_extra_patch_size_b };
    pos += 4;
    return ImageHotPatchInfo {
        version: f_version,
        size: f_size,
        sequence_number: f_sequence_number,
        base_image_list: f_base_image_list,
        base_image_count: f_base_image_count,
        buffer_offset: f_buffer_offset,
        extra_patch_size: f_extra_patch_size,
    };
}

/// Encode a `ImageHotPatchInfo` (`28` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageHotPatchInfo(out: *SliceWriter, v: ImageHotPatchInfo, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.version.bytes[0..4])?;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.sequence_number.bytes[0..4])?;
    out.writeBytes(v.base_image_list.bytes[0..4])?;
    out.writeBytes(v.base_image_count.bytes[0..4])?;
    out.writeBytes(v.buffer_offset.bytes[0..4])?;
    out.writeBytes(v.extra_patch_size.bytes[0..4])?;
}

/// Decode a `ImageHotPatchBase` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageHotPatchBase(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageHotPatchBase {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_sequence_number_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sequence_number: U32 = U32 { bytes: f_sequence_number_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    const f_original_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_original_time_date_stamp: U32 = U32 { bytes: f_original_time_date_stamp_b };
    pos += 4;
    const f_original_check_sum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_original_check_sum: U32 = U32 { bytes: f_original_check_sum_b };
    pos += 4;
    const f_code_integrity_info_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_code_integrity_info: U32 = U32 { bytes: f_code_integrity_info_b };
    pos += 4;
    const f_code_integrity_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_code_integrity_size: U32 = U32 { bytes: f_code_integrity_size_b };
    pos += 4;
    const f_patch_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_patch_table: U32 = U32 { bytes: f_patch_table_b };
    pos += 4;
    const f_buffer_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_buffer_offset: U32 = U32 { bytes: f_buffer_offset_b };
    pos += 4;
    return ImageHotPatchBase {
        sequence_number: f_sequence_number,
        flags: f_flags,
        original_time_date_stamp: f_original_time_date_stamp,
        original_check_sum: f_original_check_sum,
        code_integrity_info: f_code_integrity_info,
        code_integrity_size: f_code_integrity_size,
        patch_table: f_patch_table,
        buffer_offset: f_buffer_offset,
    };
}

/// Encode a `ImageHotPatchBase` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageHotPatchBase(out: *SliceWriter, v: ImageHotPatchBase, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sequence_number.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.original_time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.original_check_sum.bytes[0..4])?;
    out.writeBytes(v.code_integrity_info.bytes[0..4])?;
    out.writeBytes(v.code_integrity_size.bytes[0..4])?;
    out.writeBytes(v.patch_table.bytes[0..4])?;
    out.writeBytes(v.buffer_offset.bytes[0..4])?;
}

/// Decode a `ImageHotPatchHashes` (`52` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageHotPatchHashes(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageHotPatchHashes {
    if (off + 52 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_sha256: [32]u8 = [0; 32];
    let f_sha256_i: usize = 0;
    while (f_sha256_i < 32) {
        f_sha256[f_sha256_i] = data[pos + f_sha256_i];
        f_sha256_i += 1;
    }
    pos += 32;
    let f_sha1: [20]u8 = [0; 20];
    let f_sha1_i: usize = 0;
    while (f_sha1_i < 20) {
        f_sha1[f_sha1_i] = data[pos + f_sha1_i];
        f_sha1_i += 1;
    }
    pos += 20;
    return ImageHotPatchHashes {
        sha256: f_sha256,
        sha1: f_sha1,
    };
}

/// Encode a `ImageHotPatchHashes` (`52` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageHotPatchHashes(out: *SliceWriter, v: ImageHotPatchHashes, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sha256[0..32])?;
    out.writeBytes(v.sha1[0..20])?;
}

/// Decode a `ImageCeRuntimeFunctionEntry` (`4` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageCeRuntimeFunctionEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageCeRuntimeFunctionEntry {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_func_start_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_func_start: U32 = U32 { bytes: f_func_start_b };
    pos += 4;
    return ImageCeRuntimeFunctionEntry {
        func_start: f_func_start,
    };
}

/// Encode a `ImageCeRuntimeFunctionEntry` (`4` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageCeRuntimeFunctionEntry(out: *SliceWriter, v: ImageCeRuntimeFunctionEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.func_start.bytes[0..4])?;
}

/// Decode a `ImageArmRuntimeFunctionEntry` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageArmRuntimeFunctionEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageArmRuntimeFunctionEntry {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_begin_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_begin_address: U32 = U32 { bytes: f_begin_address_b };
    pos += 4;
    const f_unwind_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_unwind_data: U32 = U32 { bytes: f_unwind_data_b };
    pos += 4;
    return ImageArmRuntimeFunctionEntry {
        begin_address: f_begin_address,
        unwind_data: f_unwind_data,
    };
}

/// Encode a `ImageArmRuntimeFunctionEntry` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageArmRuntimeFunctionEntry(out: *SliceWriter, v: ImageArmRuntimeFunctionEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.begin_address.bytes[0..4])?;
    out.writeBytes(v.unwind_data.bytes[0..4])?;
}

/// Decode a `ImageArm64RuntimeFunctionEntry` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageArm64RuntimeFunctionEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageArm64RuntimeFunctionEntry {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_begin_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_begin_address: U32 = U32 { bytes: f_begin_address_b };
    pos += 4;
    const f_unwind_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_unwind_data: U32 = U32 { bytes: f_unwind_data_b };
    pos += 4;
    return ImageArm64RuntimeFunctionEntry {
        begin_address: f_begin_address,
        unwind_data: f_unwind_data,
    };
}

/// Encode a `ImageArm64RuntimeFunctionEntry` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageArm64RuntimeFunctionEntry(out: *SliceWriter, v: ImageArm64RuntimeFunctionEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.begin_address.bytes[0..4])?;
    out.writeBytes(v.unwind_data.bytes[0..4])?;
}

/// Decode a `ImageAlpha64RuntimeFunctionEntry` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAlpha64RuntimeFunctionEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAlpha64RuntimeFunctionEntry {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_begin_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_begin_address: U64 = U64 { bytes: f_begin_address_b };
    pos += 8;
    const f_end_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_end_address: U64 = U64 { bytes: f_end_address_b };
    pos += 8;
    const f_exception_handler_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_exception_handler: U64 = U64 { bytes: f_exception_handler_b };
    pos += 8;
    const f_handler_data_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_handler_data: U64 = U64 { bytes: f_handler_data_b };
    pos += 8;
    const f_prolog_end_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_prolog_end_address: U64 = U64 { bytes: f_prolog_end_address_b };
    pos += 8;
    return ImageAlpha64RuntimeFunctionEntry {
        begin_address: f_begin_address,
        end_address: f_end_address,
        exception_handler: f_exception_handler,
        handler_data: f_handler_data,
        prolog_end_address: f_prolog_end_address,
    };
}

/// Encode a `ImageAlpha64RuntimeFunctionEntry` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAlpha64RuntimeFunctionEntry(out: *SliceWriter, v: ImageAlpha64RuntimeFunctionEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.begin_address.bytes[0..8])?;
    out.writeBytes(v.end_address.bytes[0..8])?;
    out.writeBytes(v.exception_handler.bytes[0..8])?;
    out.writeBytes(v.handler_data.bytes[0..8])?;
    out.writeBytes(v.prolog_end_address.bytes[0..8])?;
}

/// Decode a `ImageAlphaRuntimeFunctionEntry` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAlphaRuntimeFunctionEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAlphaRuntimeFunctionEntry {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_begin_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_begin_address: U32 = U32 { bytes: f_begin_address_b };
    pos += 4;
    const f_end_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_end_address: U32 = U32 { bytes: f_end_address_b };
    pos += 4;
    const f_exception_handler_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_exception_handler: U32 = U32 { bytes: f_exception_handler_b };
    pos += 4;
    const f_handler_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_handler_data: U32 = U32 { bytes: f_handler_data_b };
    pos += 4;
    const f_prolog_end_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_prolog_end_address: U32 = U32 { bytes: f_prolog_end_address_b };
    pos += 4;
    return ImageAlphaRuntimeFunctionEntry {
        begin_address: f_begin_address,
        end_address: f_end_address,
        exception_handler: f_exception_handler,
        handler_data: f_handler_data,
        prolog_end_address: f_prolog_end_address,
    };
}

/// Encode a `ImageAlphaRuntimeFunctionEntry` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAlphaRuntimeFunctionEntry(out: *SliceWriter, v: ImageAlphaRuntimeFunctionEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.begin_address.bytes[0..4])?;
    out.writeBytes(v.end_address.bytes[0..4])?;
    out.writeBytes(v.exception_handler.bytes[0..4])?;
    out.writeBytes(v.handler_data.bytes[0..4])?;
    out.writeBytes(v.prolog_end_address.bytes[0..4])?;
}

/// Decode a `ImageRuntimeFunctionEntry` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageRuntimeFunctionEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageRuntimeFunctionEntry {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_begin_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_begin_address: U32 = U32 { bytes: f_begin_address_b };
    pos += 4;
    const f_end_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_end_address: U32 = U32 { bytes: f_end_address_b };
    pos += 4;
    const f_unwind_info_address_or_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_unwind_info_address_or_data: U32 = U32 { bytes: f_unwind_info_address_or_data_b };
    pos += 4;
    return ImageRuntimeFunctionEntry {
        begin_address: f_begin_address,
        end_address: f_end_address,
        unwind_info_address_or_data: f_unwind_info_address_or_data,
    };
}

/// Encode a `ImageRuntimeFunctionEntry` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageRuntimeFunctionEntry(out: *SliceWriter, v: ImageRuntimeFunctionEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.begin_address.bytes[0..4])?;
    out.writeBytes(v.end_address.bytes[0..4])?;
    out.writeBytes(v.unwind_info_address_or_data.bytes[0..4])?;
}
