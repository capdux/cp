// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for PE format structures (part 2).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { ImageDosHeader, ImageOs2Header, ImageVxdHeader, MaskedRichHeaderEntry, ImageFileHeader, ImageDataDirectory, ImageOptionalHeader32, ImageRomOptionalHeader, ImageOptionalHeader64, ImageNtHeaders64, ImageNtHeaders32, ImageRomHeaders, Guid, AnonObjectHeader, AnonObjectHeaderV2, AnonObjectHeaderBigobj, ImageSectionHeader, ImageSymbol, ImageSymbolBytes, ImageSymbolEx, ImageSymbolExBytes, ImageAuxSymbolTokenDef, ImageAuxSymbolFunction, ImageAuxSymbolFunctionBeginEnd, ImageAuxSymbolWeak, ImageAuxSymbolSection, ImageAuxSymbolCrc, ImageRelocation, ImageLinenumber, ImageBaseRelocation, ImageArchiveMemberHeader, ImageExportDirectory, ImageImportByName, ImageThunkData64, ImageThunkData32, ImageTlsDirectory64, ImageTlsDirectory32, ImageImportDescriptor, ImageBoundImportDescriptor, ImageBoundForwarderRef, ImageDelayloadDescriptor, ImageResourceDirectory, ImageResourceDirectoryEntry, ImageResourceDirectoryString, ImageResourceDirStringU, ImageResourceDataEntry, ImageLoadConfigCodeIntegrity, ImageDynamicRelocationTable, ImageDynamicRelocation32, ImageDynamicRelocation64, ImageDynamicRelocation32V2, ImageDynamicRelocation64V2, ImagePrologueDynamicRelocationHeader, ImageEpilogueDynamicRelocationHeader, ImageImportControlTransferDynamicRelocation, ImageIndirControlTransferDynamicRelocation, ImageSwitchtableBranchDynamicRelocation, ImageLoadConfigDirectory32, ImageLoadConfigDirectory64, ImageHotPatchInfo, ImageHotPatchBase, ImageHotPatchHashes, ImageCeRuntimeFunctionEntry, ImageArmRuntimeFunctionEntry, ImageArm64RuntimeFunctionEntry, ImageAlpha64RuntimeFunctionEntry, ImageAlphaRuntimeFunctionEntry, ImageRuntimeFunctionEntry, ImageEnclaveConfig32, ImageEnclaveConfig64, ImageEnclaveImport, ImageDebugDirectory, ImageCoffSymbolsHeader, FpoData, ImageDebugMisc, ImageFunctionEntry, ImageFunctionEntry64, ImageSeparateDebugHeader, NonPagedDebugInfo, ImageArchitectureHeader, ImageArchitectureEntry, ImportObjectHeader, ImageCor20Header } from "./pe_struct_1.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `AnonObjectHeader` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeAnonObjectHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!AnonObjectHeader {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_sig1_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_sig1: U16 = U16 { bytes: f_sig1_b };
    pos += 2;
    const f_sig2_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_sig2: U16 = U16 { bytes: f_sig2_b };
    pos += 2;
    const f_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_version: U16 = U16 { bytes: f_version_b };
    pos += 2;
    const f_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_machine: U16 = U16 { bytes: f_machine_b };
    pos += 2;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    let f_class_id: [16]u8 = [0; 16];
    let f_class_id_i: usize = 0;
    while (f_class_id_i < 16) {
        f_class_id[f_class_id_i] = data[pos + f_class_id_i];
        f_class_id_i += 1;
    }
    pos += 16;
    const f_size_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_data: U32 = U32 { bytes: f_size_of_data_b };
    pos += 4;
    return AnonObjectHeader {
        sig1: f_sig1,
        sig2: f_sig2,
        version: f_version,
        machine: f_machine,
        time_date_stamp: f_time_date_stamp,
        class_id: f_class_id,
        size_of_data: f_size_of_data,
    };
}

/// Encode a `AnonObjectHeader` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeAnonObjectHeader(out: *SliceWriter, v: AnonObjectHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sig1.bytes[0..2])?;
    out.writeBytes(v.sig2.bytes[0..2])?;
    out.writeBytes(v.version.bytes[0..2])?;
    out.writeBytes(v.machine.bytes[0..2])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.class_id[0..16])?;
    out.writeBytes(v.size_of_data.bytes[0..4])?;
}

