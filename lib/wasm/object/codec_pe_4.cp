// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for PE format structures (part 4).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { ImageDosHeader, ImageOs2Header, ImageVxdHeader, MaskedRichHeaderEntry, ImageFileHeader, ImageDataDirectory, ImageOptionalHeader32, ImageRomOptionalHeader, ImageOptionalHeader64, ImageNtHeaders64, ImageNtHeaders32, ImageRomHeaders, Guid, AnonObjectHeader, AnonObjectHeaderV2, AnonObjectHeaderBigobj, ImageSectionHeader, ImageSymbol, ImageSymbolBytes, ImageSymbolEx, ImageSymbolExBytes, ImageAuxSymbolTokenDef, ImageAuxSymbolFunction, ImageAuxSymbolFunctionBeginEnd, ImageAuxSymbolWeak, ImageAuxSymbolSection, ImageAuxSymbolCrc, ImageRelocation, ImageLinenumber, ImageBaseRelocation, ImageArchiveMemberHeader, ImageExportDirectory, ImageImportByName, ImageThunkData64, ImageThunkData32, ImageTlsDirectory64, ImageTlsDirectory32, ImageImportDescriptor, ImageBoundImportDescriptor, ImageBoundForwarderRef, ImageDelayloadDescriptor, ImageResourceDirectory, ImageResourceDirectoryEntry, ImageResourceDirectoryString, ImageResourceDirStringU, ImageResourceDataEntry, ImageLoadConfigCodeIntegrity, ImageDynamicRelocationTable, ImageDynamicRelocation32, ImageDynamicRelocation64, ImageDynamicRelocation32V2, ImageDynamicRelocation64V2, ImagePrologueDynamicRelocationHeader, ImageEpilogueDynamicRelocationHeader, ImageImportControlTransferDynamicRelocation, ImageIndirControlTransferDynamicRelocation, ImageSwitchtableBranchDynamicRelocation, ImageLoadConfigDirectory32, ImageLoadConfigDirectory64, ImageHotPatchInfo, ImageHotPatchBase, ImageHotPatchHashes, ImageCeRuntimeFunctionEntry, ImageArmRuntimeFunctionEntry, ImageArm64RuntimeFunctionEntry, ImageAlpha64RuntimeFunctionEntry, ImageAlphaRuntimeFunctionEntry, ImageRuntimeFunctionEntry, ImageEnclaveConfig32, ImageEnclaveConfig64, ImageEnclaveImport, ImageDebugDirectory, ImageCoffSymbolsHeader, FpoData, ImageDebugMisc, ImageFunctionEntry, ImageFunctionEntry64, ImageSeparateDebugHeader, NonPagedDebugInfo, ImageArchitectureHeader, ImageArchitectureEntry, ImportObjectHeader, ImageCor20Header } from "./pe_struct_1.cp";
import { decodeImageDataDirectory, encodeImageDataDirectory } from "./codec_pe_1.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `ImageEnclaveConfig32` (`76` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageEnclaveConfig32(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageEnclaveConfig32 {
    if (off + 76 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_minimum_required_config_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_minimum_required_config_size: U32 = U32 { bytes: f_minimum_required_config_size_b };
    pos += 4;
    const f_policy_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_policy_flags: U32 = U32 { bytes: f_policy_flags_b };
    pos += 4;
    const f_number_of_imports_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_imports: U32 = U32 { bytes: f_number_of_imports_b };
    pos += 4;
    const f_import_list_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_import_list: U32 = U32 { bytes: f_import_list_b };
    pos += 4;
    const f_import_entry_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_import_entry_size: U32 = U32 { bytes: f_import_entry_size_b };
    pos += 4;
    let f_family_id: [16]u8 = [0; 16];
    let f_family_id_i: usize = 0;
    while (f_family_id_i < 16) {
        f_family_id[f_family_id_i] = data[pos + f_family_id_i];
        f_family_id_i += 1;
    }
    pos += 16;
    let f_image_id: [16]u8 = [0; 16];
    let f_image_id_i: usize = 0;
    while (f_image_id_i < 16) {
        f_image_id[f_image_id_i] = data[pos + f_image_id_i];
        f_image_id_i += 1;
    }
    pos += 16;
    const f_image_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_image_version: U32 = U32 { bytes: f_image_version_b };
    pos += 4;
    const f_security_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_security_version: U32 = U32 { bytes: f_security_version_b };
    pos += 4;
    const f_enclave_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_enclave_size: U32 = U32 { bytes: f_enclave_size_b };
    pos += 4;
    const f_number_of_threads_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_threads: U32 = U32 { bytes: f_number_of_threads_b };
    pos += 4;
    const f_enclave_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_enclave_flags: U32 = U32 { bytes: f_enclave_flags_b };
    pos += 4;
    return ImageEnclaveConfig32 {
        size: f_size,
        minimum_required_config_size: f_minimum_required_config_size,
        policy_flags: f_policy_flags,
        number_of_imports: f_number_of_imports,
        import_list: f_import_list,
        import_entry_size: f_import_entry_size,
        family_id: f_family_id,
        image_id: f_image_id,
        image_version: f_image_version,
        security_version: f_security_version,
        enclave_size: f_enclave_size,
        number_of_threads: f_number_of_threads,
        enclave_flags: f_enclave_flags,
    };
}