/// Decode a `AnonObjectHeaderV2` (`44` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeAnonObjectHeaderV2(data: []const u8, off: usize, endian: Endianness): ReadObjError!AnonObjectHeaderV2 {
    if (off + 44 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_sig1_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_sig1: U16 = U16 { bytes: f_sig1_b };
    pos += 2;
    const f_sig2_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_sig2: U16 = U16 { bytes: f_sig2_b };
    pos += 2;
    const f_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_version: U16 = U16 { bytes: f_version_b };
    pos += 2;
    const f_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_machine: U16 = U16 { bytes: f_machine_b };
    pos += 2;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    let f_class_id: [16]u8 = [0; 16];
    let f_class_id_i: usize = 0;
    while (f_class_id_i < 16) {
        f_class_id[f_class_id_i] = data[pos + f_class_id_i];
        f_class_id_i += 1;
    }
    pos += 16;
    const f_size_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_data: U32 = U32 { bytes: f_size_of_data_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    const f_meta_data_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_meta_data_size: U32 = U32 { bytes: f_meta_data_size_b };
    pos += 4;
    const f_meta_data_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_meta_data_offset: U32 = U32 { bytes: f_meta_data_offset_b };
    pos += 4;
    return AnonObjectHeaderV2 {
        sig1: f_sig1,
        sig2: f_sig2,
        version: f_version,
        machine: f_machine,
        time_date_stamp: f_time_date_stamp,
        class_id: f_class_id,
        size_of_data: f_size_of_data,
        flags: f_flags,
        meta_data_size: f_meta_data_size,
        meta_data_offset: f_meta_data_offset,
    };
}

/// Encode a `AnonObjectHeaderV2` (`44` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeAnonObjectHeaderV2(out: *SliceWriter, v: AnonObjectHeaderV2, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sig1.bytes[0..2])?;
    out.writeBytes(v.sig2.bytes[0..2])?;
    out.writeBytes(v.version.bytes[0..2])?;
    out.writeBytes(v.machine.bytes[0..2])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.class_id[0..16])?;
    out.writeBytes(v.size_of_data.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.meta_data_size.bytes[0..4])?;
    out.writeBytes(v.meta_data_offset.bytes[0..4])?;
}

/// Decode a `AnonObjectHeaderBigobj` (`50` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeAnonObjectHeaderBigobj(data: []const u8, off: usize, endian: Endianness): ReadObjError!AnonObjectHeaderBigobj {
    if (off + 50 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_sig2_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_sig2: U16 = U16 { bytes: f_sig2_b };
    pos += 2;
    const f_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_version: U16 = U16 { bytes: f_version_b };
    pos += 2;
    const f_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_machine: U16 = U16 { bytes: f_machine_b };
    pos += 2;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    let f_class_id: [16]u8 = [0; 16];
    let f_class_id_i: usize = 0;
    while (f_class_id_i < 16) {
        f_class_id[f_class_id_i] = data[pos + f_class_id_i];
        f_class_id_i += 1;
    }
    pos += 16;
    const f_size_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_data: U32 = U32 { bytes: f_size_of_data_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    const f_meta_data_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_meta_data_size: U32 = U32 { bytes: f_meta_data_size_b };
    pos += 4;
    const f_meta_data_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_meta_data_offset: U32 = U32 { bytes: f_meta_data_offset_b };
    pos += 4;
    const f_pointer_to_symbol_table_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_symbol_table: U32 = U32 { bytes: f_pointer_to_symbol_table_b };
    pos += 4;
    const f_number_of_symbols_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_symbols: U32 = U32 { bytes: f_number_of_symbols_b };
    pos += 4;
    return AnonObjectHeaderBigobj {
        sig2: f_sig2,
        version: f_version,
        machine: f_machine,
        time_date_stamp: f_time_date_stamp,
        class_id: f_class_id,
        size_of_data: f_size_of_data,
        flags: f_flags,
        meta_data_size: f_meta_data_size,
        meta_data_offset: f_meta_data_offset,
        pointer_to_symbol_table: f_pointer_to_symbol_table,
        number_of_symbols: f_number_of_symbols,
    };
}

/// Encode a `AnonObjectHeaderBigobj` (`50` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeAnonObjectHeaderBigobj(out: *SliceWriter, v: AnonObjectHeaderBigobj, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sig2.bytes[0..2])?;
    out.writeBytes(v.version.bytes[0..2])?;
    out.writeBytes(v.machine.bytes[0..2])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.class_id[0..16])?;
    out.writeBytes(v.size_of_data.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.meta_data_size.bytes[0..4])?;
    out.writeBytes(v.meta_data_offset.bytes[0..4])?;
    out.writeBytes(v.pointer_to_symbol_table.bytes[0..4])?;
    out.writeBytes(v.number_of_symbols.bytes[0..4])?;
}

/// Decode a `ImageSectionHeader` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageSectionHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageSectionHeader {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_name: [8]u8 = [0; 8];
    let f_name_i: usize = 0;
    while (f_name_i < 8) {
        f_name[f_name_i] = data[pos + f_name_i];
        f_name_i += 1;
    }
    pos += 8;
    const f_virtual_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_virtual_size: U32 = U32 { bytes: f_virtual_size_b };
    pos += 4;
    const f_virtual_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_virtual_address: U32 = U32 { bytes: f_virtual_address_b };
    pos += 4;
    const f_size_of_raw_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_raw_data: U32 = U32 { bytes: f_size_of_raw_data_b };
    pos += 4;
    const f_pointer_to_raw_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_raw_data: U32 = U32 { bytes: f_pointer_to_raw_data_b };
    pos += 4;
    const f_pointer_to_relocations_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_relocations: U32 = U32 { bytes: f_pointer_to_relocations_b };
    pos += 4;
    const f_pointer_to_linenumbers_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_linenumbers: U32 = U32 { bytes: f_pointer_to_linenumbers_b };
    pos += 4;
    const f_number_of_relocations_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_relocations: U16 = U16 { bytes: f_number_of_relocations_b };
    pos += 2;
    const f_number_of_linenumbers_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_linenumbers: U16 = U16 { bytes: f_number_of_linenumbers_b };
    pos += 2;
    const f_characteristics_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_characteristics: U32 = U32 { bytes: f_characteristics_b };
    pos += 4;
    return ImageSectionHeader {
        name: f_name,
        virtual_size: f_virtual_size,
        virtual_address: f_virtual_address,
        size_of_raw_data: f_size_of_raw_data,
        pointer_to_raw_data: f_pointer_to_raw_data,
        pointer_to_relocations: f_pointer_to_relocations,
        pointer_to_linenumbers: f_pointer_to_linenumbers,
        number_of_relocations: f_number_of_relocations,
        number_of_linenumbers: f_number_of_linenumbers,
        characteristics: f_characteristics,
    };
}

/// Encode a `ImageSectionHeader` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageSectionHeader(out: *SliceWriter, v: ImageSectionHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.name[0..8])?;
    out.writeBytes(v.virtual_size.bytes[0..4])?;
    out.writeBytes(v.virtual_address.bytes[0..4])?;
    out.writeBytes(v.size_of_raw_data.bytes[0..4])?;
    out.writeBytes(v.pointer_to_raw_data.bytes[0..4])?;
    out.writeBytes(v.pointer_to_relocations.bytes[0..4])?;
    out.writeBytes(v.pointer_to_linenumbers.bytes[0..4])?;
    out.writeBytes(v.number_of_relocations.bytes[0..2])?;
    out.writeBytes(v.number_of_linenumbers.bytes[0..2])?;
    out.writeBytes(v.characteristics.bytes[0..4])?;
}

/// Decode a `ImageSymbol` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageSymbol(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageSymbol {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_name: [8]u8 = [0; 8];
    let f_name_i: usize = 0;
    while (f_name_i < 8) {
        f_name[f_name_i] = data[pos + f_name_i];
        f_name_i += 1;
    }
    pos += 8;
    const f_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_value: U32Bytes = U32Bytes { bytes: f_value_b };
    pos += 4;
    const f_section_number_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_section_number: U16Bytes = U16Bytes { bytes: f_section_number_b };
    pos += 2;
    const f_typ_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_typ: U16Bytes = U16Bytes { bytes: f_typ_b };
    pos += 2;
    const f_storage_class: u8 = data[pos];
    pos += 1;
    const f_number_of_aux_symbols: u8 = data[pos];
    pos += 1;
    return ImageSymbol {
        name: f_name,
        value: f_value,
        section_number: f_section_number,
        typ: f_typ,
        storage_class: f_storage_class,
        number_of_aux_symbols: f_number_of_aux_symbols,
    };
}

/// Encode a `ImageSymbol` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageSymbol(out: *SliceWriter, v: ImageSymbol, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.name[0..8])?;
    out.writeBytes(v.value.bytes[0..4])?;
    out.writeBytes(v.section_number.bytes[0..2])?;
    out.writeBytes(v.typ.bytes[0..2])?;
    out.writeU8(v.storage_class)?;
    out.writeU8(v.number_of_aux_symbols)?;
}

/// Decode a `ImageSymbolBytes` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageSymbolBytes(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageSymbolBytes {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_value: [18]u8 = [0; 18];
    let f_value_i: usize = 0;
    while (f_value_i < 18) {
        f_value[f_value_i] = data[pos + f_value_i];
        f_value_i += 1;
    }
    pos += 18;
    return ImageSymbolBytes {
        value: f_value,
    };
}

/// Encode a `ImageSymbolBytes` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageSymbolBytes(out: *SliceWriter, v: ImageSymbolBytes, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value[0..18])?;
}

/// Decode a `ImageSymbolEx` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageSymbolEx(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageSymbolEx {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_name: [8]u8 = [0; 8];
    let f_name_i: usize = 0;
    while (f_name_i < 8) {
        f_name[f_name_i] = data[pos + f_name_i];
        f_name_i += 1;
    }
    pos += 8;
    const f_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_value: U32Bytes = U32Bytes { bytes: f_value_b };
    pos += 4;
    const f_section_number_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_section_number: I32Bytes = I32Bytes { bytes: f_section_number_b };
    pos += 4;
    const f_typ_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_typ: U16Bytes = U16Bytes { bytes: f_typ_b };
    pos += 2;
    const f_storage_class: u8 = data[pos];
    pos += 1;
    const f_number_of_aux_symbols: u8 = data[pos];
    pos += 1;
    return ImageSymbolEx {
        name: f_name,
        value: f_value,
        section_number: f_section_number,
        typ: f_typ,
        storage_class: f_storage_class,
        number_of_aux_symbols: f_number_of_aux_symbols,
    };
}

/// Encode a `ImageSymbolEx` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageSymbolEx(out: *SliceWriter, v: ImageSymbolEx, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.name[0..8])?;
    out.writeBytes(v.value.bytes[0..4])?;
    out.writeBytes(v.section_number.bytes[0..4])?;
    out.writeBytes(v.typ.bytes[0..2])?;
    out.writeU8(v.storage_class)?;
    out.writeU8(v.number_of_aux_symbols)?;
}

/// Decode a `ImageSymbolExBytes` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageSymbolExBytes(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageSymbolExBytes {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_value: [20]u8 = [0; 20];
    let f_value_i: usize = 0;
    while (f_value_i < 20) {
        f_value[f_value_i] = data[pos + f_value_i];
        f_value_i += 1;
    }
    pos += 20;
    return ImageSymbolExBytes {
        value: f_value,
    };
}