/// Encode a `ImageEnclaveConfig32` (`76` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageEnclaveConfig32(out: *SliceWriter, v: ImageEnclaveConfig32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.minimum_required_config_size.bytes[0..4])?;
    out.writeBytes(v.policy_flags.bytes[0..4])?;
    out.writeBytes(v.number_of_imports.bytes[0..4])?;
    out.writeBytes(v.import_list.bytes[0..4])?;
    out.writeBytes(v.import_entry_size.bytes[0..4])?;
    out.writeBytes(v.family_id[0..16])?;
    out.writeBytes(v.image_id[0..16])?;
    out.writeBytes(v.image_version.bytes[0..4])?;
    out.writeBytes(v.security_version.bytes[0..4])?;
    out.writeBytes(v.enclave_size.bytes[0..4])?;
    out.writeBytes(v.number_of_threads.bytes[0..4])?;
    out.writeBytes(v.enclave_flags.bytes[0..4])?;
}

/// Decode a `ImageEnclaveConfig64` (`80` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageEnclaveConfig64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageEnclaveConfig64 {
    if (off + 80 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_minimum_required_config_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_minimum_required_config_size: U32 = U32 { bytes: f_minimum_required_config_size_b };
    pos += 4;
    const f_policy_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_policy_flags: U32 = U32 { bytes: f_policy_flags_b };
    pos += 4;
    const f_number_of_imports_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_imports: U32 = U32 { bytes: f_number_of_imports_b };
    pos += 4;
    const f_import_list_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_import_list: U32 = U32 { bytes: f_import_list_b };
    pos += 4;
    const f_import_entry_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_import_entry_size: U32 = U32 { bytes: f_import_entry_size_b };
    pos += 4;
    let f_family_id: [16]u8 = [0; 16];
    let f_family_id_i: usize = 0;
    while (f_family_id_i < 16) {
        f_family_id[f_family_id_i] = data[pos + f_family_id_i];
        f_family_id_i += 1;
    }
    pos += 16;
    let f_image_id: [16]u8 = [0; 16];
    let f_image_id_i: usize = 0;
    while (f_image_id_i < 16) {
        f_image_id[f_image_id_i] = data[pos + f_image_id_i];
        f_image_id_i += 1;
    }
    pos += 16;
    const f_image_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_image_version: U32 = U32 { bytes: f_image_version_b };
    pos += 4;
    const f_security_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_security_version: U32 = U32 { bytes: f_security_version_b };
    pos += 4;
    const f_enclave_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_enclave_size: U64 = U64 { bytes: f_enclave_size_b };
    pos += 8;
    const f_number_of_threads_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_threads: U32 = U32 { bytes: f_number_of_threads_b };
    pos += 4;
    const f_enclave_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_enclave_flags: U32 = U32 { bytes: f_enclave_flags_b };
    pos += 4;
    return ImageEnclaveConfig64 {
        size: f_size,
        minimum_required_config_size: f_minimum_required_config_size,
        policy_flags: f_policy_flags,
        number_of_imports: f_number_of_imports,
        import_list: f_import_list,
        import_entry_size: f_import_entry_size,
        family_id: f_family_id,
        image_id: f_image_id,
        image_version: f_image_version,
        security_version: f_security_version,
        enclave_size: f_enclave_size,
        number_of_threads: f_number_of_threads,
        enclave_flags: f_enclave_flags,
    };
}

/// Encode a `ImageEnclaveConfig64` (`80` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageEnclaveConfig64(out: *SliceWriter, v: ImageEnclaveConfig64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.minimum_required_config_size.bytes[0..4])?;
    out.writeBytes(v.policy_flags.bytes[0..4])?;
    out.writeBytes(v.number_of_imports.bytes[0..4])?;
    out.writeBytes(v.import_list.bytes[0..4])?;
    out.writeBytes(v.import_entry_size.bytes[0..4])?;
    out.writeBytes(v.family_id[0..16])?;
    out.writeBytes(v.image_id[0..16])?;
    out.writeBytes(v.image_version.bytes[0..4])?;
    out.writeBytes(v.security_version.bytes[0..4])?;
    out.writeBytes(v.enclave_size.bytes[0..8])?;
    out.writeBytes(v.number_of_threads.bytes[0..4])?;
    out.writeBytes(v.enclave_flags.bytes[0..4])?;
}

/// Decode a `ImageEnclaveImport` (`80` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageEnclaveImport(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageEnclaveImport {
    if (off + 80 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_match_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_match_type: U32 = U32 { bytes: f_match_type_b };
    pos += 4;
    const f_minimum_security_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_minimum_security_version: U32 = U32 { bytes: f_minimum_security_version_b };
    pos += 4;
    let f_unique_or_author_id: [32]u8 = [0; 32];
    let f_unique_or_author_id_i: usize = 0;
    while (f_unique_or_author_id_i < 32) {
        f_unique_or_author_id[f_unique_or_author_id_i] = data[pos + f_unique_or_author_id_i];
        f_unique_or_author_id_i += 1;
    }
    pos += 32;
    let f_family_id: [16]u8 = [0; 16];
    let f_family_id_i: usize = 0;
    while (f_family_id_i < 16) {
        f_family_id[f_family_id_i] = data[pos + f_family_id_i];
        f_family_id_i += 1;
    }
    pos += 16;
    let f_image_id: [16]u8 = [0; 16];
    let f_image_id_i: usize = 0;
    while (f_image_id_i < 16) {
        f_image_id[f_image_id_i] = data[pos + f_image_id_i];
        f_image_id_i += 1;
    }
    pos += 16;
    const f_import_name_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_import_name: U32 = U32 { bytes: f_import_name_b };
    pos += 4;
    const f_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved: U32 = U32 { bytes: f_reserved_b };
    pos += 4;
    return ImageEnclaveImport {
        match_type: f_match_type,
        minimum_security_version: f_minimum_security_version,
        unique_or_author_id: f_unique_or_author_id,
        family_id: f_family_id,
        image_id: f_image_id,
        import_name: f_import_name,
        reserved: f_reserved,
    };
}

/// Encode a `ImageEnclaveImport` (`80` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageEnclaveImport(out: *SliceWriter, v: ImageEnclaveImport, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.match_type.bytes[0..4])?;
    out.writeBytes(v.minimum_security_version.bytes[0..4])?;
    out.writeBytes(v.unique_or_author_id[0..32])?;
    out.writeBytes(v.family_id[0..16])?;
    out.writeBytes(v.image_id[0..16])?;
    out.writeBytes(v.import_name.bytes[0..4])?;
    out.writeBytes(v.reserved.bytes[0..4])?;
}