/// Encode a `ImageSymbolExBytes` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageSymbolExBytes(out: *SliceWriter, v: ImageSymbolExBytes, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value[0..20])?;
}

/// Decode a `ImageAuxSymbolTokenDef` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAuxSymbolTokenDef(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAuxSymbolTokenDef {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_aux_type: u8 = data[pos];
    pos += 1;
    const f_reserved1: u8 = data[pos];
    pos += 1;
    const f_symbol_table_index_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol_table_index: U32Bytes = U32Bytes { bytes: f_symbol_table_index_b };
    pos += 4;
    let f_reserved2: [12]u8 = [0; 12];
    let f_reserved2_i: usize = 0;
    while (f_reserved2_i < 12) {
        f_reserved2[f_reserved2_i] = data[pos + f_reserved2_i];
        f_reserved2_i += 1;
    }
    pos += 12;
    return ImageAuxSymbolTokenDef {
        aux_type: f_aux_type,
        reserved1: f_reserved1,
        symbol_table_index: f_symbol_table_index,
        reserved2: f_reserved2,
    };
}

/// Encode a `ImageAuxSymbolTokenDef` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAuxSymbolTokenDef(out: *SliceWriter, v: ImageAuxSymbolTokenDef, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeU8(v.aux_type)?;
    out.writeU8(v.reserved1)?;
    out.writeBytes(v.symbol_table_index.bytes[0..4])?;
    out.writeBytes(v.reserved2[0..12])?;
}

/// Decode a `ImageAuxSymbolFunction` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAuxSymbolFunction(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAuxSymbolFunction {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_tag_index_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_tag_index: U32Bytes = U32Bytes { bytes: f_tag_index_b };
    pos += 4;
    const f_total_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_total_size: U32Bytes = U32Bytes { bytes: f_total_size_b };
    pos += 4;
    const f_pointer_to_linenumber_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_linenumber: U32Bytes = U32Bytes { bytes: f_pointer_to_linenumber_b };
    pos += 4;
    const f_pointer_to_next_function_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_next_function: U32Bytes = U32Bytes { bytes: f_pointer_to_next_function_b };
    pos += 4;
    let f_unused: [2]u8 = [0; 2];
    let f_unused_i: usize = 0;
    while (f_unused_i < 2) {
        f_unused[f_unused_i] = data[pos + f_unused_i];
        f_unused_i += 1;
    }
    pos += 2;
    return ImageAuxSymbolFunction {
        tag_index: f_tag_index,
        total_size: f_total_size,
        pointer_to_linenumber: f_pointer_to_linenumber,
        pointer_to_next_function: f_pointer_to_next_function,
        unused: f_unused,
    };
}

/// Encode a `ImageAuxSymbolFunction` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAuxSymbolFunction(out: *SliceWriter, v: ImageAuxSymbolFunction, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.tag_index.bytes[0..4])?;
    out.writeBytes(v.total_size.bytes[0..4])?;
    out.writeBytes(v.pointer_to_linenumber.bytes[0..4])?;
    out.writeBytes(v.pointer_to_next_function.bytes[0..4])?;
    out.writeBytes(v.unused[0..2])?;
}

/// Decode a `ImageAuxSymbolFunctionBeginEnd` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAuxSymbolFunctionBeginEnd(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAuxSymbolFunctionBeginEnd {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_unused1: [4]u8 = [0; 4];
    let f_unused1_i: usize = 0;
    while (f_unused1_i < 4) {
        f_unused1[f_unused1_i] = data[pos + f_unused1_i];
        f_unused1_i += 1;
    }
    pos += 4;
    const f_linenumber_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_linenumber: U16Bytes = U16Bytes { bytes: f_linenumber_b };
    pos += 2;
    let f_unused2: [6]u8 = [0; 6];
    let f_unused2_i: usize = 0;
    while (f_unused2_i < 6) {
        f_unused2[f_unused2_i] = data[pos + f_unused2_i];
        f_unused2_i += 1;
    }
    pos += 6;
    const f_pointer_to_next_function_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_next_function: U32Bytes = U32Bytes { bytes: f_pointer_to_next_function_b };
    pos += 4;
    let f_unused3: [2]u8 = [0; 2];
    let f_unused3_i: usize = 0;
    while (f_unused3_i < 2) {
        f_unused3[f_unused3_i] = data[pos + f_unused3_i];
        f_unused3_i += 1;
    }
    pos += 2;
    return ImageAuxSymbolFunctionBeginEnd {
        unused1: f_unused1,
        linenumber: f_linenumber,
        unused2: f_unused2,
        pointer_to_next_function: f_pointer_to_next_function,
        unused3: f_unused3,
    };
}

/// Encode a `ImageAuxSymbolFunctionBeginEnd` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAuxSymbolFunctionBeginEnd(out: *SliceWriter, v: ImageAuxSymbolFunctionBeginEnd, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.unused1[0..4])?;
    out.writeBytes(v.linenumber.bytes[0..2])?;
    out.writeBytes(v.unused2[0..6])?;
    out.writeBytes(v.pointer_to_next_function.bytes[0..4])?;
    out.writeBytes(v.unused3[0..2])?;
}