/// Decode a `ImageDebugDirectory` (`28` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDebugDirectory(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDebugDirectory {
    if (off + 28 > data.len) { return ReadObjError.UnexpectedEof; }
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
    const f_typ_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_typ: U32 = U32 { bytes: f_typ_b };
    pos += 4;
    const f_size_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_data: U32 = U32 { bytes: f_size_of_data_b };
    pos += 4;
    const f_address_of_raw_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_address_of_raw_data: U32 = U32 { bytes: f_address_of_raw_data_b };
    pos += 4;
    const f_pointer_to_raw_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pointer_to_raw_data: U32 = U32 { bytes: f_pointer_to_raw_data_b };
    pos += 4;
    return ImageDebugDirectory {
        characteristics: f_characteristics,
        time_date_stamp: f_time_date_stamp,
        major_version: f_major_version,
        minor_version: f_minor_version,
        typ: f_typ,
        size_of_data: f_size_of_data,
        address_of_raw_data: f_address_of_raw_data,
        pointer_to_raw_data: f_pointer_to_raw_data,
    };
}

/// Encode a `ImageDebugDirectory` (`28` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDebugDirectory(out: *SliceWriter, v: ImageDebugDirectory, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.characteristics.bytes[0..4])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.major_version.bytes[0..2])?;
    out.writeBytes(v.minor_version.bytes[0..2])?;
    out.writeBytes(v.typ.bytes[0..4])?;
    out.writeBytes(v.size_of_data.bytes[0..4])?;
    out.writeBytes(v.address_of_raw_data.bytes[0..4])?;
    out.writeBytes(v.pointer_to_raw_data.bytes[0..4])?;
}

/// Decode a `ImageCoffSymbolsHeader` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageCoffSymbolsHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageCoffSymbolsHeader {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_number_of_symbols_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_symbols: U32 = U32 { bytes: f_number_of_symbols_b };
    pos += 4;
    const f_lva_to_first_symbol_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_lva_to_first_symbol: U32 = U32 { bytes: f_lva_to_first_symbol_b };
    pos += 4;
    const f_number_of_linenumbers_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_linenumbers: U32 = U32 { bytes: f_number_of_linenumbers_b };
    pos += 4;
    const f_lva_to_first_linenumber_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_lva_to_first_linenumber: U32 = U32 { bytes: f_lva_to_first_linenumber_b };
    pos += 4;
    const f_rva_to_first_byte_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_rva_to_first_byte_of_code: U32 = U32 { bytes: f_rva_to_first_byte_of_code_b };
    pos += 4;
    const f_rva_to_last_byte_of_code_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_rva_to_last_byte_of_code: U32 = U32 { bytes: f_rva_to_last_byte_of_code_b };
    pos += 4;
    const f_rva_to_first_byte_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_rva_to_first_byte_of_data: U32 = U32 { bytes: f_rva_to_first_byte_of_data_b };
    pos += 4;
    const f_rva_to_last_byte_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_rva_to_last_byte_of_data: U32 = U32 { bytes: f_rva_to_last_byte_of_data_b };
    pos += 4;
    return ImageCoffSymbolsHeader {
        number_of_symbols: f_number_of_symbols,
        lva_to_first_symbol: f_lva_to_first_symbol,
        number_of_linenumbers: f_number_of_linenumbers,
        lva_to_first_linenumber: f_lva_to_first_linenumber,
        rva_to_first_byte_of_code: f_rva_to_first_byte_of_code,
        rva_to_last_byte_of_code: f_rva_to_last_byte_of_code,
        rva_to_first_byte_of_data: f_rva_to_first_byte_of_data,
        rva_to_last_byte_of_data: f_rva_to_last_byte_of_data,
    };
}