/// Decode a `ImageAuxSymbolWeak` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAuxSymbolWeak(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAuxSymbolWeak {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_weak_default_sym_index_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_weak_default_sym_index: U32Bytes = U32Bytes { bytes: f_weak_default_sym_index_b };
    pos += 4;
    const f_weak_search_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_weak_search_type: U32Bytes = U32Bytes { bytes: f_weak_search_type_b };
    pos += 4;
    return ImageAuxSymbolWeak {
        weak_default_sym_index: f_weak_default_sym_index,
        weak_search_type: f_weak_search_type,
    };
}

/// Encode a `ImageAuxSymbolWeak` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAuxSymbolWeak(out: *SliceWriter, v: ImageAuxSymbolWeak, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.weak_default_sym_index.bytes[0..4])?;
    out.writeBytes(v.weak_search_type.bytes[0..4])?;
}

/// Decode a `ImageAuxSymbolSection` (`18` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAuxSymbolSection(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAuxSymbolSection {
    if (off + 18 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_length_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_length: U32Bytes = U32Bytes { bytes: f_length_b };
    pos += 4;
    const f_number_of_relocations_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_relocations: U16Bytes = U16Bytes { bytes: f_number_of_relocations_b };
    pos += 2;
    const f_number_of_linenumbers_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_linenumbers: U16Bytes = U16Bytes { bytes: f_number_of_linenumbers_b };
    pos += 2;
    const f_check_sum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_check_sum: U32Bytes = U32Bytes { bytes: f_check_sum_b };
    pos += 4;
    const f_number_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number: U16Bytes = U16Bytes { bytes: f_number_b };
    pos += 2;
    const f_selection: u8 = data[pos];
    pos += 1;
    const f_reserved: u8 = data[pos];
    pos += 1;
    const f_high_number_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_high_number: U16Bytes = U16Bytes { bytes: f_high_number_b };
    pos += 2;
    return ImageAuxSymbolSection {
        length: f_length,
        number_of_relocations: f_number_of_relocations,
        number_of_linenumbers: f_number_of_linenumbers,
        check_sum: f_check_sum,
        number: f_number,
        selection: f_selection,
        reserved: f_reserved,
        high_number: f_high_number,
    };
}

/// Encode a `ImageAuxSymbolSection` (`18` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAuxSymbolSection(out: *SliceWriter, v: ImageAuxSymbolSection, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.length.bytes[0..4])?;
    out.writeBytes(v.number_of_relocations.bytes[0..2])?;
    out.writeBytes(v.number_of_linenumbers.bytes[0..2])?;
    out.writeBytes(v.check_sum.bytes[0..4])?;
    out.writeBytes(v.number.bytes[0..2])?;
    out.writeU8(v.selection)?;
    out.writeU8(v.reserved)?;
    out.writeBytes(v.high_number.bytes[0..2])?;
}

/// Decode a `ImageAuxSymbolCrc` (`4` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageAuxSymbolCrc(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageAuxSymbolCrc {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_crc_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_crc: U32Bytes = U32Bytes { bytes: f_crc_b };
    pos += 4;
    return ImageAuxSymbolCrc {
        crc: f_crc,
    };
}

/// Encode a `ImageAuxSymbolCrc` (`4` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageAuxSymbolCrc(out: *SliceWriter, v: ImageAuxSymbolCrc, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.crc.bytes[0..4])?;
}

/// Decode a `ImageRelocation` (`10` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageRelocation(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageRelocation {
    if (off + 10 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_virtual_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_virtual_address: U32Bytes = U32Bytes { bytes: f_virtual_address_b };
    pos += 4;
    const f_symbol_table_index_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol_table_index: U32Bytes = U32Bytes { bytes: f_symbol_table_index_b };
    pos += 4;
    const f_typ_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_typ: U16Bytes = U16Bytes { bytes: f_typ_b };
    pos += 2;
    return ImageRelocation {
        virtual_address: f_virtual_address,
        symbol_table_index: f_symbol_table_index,
        typ: f_typ,
    };
}

/// Encode a `ImageRelocation` (`10` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageRelocation(out: *SliceWriter, v: ImageRelocation, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.virtual_address.bytes[0..4])?;
    out.writeBytes(v.symbol_table_index.bytes[0..4])?;
    out.writeBytes(v.typ.bytes[0..2])?;
}

/// Decode a `ImageLinenumber` (`6` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageLinenumber(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageLinenumber {
    if (off + 6 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_symbol_table_index_or_virtual_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_symbol_table_index_or_virtual_address: U32Bytes = U32Bytes { bytes: f_symbol_table_index_or_virtual_address_b };
    pos += 4;
    const f_linenumber_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_linenumber: U16Bytes = U16Bytes { bytes: f_linenumber_b };
    pos += 2;
    return ImageLinenumber {
        symbol_table_index_or_virtual_address: f_symbol_table_index_or_virtual_address,
        linenumber: f_linenumber,
    };
}

/// Encode a `ImageLinenumber` (`6` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageLinenumber(out: *SliceWriter, v: ImageLinenumber, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.symbol_table_index_or_virtual_address.bytes[0..4])?;
    out.writeBytes(v.linenumber.bytes[0..2])?;
}

/// Decode a `ImageBaseRelocation` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageBaseRelocation(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageBaseRelocation {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_virtual_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_virtual_address: U32 = U32 { bytes: f_virtual_address_b };
    pos += 4;
    const f_size_of_block_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_block: U32 = U32 { bytes: f_size_of_block_b };
    pos += 4;
    return ImageBaseRelocation {
        virtual_address: f_virtual_address,
        size_of_block: f_size_of_block,
    };
}

/// Encode a `ImageBaseRelocation` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageBaseRelocation(out: *SliceWriter, v: ImageBaseRelocation, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.virtual_address.bytes[0..4])?;
    out.writeBytes(v.size_of_block.bytes[0..4])?;
}

/// Decode a `ImageArchiveMemberHeader` (`60` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageArchiveMemberHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageArchiveMemberHeader {
    if (off + 60 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_name: [16]u8 = [0; 16];
    let f_name_i: usize = 0;
    while (f_name_i < 16) {
        f_name[f_name_i] = data[pos + f_name_i];
        f_name_i += 1;
    }
    pos += 16;
    let f_date: [12]u8 = [0; 12];
    let f_date_i: usize = 0;
    while (f_date_i < 12) {
        f_date[f_date_i] = data[pos + f_date_i];
        f_date_i += 1;
    }
    pos += 12;
    let f_user_id: [6]u8 = [0; 6];
    let f_user_id_i: usize = 0;
    while (f_user_id_i < 6) {
        f_user_id[f_user_id_i] = data[pos + f_user_id_i];
        f_user_id_i += 1;
    }
    pos += 6;
    let f_group_id: [6]u8 = [0; 6];
    let f_group_id_i: usize = 0;
    while (f_group_id_i < 6) {
        f_group_id[f_group_id_i] = data[pos + f_group_id_i];
        f_group_id_i += 1;
    }
    pos += 6;
    let f_mode: [8]u8 = [0; 8];
    let f_mode_i: usize = 0;
    while (f_mode_i < 8) {
        f_mode[f_mode_i] = data[pos + f_mode_i];
        f_mode_i += 1;
    }
    pos += 8;
    let f_size: [10]u8 = [0; 10];
    let f_size_i: usize = 0;
    while (f_size_i < 10) {
        f_size[f_size_i] = data[pos + f_size_i];
        f_size_i += 1;
    }
    pos += 10;
    let f_end_header: [2]u8 = [0; 2];
    let f_end_header_i: usize = 0;
    while (f_end_header_i < 2) {
        f_end_header[f_end_header_i] = data[pos + f_end_header_i];
        f_end_header_i += 1;
    }
    pos += 2;
    return ImageArchiveMemberHeader {
        name: f_name,
        date: f_date,
        user_id: f_user_id,
        group_id: f_group_id,
        mode: f_mode,
        size: f_size,
        end_header: f_end_header,
    };
}

/// Encode a `ImageArchiveMemberHeader` (`60` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageArchiveMemberHeader(out: *SliceWriter, v: ImageArchiveMemberHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.name[0..16])?;
    out.writeBytes(v.date[0..12])?;
    out.writeBytes(v.user_id[0..6])?;
    out.writeBytes(v.group_id[0..6])?;
    out.writeBytes(v.mode[0..8])?;
    out.writeBytes(v.size[0..10])?;
    out.writeBytes(v.end_header[0..2])?;
}

/// Decode a `ImageExportDirectory` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageExportDirectory(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageExportDirectory {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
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
    const f_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_name: U32 = U32 { bytes: f_name_b };
    pos += 4;
    const f_base_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_base: U32 = U32 { bytes: f_base_b };
    pos += 4;
    const f_number_of_functions_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_functions: U32 = U32 { bytes: f_number_of_functions_b };
    pos += 4;
    const f_number_of_names_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_names: U32 = U32 { bytes: f_number_of_names_b };
    pos += 4;
    const f_address_of_functions_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_functions: U32 = U32 { bytes: f_address_of_functions_b };
    pos += 4;
    const f_address_of_names_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_names: U32 = U32 { bytes: f_address_of_names_b };
    pos += 4;
    const f_address_of_name_ordinals_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_name_ordinals: U32 = U32 { bytes: f_address_of_name_ordinals_b };
    pos += 4;
    return ImageExportDirectory {
        characteristics: f_characteristics,
        time_date_stamp: f_time_date_stamp,
        major_version: f_major_version,
        minor_version: f_minor_version,
        name: f_name,
        base: f_base,
        number_of_functions: f_number_of_functions,
        number_of_names: f_number_of_names,
        address_of_functions: f_address_of_functions,
        address_of_names: f_address_of_names,
        address_of_name_ordinals: f_address_of_name_ordinals,
    };
}

/// Encode a `ImageExportDirectory` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageExportDirectory(out: *SliceWriter, v: ImageExportDirectory, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.characteristics.bytes[0..4])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.major_version.bytes[0..2])?;
    out.writeBytes(v.minor_version.bytes[0..2])?;
    out.writeBytes(v.name.bytes[0..4])?;
    out.writeBytes(v.base.bytes[0..4])?;
    out.writeBytes(v.number_of_functions.bytes[0..4])?;
    out.writeBytes(v.number_of_names.bytes[0..4])?;
    out.writeBytes(v.address_of_functions.bytes[0..4])?;
    out.writeBytes(v.address_of_names.bytes[0..4])?;
    out.writeBytes(v.address_of_name_ordinals.bytes[0..4])?;
}