/// Encode a `ImageCoffSymbolsHeader` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageCoffSymbolsHeader(out: *SliceWriter, v: ImageCoffSymbolsHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.number_of_symbols.bytes[0..4])?;
    out.writeBytes(v.lva_to_first_symbol.bytes[0..4])?;
    out.writeBytes(v.number_of_linenumbers.bytes[0..4])?;
    out.writeBytes(v.lva_to_first_linenumber.bytes[0..4])?;
    out.writeBytes(v.rva_to_first_byte_of_code.bytes[0..4])?;
    out.writeBytes(v.rva_to_last_byte_of_code.bytes[0..4])?;
    out.writeBytes(v.rva_to_first_byte_of_data.bytes[0..4])?;
    out.writeBytes(v.rva_to_last_byte_of_data.bytes[0..4])?;
}

/// Decode a `FpoData` (`14` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeFpoData(data: []const u8, off: usize, endian: Endianness): ReadObjError!FpoData {
    if (off + 14 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_ul_off_start_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ul_off_start: U32 = U32 { bytes: f_ul_off_start_b };
    pos += 4;
    const f_cb_proc_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cb_proc_size: U32 = U32 { bytes: f_cb_proc_size_b };
    pos += 4;
    const f_cdw_locals_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cdw_locals: U32 = U32 { bytes: f_cdw_locals_b };
    pos += 4;
    const f_cdw_params_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_cdw_params: U16 = U16 { bytes: f_cdw_params_b };
    pos += 2;
    return FpoData {
        ul_off_start: f_ul_off_start,
        cb_proc_size: f_cb_proc_size,
        cdw_locals: f_cdw_locals,
        cdw_params: f_cdw_params,
    };
}

/// Encode a `FpoData` (`14` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeFpoData(out: *SliceWriter, v: FpoData, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.ul_off_start.bytes[0..4])?;
    out.writeBytes(v.cb_proc_size.bytes[0..4])?;
    out.writeBytes(v.cdw_locals.bytes[0..4])?;
    out.writeBytes(v.cdw_params.bytes[0..2])?;
}

/// Decode a `ImageDebugMisc` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageDebugMisc(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageDebugMisc {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_data_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_data_type: U32 = U32 { bytes: f_data_type_b };
    pos += 4;
    const f_length_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_length: U32 = U32 { bytes: f_length_b };
    pos += 4;
    const f_unicode: u8 = data[pos];
    pos += 1;
    let f_reserved: [3]u8 = [0; 3];
    let f_reserved_i: usize = 0;
    while (f_reserved_i < 3) {
        f_reserved[f_reserved_i] = data[pos + f_reserved_i];
        f_reserved_i += 1;
    }
    pos += 3;
    return ImageDebugMisc {
        data_type: f_data_type,
        length: f_length,
        unicode: f_unicode,
        reserved: f_reserved,
    };
}

/// Encode a `ImageDebugMisc` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageDebugMisc(out: *SliceWriter, v: ImageDebugMisc, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.data_type.bytes[0..4])?;
    out.writeBytes(v.length.bytes[0..4])?;
    out.writeU8(v.unicode)?;
    out.writeBytes(v.reserved[0..3])?;
}

/// Decode a `ImageFunctionEntry` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageFunctionEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageFunctionEntry {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_starting_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_starting_address: U32 = U32 { bytes: f_starting_address_b };
    pos += 4;
    const f_ending_address_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ending_address: U32 = U32 { bytes: f_ending_address_b };
    pos += 4;
    const f_end_of_prologue_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_end_of_prologue: U32 = U32 { bytes: f_end_of_prologue_b };
    pos += 4;
    return ImageFunctionEntry {
        starting_address: f_starting_address,
        ending_address: f_ending_address,
        end_of_prologue: f_end_of_prologue,
    };
}

/// Encode a `ImageFunctionEntry` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageFunctionEntry(out: *SliceWriter, v: ImageFunctionEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.starting_address.bytes[0..4])?;
    out.writeBytes(v.ending_address.bytes[0..4])?;
    out.writeBytes(v.end_of_prologue.bytes[0..4])?;
}

/// Decode a `ImageFunctionEntry64` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageFunctionEntry64(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageFunctionEntry64 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_starting_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_starting_address: U64 = U64 { bytes: f_starting_address_b };
    pos += 8;
    const f_ending_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_ending_address: U64 = U64 { bytes: f_ending_address_b };
    pos += 8;
    const f_end_of_prologue_or_unwind_info_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_end_of_prologue_or_unwind_info_address: U64 = U64 { bytes: f_end_of_prologue_or_unwind_info_address_b };
    pos += 8;
    return ImageFunctionEntry64 {
        starting_address: f_starting_address,
        ending_address: f_ending_address,
        end_of_prologue_or_unwind_info_address: f_end_of_prologue_or_unwind_info_address,
    };
}

/// Encode a `ImageFunctionEntry64` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageFunctionEntry64(out: *SliceWriter, v: ImageFunctionEntry64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.starting_address.bytes[0..8])?;
    out.writeBytes(v.ending_address.bytes[0..8])?;
    out.writeBytes(v.end_of_prologue_or_unwind_info_address.bytes[0..8])?;
}

/// Decode a `ImageSeparateDebugHeader` (`48` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageSeparateDebugHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageSeparateDebugHeader {
    if (off + 48 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_signature_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_signature: U16 = U16 { bytes: f_signature_b };
    pos += 2;
    const f_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_flags: U16 = U16 { bytes: f_flags_b };
    pos += 2;
    const f_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_machine: U16 = U16 { bytes: f_machine_b };
    pos += 2;
    const f_characteristics_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_characteristics: U16 = U16 { bytes: f_characteristics_b };
    pos += 2;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_check_sum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_check_sum: U32 = U32 { bytes: f_check_sum_b };
    pos += 4;
    const f_image_base_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_image_base: U32 = U32 { bytes: f_image_base_b };
    pos += 4;
    const f_size_of_image_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_image: U32 = U32 { bytes: f_size_of_image_b };
    pos += 4;
    const f_number_of_sections_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_number_of_sections: U32 = U32 { bytes: f_number_of_sections_b };
    pos += 4;
    const f_exported_names_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_exported_names_size: U32 = U32 { bytes: f_exported_names_size_b };
    pos += 4;
    const f_debug_directory_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_debug_directory_size: U32 = U32 { bytes: f_debug_directory_size_b };
    pos += 4;
    const f_section_alignment_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_section_alignment: U32 = U32 { bytes: f_section_alignment_b };
    pos += 4;
    let f_reserved: [2]U32 = [U32 { bytes: [0, 0, 0, 0] }; 2];
    let f_reserved_i: usize = 0;
    while (f_reserved_i < 2) {
        const f_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
        f_reserved[f_reserved_i] = U32 { bytes: f_reserved_b };
        pos += 4;
        f_reserved_i += 1;
    }
    return ImageSeparateDebugHeader {
        signature: f_signature,
        flags: f_flags,
        machine: f_machine,
        characteristics: f_characteristics,
        time_date_stamp: f_time_date_stamp,
        check_sum: f_check_sum,
        image_base: f_image_base,
        size_of_image: f_size_of_image,
        number_of_sections: f_number_of_sections,
        exported_names_size: f_exported_names_size,
        debug_directory_size: f_debug_directory_size,
        section_alignment: f_section_alignment,
        reserved: f_reserved,
    };
}

/// Encode a `ImageSeparateDebugHeader` (`48` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageSeparateDebugHeader(out: *SliceWriter, v: ImageSeparateDebugHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.signature.bytes[0..2])?;
    out.writeBytes(v.flags.bytes[0..2])?;
    out.writeBytes(v.machine.bytes[0..2])?;
    out.writeBytes(v.characteristics.bytes[0..2])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.check_sum.bytes[0..4])?;
    out.writeBytes(v.image_base.bytes[0..4])?;
    out.writeBytes(v.size_of_image.bytes[0..4])?;
    out.writeBytes(v.number_of_sections.bytes[0..4])?;
    out.writeBytes(v.exported_names_size.bytes[0..4])?;
    out.writeBytes(v.debug_directory_size.bytes[0..4])?;
    out.writeBytes(v.section_alignment.bytes[0..4])?;
    let e_reserved_i: usize = 0;
    while (e_reserved_i < 2) {
        out.writeBytes(v.reserved[e_reserved_i].bytes[0..4])?;
        e_reserved_i += 1;
    }
}