/// Decode a `ImageImportByName` (`2` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageImportByName(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageImportByName {
    if (off + 2 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_hint_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_hint: U16 = U16 { bytes: f_hint_b };
    pos += 2;
    return ImageImportByName {
        hint: f_hint,
    };
}

/// Encode a `ImageImportByName` (`2` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageImportByName(out: *SliceWriter, v: ImageImportByName, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.hint.bytes[0..2])?;
}

/// Decode a `ImageThunkData64` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageThunkData64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageThunkData64 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_value_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_value: U64 = U64 { bytes: f_value_b };
    pos += 8;
    return ImageThunkData64 {
        value: f_value,
    };
}

/// Encode a `ImageThunkData64` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageThunkData64(out: *SliceWriter, v: ImageThunkData64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value.bytes[0..8])?;
}

/// Decode a `ImageThunkData32` (`4` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageThunkData32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageThunkData32 {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_value_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_value: U32 = U32 { bytes: f_value_b };
    pos += 4;
    return ImageThunkData32 {
        value: f_value,
    };
}

/// Encode a `ImageThunkData32` (`4` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageThunkData32(out: *SliceWriter, v: ImageThunkData32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.value.bytes[0..4])?;
}

/// Decode a `ImageTlsDirectory64` (`40` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageTlsDirectory64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageTlsDirectory64 {
    if (off + 40 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_start_address_of_raw_data_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_start_address_of_raw_data: U64 = U64 { bytes: f_start_address_of_raw_data_b };
    pos += 8;
    const f_end_address_of_raw_data_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_end_address_of_raw_data: U64 = U64 { bytes: f_end_address_of_raw_data_b };
    pos += 8;
    const f_address_of_index_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_address_of_index: U64 = U64 { bytes: f_address_of_index_b };
    pos += 8;
    const f_address_of_call_backs_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_address_of_call_backs: U64 = U64 { bytes: f_address_of_call_backs_b };
    pos += 8;
    const f_size_of_zero_fill_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_zero_fill: U32 = U32 { bytes: f_size_of_zero_fill_b };
    pos += 4;
    const f_characteristics_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_characteristics: U32 = U32 { bytes: f_characteristics_b };
    pos += 4;
    return ImageTlsDirectory64 {
        start_address_of_raw_data: f_start_address_of_raw_data,
        end_address_of_raw_data: f_end_address_of_raw_data,
        address_of_index: f_address_of_index,
        address_of_call_backs: f_address_of_call_backs,
        size_of_zero_fill: f_size_of_zero_fill,
        characteristics: f_characteristics,
    };
}

/// Encode a `ImageTlsDirectory64` (`40` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageTlsDirectory64(out: *SliceWriter, v: ImageTlsDirectory64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.start_address_of_raw_data.bytes[0..8])?;
    out.writeBytes(v.end_address_of_raw_data.bytes[0..8])?;
    out.writeBytes(v.address_of_index.bytes[0..8])?;
    out.writeBytes(v.address_of_call_backs.bytes[0..8])?;
    out.writeBytes(v.size_of_zero_fill.bytes[0..4])?;
    out.writeBytes(v.characteristics.bytes[0..4])?;
}

/// Decode a `ImageTlsDirectory32` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageTlsDirectory32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageTlsDirectory32 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_start_address_of_raw_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_start_address_of_raw_data: U32 = U32 { bytes: f_start_address_of_raw_data_b };
    pos += 4;
    const f_end_address_of_raw_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_end_address_of_raw_data: U32 = U32 { bytes: f_end_address_of_raw_data_b };
    pos += 4;
    const f_address_of_index_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_index: U32 = U32 { bytes: f_address_of_index_b };
    pos += 4;
    const f_address_of_call_backs_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_call_backs: U32 = U32 { bytes: f_address_of_call_backs_b };
    pos += 4;
    const f_size_of_zero_fill_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_zero_fill: U32 = U32 { bytes: f_size_of_zero_fill_b };
    pos += 4;
    const f_characteristics_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_characteristics: U32 = U32 { bytes: f_characteristics_b };
    pos += 4;
    return ImageTlsDirectory32 {
        start_address_of_raw_data: f_start_address_of_raw_data,
        end_address_of_raw_data: f_end_address_of_raw_data,
        address_of_index: f_address_of_index,
        address_of_call_backs: f_address_of_call_backs,
        size_of_zero_fill: f_size_of_zero_fill,
        characteristics: f_characteristics,
    };
}

/// Encode a `ImageTlsDirectory32` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageTlsDirectory32(out: *SliceWriter, v: ImageTlsDirectory32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.start_address_of_raw_data.bytes[0..4])?;
    out.writeBytes(v.end_address_of_raw_data.bytes[0..4])?;
    out.writeBytes(v.address_of_index.bytes[0..4])?;
    out.writeBytes(v.address_of_call_backs.bytes[0..4])?;
    out.writeBytes(v.size_of_zero_fill.bytes[0..4])?;
    out.writeBytes(v.characteristics.bytes[0..4])?;
}