/// Decode a `NonPagedDebugInfo` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeNonPagedDebugInfo(data: []const u8, off: usize, endian: Endianness): ReadObjError!NonPagedDebugInfo {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_signature_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_signature: U16 = U16 { bytes: f_signature_b };
    pos += 2;
    const f_flags_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_flags: U16 = U16 { bytes: f_flags_b };
    pos += 2;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_machine_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_machine: U16 = U16 { bytes: f_machine_b };
    pos += 2;
    const f_characteristics_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_characteristics: U16 = U16 { bytes: f_characteristics_b };
    pos += 2;
    const f_time_date_stamp_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_time_date_stamp: U32 = U32 { bytes: f_time_date_stamp_b };
    pos += 4;
    const f_check_sum_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_check_sum: U32 = U32 { bytes: f_check_sum_b };
    pos += 4;
    const f_size_of_image_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_image: U32 = U32 { bytes: f_size_of_image_b };
    pos += 4;
    const f_image_base_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_image_base: U64 = U64 { bytes: f_image_base_b };
    pos += 8;
    return NonPagedDebugInfo {
        signature: f_signature,
        flags: f_flags,
        size: f_size,
        machine: f_machine,
        characteristics: f_characteristics,
        time_date_stamp: f_time_date_stamp,
        check_sum: f_check_sum,
        size_of_image: f_size_of_image,
        image_base: f_image_base,
    };
}

/// Encode a `NonPagedDebugInfo` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeNonPagedDebugInfo(out: *SliceWriter, v: NonPagedDebugInfo, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.signature.bytes[0..2])?;
    out.writeBytes(v.flags.bytes[0..2])?;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.machine.bytes[0..2])?;
    out.writeBytes(v.characteristics.bytes[0..2])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.check_sum.bytes[0..4])?;
    out.writeBytes(v.size_of_image.bytes[0..4])?;
    out.writeBytes(v.image_base.bytes[0..8])?;
}

/// Decode a `ImageArchitectureHeader` (`1` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageArchitectureHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageArchitectureHeader {
    if (off + 1 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    return ImageArchitectureHeader {
    };
}

/// Encode a `ImageArchitectureHeader` (`1` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageArchitectureHeader(out: *SliceWriter, v: ImageArchitectureHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
}

/// Decode a `ImageArchitectureEntry` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageArchitectureEntry(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageArchitectureEntry {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_fixup_inst_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_fixup_inst_rva: U32 = U32 { bytes: f_fixup_inst_rva_b };
    pos += 4;
    const f_new_inst_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_new_inst: U32 = U32 { bytes: f_new_inst_b };
    pos += 4;
    return ImageArchitectureEntry {
        fixup_inst_rva: f_fixup_inst_rva,
        new_inst: f_new_inst,
    };
}

/// Encode a `ImageArchitectureEntry` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageArchitectureEntry(out: *SliceWriter, v: ImageArchitectureEntry, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.fixup_inst_rva.bytes[0..4])?;
    out.writeBytes(v.new_inst.bytes[0..4])?;
}

/// Decode a `ImportObjectHeader` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImportObjectHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImportObjectHeader {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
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
    const f_size_of_data_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size_of_data: U32 = U32 { bytes: f_size_of_data_b };
    pos += 4;
    const f_ordinal_or_hint_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_ordinal_or_hint: U16 = U16 { bytes: f_ordinal_or_hint_b };
    pos += 2;
    const f_name_type_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_name_type: U16 = U16 { bytes: f_name_type_b };
    pos += 2;
    return ImportObjectHeader {
        sig1: f_sig1,
        sig2: f_sig2,
        version: f_version,
        machine: f_machine,
        time_date_stamp: f_time_date_stamp,
        size_of_data: f_size_of_data,
        ordinal_or_hint: f_ordinal_or_hint,
        name_type: f_name_type,
    };
}