/// Decode a `ImageImportDescriptor` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageImportDescriptor(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageImportDescriptor {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_original_first_thunk_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_original_first_thunk: U32Bytes = U32Bytes { bytes: f_original_first_thunk_b };
    pos += 4;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32Bytes = U32Bytes { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_forwarder_chain_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_forwarder_chain: U32Bytes = U32Bytes { bytes: f_forwarder_chain_b };
    pos += 4;
    const f_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_name: U32Bytes = U32Bytes { bytes: f_name_b };
    pos += 4;
    const f_first_thunk_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_first_thunk: U32Bytes = U32Bytes { bytes: f_first_thunk_b };
    pos += 4;
    return ImageImportDescriptor {
        original_first_thunk: f_original_first_thunk,
        time_date_stamp: f_time_date_stamp,
        forwarder_chain: f_forwarder_chain,
        name: f_name,
        first_thunk: f_first_thunk,
    };
}

/// Encode a `ImageImportDescriptor` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageImportDescriptor(out: *SliceWriter, v: ImageImportDescriptor, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.original_first_thunk.bytes[0..4])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.forwarder_chain.bytes[0..4])?;
    out.writeBytes(v.name.bytes[0..4])?;
    out.writeBytes(v.first_thunk.bytes[0..4])?;
}

/// Decode a `ImageBoundImportDescriptor` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageBoundImportDescriptor(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageBoundImportDescriptor {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_offset_module_name_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_offset_module_name: U16 = U16 { bytes: f_offset_module_name_b };
    pos += 2;
    const f_number_of_module_forwarder_refs_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_number_of_module_forwarder_refs: U16 = U16 { bytes: f_number_of_module_forwarder_refs_b };
    pos += 2;
    return ImageBoundImportDescriptor {
        time_date_stamp: f_time_date_stamp,
        offset_module_name: f_offset_module_name,
        number_of_module_forwarder_refs: f_number_of_module_forwarder_refs,
    };
}

/// Encode a `ImageBoundImportDescriptor` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageBoundImportDescriptor(out: *SliceWriter, v: ImageBoundImportDescriptor, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.offset_module_name.bytes[0..2])?;
    out.writeBytes(v.number_of_module_forwarder_refs.bytes[0..2])?;
}

/// Decode a `ImageBoundForwarderRef` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageBoundForwarderRef(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageBoundForwarderRef {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_offset_module_name_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_offset_module_name: U16 = U16 { bytes: f_offset_module_name_b };
    pos += 2;
    const f_reserved_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_reserved: U16 = U16 { bytes: f_reserved_b };
    pos += 2;
    return ImageBoundForwarderRef {
        time_date_stamp: f_time_date_stamp,
        offset_module_name: f_offset_module_name,
        reserved: f_reserved,
    };
}

/// Encode a `ImageBoundForwarderRef` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageBoundForwarderRef(out: *SliceWriter, v: ImageBoundForwarderRef, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.offset_module_name.bytes[0..2])?;
    out.writeBytes(v.reserved.bytes[0..2])?;
}

/// Decode a `ImageDelayloadDescriptor` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDelayloadDescriptor(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDelayloadDescriptor {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_attributes_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_attributes: U32 = U32 { bytes: f_attributes_b };
    pos += 4;
    const f_dll_name_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_dll_name_rva: U32 = U32 { bytes: f_dll_name_rva_b };
    pos += 4;
    const f_module_handle_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_module_handle_rva: U32 = U32 { bytes: f_module_handle_rva_b };
    pos += 4;
    const f_import_address_table_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_import_address_table_rva: U32 = U32 { bytes: f_import_address_table_rva_b };
    pos += 4;
    const f_import_name_table_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_import_name_table_rva: U32 = U32 { bytes: f_import_name_table_rva_b };
    pos += 4;
    const f_bound_import_address_table_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_bound_import_address_table_rva: U32 = U32 { bytes: f_bound_import_address_table_rva_b };
    pos += 4;
    const f_unload_information_table_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_unload_information_table_rva: U32 = U32 { bytes: f_unload_information_table_rva_b };
    pos += 4;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    return ImageDelayloadDescriptor {
        attributes: f_attributes,
        dll_name_rva: f_dll_name_rva,
        module_handle_rva: f_module_handle_rva,
        import_address_table_rva: f_import_address_table_rva,
        import_name_table_rva: f_import_name_table_rva,
        bound_import_address_table_rva: f_bound_import_address_table_rva,
        unload_information_table_rva: f_unload_information_table_rva,
        time_date_stamp: f_time_date_stamp,
    };
}

/// Encode a `ImageDelayloadDescriptor` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDelayloadDescriptor(out: *SliceWriter, v: ImageDelayloadDescriptor, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.attributes.bytes[0..4])?;
    out.writeBytes(v.dll_name_rva.bytes[0..4])?;
    out.writeBytes(v.module_handle_rva.bytes[0..4])?;
    out.writeBytes(v.import_address_table_rva.bytes[0..4])?;
    out.writeBytes(v.import_name_table_rva.bytes[0..4])?;
    out.writeBytes(v.bound_import_address_table_rva.bytes[0..4])?;
    out.writeBytes(v.unload_information_table_rva.bytes[0..4])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
}