/// Encode a `ImportObjectHeader` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImportObjectHeader(out: *SliceWriter, v: ImportObjectHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sig1.bytes[0..2])?;
    out.writeBytes(v.sig2.bytes[0..2])?;
    out.writeBytes(v.version.bytes[0..2])?;
    out.writeBytes(v.machine.bytes[0..2])?;
    out.writeBytes(v.time_date_stamp.bytes[0..4])?;
    out.writeBytes(v.size_of_data.bytes[0..4])?;
    out.writeBytes(v.ordinal_or_hint.bytes[0..2])?;
    out.writeBytes(v.name_type.bytes[0..2])?;
}

/// Decode a `ImageCor20Header` (`72` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeImageCor20Header(data: []const u8, off: usize, endian: Endianness): ReadObjError!ImageCor20Header {
    if (off + 72 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cb_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cb: U32 = U32 { bytes: f_cb_b };
    pos += 4;
    const f_major_runtime_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_major_runtime_version: U16 = U16 { bytes: f_major_runtime_version_b };
    pos += 2;
    const f_minor_runtime_version_b: [2]u8 = [data[pos + 0], data[pos + 1]];
    const f_minor_runtime_version: U16 = U16 { bytes: f_minor_runtime_version_b };
    pos += 2;
    const f_meta_data: ImageDataDirectory = decodeImageDataDirectory(data, pos, endian)?;
    pos += 8;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    const f_entry_point_token_or_rva_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_entry_point_token_or_rva: U32 = U32 { bytes: f_entry_point_token_or_rva_b };
    pos += 4;
    const f_resources: ImageDataDirectory = decodeImageDataDirectory(data, pos, endian)?;
    pos += 8;
    const f_strong_name_signature: ImageDataDirectory = decodeImageDataDirectory(data, pos, endian)?;
    pos += 8;
    const f_code_manager_table: ImageDataDirectory = decodeImageDataDirectory(data, pos, endian)?;
    pos += 8;
    const f_vtable_fixups: ImageDataDirectory = decodeImageDataDirectory(data, pos, endian)?;
    pos += 8;
    const f_export_address_table_jumps: ImageDataDirectory = decodeImageDataDirectory(data, pos, endian)?;
    pos += 8;
    const f_managed_native_header: ImageDataDirectory = decodeImageDataDirectory(data, pos, endian)?;
    pos += 8;
    return ImageCor20Header {
        cb: f_cb,
        major_runtime_version: f_major_runtime_version,
        minor_runtime_version: f_minor_runtime_version,
        meta_data: f_meta_data,
        flags: f_flags,
        entry_point_token_or_rva: f_entry_point_token_or_rva,
        resources: f_resources,
        strong_name_signature: f_strong_name_signature,
        code_manager_table: f_code_manager_table,
        vtable_fixups: f_vtable_fixups,
        export_address_table_jumps: f_export_address_table_jumps,
        managed_native_header: f_managed_native_header,
    };
}

/// Encode a `ImageCor20Header` (`72` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeImageCor20Header(out: *SliceWriter, v: ImageCor20Header, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cb.bytes[0..4])?;
    out.writeBytes(v.major_runtime_version.bytes[0..2])?;
    out.writeBytes(v.minor_runtime_version.bytes[0..2])?;
    encodeImageDataDirectory(out, v.meta_data, endian)?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.entry_point_token_or_rva.bytes[0..4])?;
    encodeImageDataDirectory(out, v.resources, endian)?;
    encodeImageDataDirectory(out, v.strong_name_signature, endian)?;
    encodeImageDataDirectory(out, v.code_manager_table, endian)?;
    encodeImageDataDirectory(out, v.vtable_fixups, endian)?;
    encodeImageDataDirectory(out, v.export_address_table_jumps, endian)?;
    encodeImageDataDirectory(out, v.managed_native_header, endian)?;
}
