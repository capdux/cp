// Source: crates.io/object (https://github.com/gimli-rs/object)
// Safe binary decode/encode codecs for MACHO format structures (part 1).

import { Endianness } from "./common.cp";
import { U16, U32, U64, I16, I32, I64, U16Bytes, U32Bytes, U64Bytes, I16Bytes, I32Bytes, I64Bytes } from "./endian.cp";
import { ReadObjError } from "./read/mod.cp";
import { SliceWriter, WriteObjError } from "./write/mod.cp";
import { DyldCacheHeader, DyldCacheMappingInfo, DyldCacheMappingAndSlideInfo, DyldCacheImageInfo, DyldCacheSlideInfo2, DyldCacheSlideInfo3, DyldCacheSlidePointer3, DyldCacheSlideInfo5, DyldCacheSlidePointer5, DyldSubCacheEntryV1, DyldSubCacheEntryV2, FatHeader, FatArch32, FatArch64, MachHeader32, MachHeader64, MachOLoadCommand, MachOLcStr, MachOSegmentCommand32, MachOSegmentCommand64, MachOSection32, MachOSection64, MachOFvmlib, MachOFvmlibCommand, MachODylib, MachODylibCommand, MachOSubFrameworkCommand, MachOSubClientCommand, MachOSubUmbrellaCommand, MachOSubLibraryCommand, MachOPreboundDylibCommand, MachODylinkerCommand, MachOThreadCommand, MachORoutinesCommand32, MachORoutinesCommand64, MachOSymtabCommand, MachODysymtabCommand, MachODylibTableOfContents, MachODylibModule32, MachODylibModule64, MachODylibReference, MachOTwolevelHintsCommand, MachOTwolevelHint, MachOPrebindCksumCommand, MachOUuidCommand, MachORpathCommand, MachOLinkeditDataCommand, MachOFilesetEntryCommand, MachOEncryptionInfoCommand32, MachOEncryptionInfoCommand64, MachOVersionMinCommand, MachOBuildVersionCommand, MachOBuildToolVersion, DyldInfoCommand, MachOLinkerOptionCommand, MachOSymsegCommand, MachOIdentCommand, MachOFvmfileCommand, MachOEntryPointCommand, MachOSourceVersionCommand, MachODataInCodeEntry, MachONoteCommand, MachONlist32, MachONlist64, MachORelocation, MachORelocationInfo, MachOScatteredRelocationInfo } from "./macho_struct_1.cp";

const FEATURE_OBJECT_CODEC: bool = true;

/// Decode a `DyldCacheHeader` (`508` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheHeader {
    if (off + 508 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_magic: [16]u8 = [0; 16];
    let f_magic_i: usize = 0;
    while (f_magic_i < 16) {
        f_magic[f_magic_i] = data[pos + f_magic_i];
        f_magic_i += 1;
    }
    pos += 16;
    const f_mapping_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_mapping_offset: U32 = U32 { bytes: f_mapping_offset_b };
    pos += 4;
    const f_mapping_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_mapping_count: U32 = U32 { bytes: f_mapping_count_b };
    pos += 4;
    const f_images_offset_old_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_images_offset_old: U32 = U32 { bytes: f_images_offset_old_b };
    pos += 4;
    const f_images_count_old_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_images_count_old: U32 = U32 { bytes: f_images_count_old_b };
    pos += 4;
    const f_dyld_base_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dyld_base_address: U64 = U64 { bytes: f_dyld_base_address_b };
    pos += 8;
    const f_code_signature_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_code_signature_offset: U64 = U64 { bytes: f_code_signature_offset_b };
    pos += 8;
    const f_code_signature_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_code_signature_size: U64 = U64 { bytes: f_code_signature_size_b };
    pos += 8;
    const f_slide_info_offset_unused_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_slide_info_offset_unused: U64 = U64 { bytes: f_slide_info_offset_unused_b };
    pos += 8;
    const f_slide_info_size_unused_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_slide_info_size_unused: U64 = U64 { bytes: f_slide_info_size_unused_b };
    pos += 8;
    const f_local_symbols_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_local_symbols_offset: U64 = U64 { bytes: f_local_symbols_offset_b };
    pos += 8;
    const f_local_symbols_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_local_symbols_size: U64 = U64 { bytes: f_local_symbols_size_b };
    pos += 8;
    let f_uuid: [16]u8 = [0; 16];
    let f_uuid_i: usize = 0;
    while (f_uuid_i < 16) {
        f_uuid[f_uuid_i] = data[pos + f_uuid_i];
        f_uuid_i += 1;
    }
    pos += 16;
    const f_cache_type_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_cache_type: U64 = U64 { bytes: f_cache_type_b };
    pos += 8;
    const f_branch_pools_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_branch_pools_offset: U32 = U32 { bytes: f_branch_pools_offset_b };
    pos += 4;
    const f_branch_pools_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_branch_pools_count: U32 = U32 { bytes: f_branch_pools_count_b };
    pos += 4;
    const f_dyld_in_cache_mh_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dyld_in_cache_mh: U64 = U64 { bytes: f_dyld_in_cache_mh_b };
    pos += 8;
    const f_dyld_in_cache_entry_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dyld_in_cache_entry: U64 = U64 { bytes: f_dyld_in_cache_entry_b };
    pos += 8;
    const f_images_text_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_images_text_offset: U64 = U64 { bytes: f_images_text_offset_b };
    pos += 8;
    const f_images_text_count_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_images_text_count: U64 = U64 { bytes: f_images_text_count_b };
    pos += 8;
    const f_patch_info_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_patch_info_addr: U64 = U64 { bytes: f_patch_info_addr_b };
    pos += 8;
    const f_patch_info_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_patch_info_size: U64 = U64 { bytes: f_patch_info_size_b };
    pos += 8;
    const f_other_image_group_addr_unused_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_other_image_group_addr_unused: U64 = U64 { bytes: f_other_image_group_addr_unused_b };
    pos += 8;
    const f_other_image_group_size_unused_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_other_image_group_size_unused: U64 = U64 { bytes: f_other_image_group_size_unused_b };
    pos += 8;
    const f_prog_closures_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_prog_closures_addr: U64 = U64 { bytes: f_prog_closures_addr_b };
    pos += 8;
    const f_prog_closures_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_prog_closures_size: U64 = U64 { bytes: f_prog_closures_size_b };
    pos += 8;
    const f_prog_closures_trie_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_prog_closures_trie_addr: U64 = U64 { bytes: f_prog_closures_trie_addr_b };
    pos += 8;
    const f_prog_closures_trie_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_prog_closures_trie_size: U64 = U64 { bytes: f_prog_closures_trie_size_b };
    pos += 8;
    const f_platform_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_platform: U32 = U32 { bytes: f_platform_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    const f_shared_region_start_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_shared_region_start: U64 = U64 { bytes: f_shared_region_start_b };
    pos += 8;
    const f_shared_region_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_shared_region_size: U64 = U64 { bytes: f_shared_region_size_b };
    pos += 8;
    const f_max_slide_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_max_slide: U64 = U64 { bytes: f_max_slide_b };
    pos += 8;
    const f_dylibs_image_array_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dylibs_image_array_addr: U64 = U64 { bytes: f_dylibs_image_array_addr_b };
    pos += 8;
    const f_dylibs_image_array_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dylibs_image_array_size: U64 = U64 { bytes: f_dylibs_image_array_size_b };
    pos += 8;
    const f_dylibs_trie_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dylibs_trie_addr: U64 = U64 { bytes: f_dylibs_trie_addr_b };
    pos += 8;
    const f_dylibs_trie_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dylibs_trie_size: U64 = U64 { bytes: f_dylibs_trie_size_b };
    pos += 8;
    const f_other_image_array_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_other_image_array_addr: U64 = U64 { bytes: f_other_image_array_addr_b };
    pos += 8;
    const f_other_image_array_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_other_image_array_size: U64 = U64 { bytes: f_other_image_array_size_b };
    pos += 8;
    const f_other_trie_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_other_trie_addr: U64 = U64 { bytes: f_other_trie_addr_b };
    pos += 8;
    const f_other_trie_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_other_trie_size: U64 = U64 { bytes: f_other_trie_size_b };
    pos += 8;
    const f_mapping_with_slide_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_mapping_with_slide_offset: U32 = U32 { bytes: f_mapping_with_slide_offset_b };
    pos += 4;
    const f_mapping_with_slide_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_mapping_with_slide_count: U32 = U32 { bytes: f_mapping_with_slide_count_b };
    pos += 4;
    const f_dylibs_pbl_state_array_addr_unused_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dylibs_pbl_state_array_addr_unused: U64 = U64 { bytes: f_dylibs_pbl_state_array_addr_unused_b };
    pos += 8;
    const f_dylibs_pbl_set_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dylibs_pbl_set_addr: U64 = U64 { bytes: f_dylibs_pbl_set_addr_b };
    pos += 8;
    const f_programs_pbl_set_pool_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_programs_pbl_set_pool_addr: U64 = U64 { bytes: f_programs_pbl_set_pool_addr_b };
    pos += 8;
    const f_programs_pbl_set_pool_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_programs_pbl_set_pool_size: U64 = U64 { bytes: f_programs_pbl_set_pool_size_b };
    pos += 8;
    const f_program_trie_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_program_trie_addr: U64 = U64 { bytes: f_program_trie_addr_b };
    pos += 8;
    const f_os_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_os_version: U32 = U32 { bytes: f_os_version_b };
    pos += 4;
    const f_alt_platform_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_alt_platform: U32 = U32 { bytes: f_alt_platform_b };
    pos += 4;
    const f_alt_os_version_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_alt_os_version: U32 = U32 { bytes: f_alt_os_version_b };
    pos += 4;
    let f_reserved1: [4]u8 = [0; 4];
    let f_reserved1_i: usize = 0;
    while (f_reserved1_i < 4) {
        f_reserved1[f_reserved1_i] = data[pos + f_reserved1_i];
        f_reserved1_i += 1;
    }
    pos += 4;
    const f_swift_opts_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_swift_opts_offset: U64 = U64 { bytes: f_swift_opts_offset_b };
    pos += 8;
    const f_swift_opts_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_swift_opts_size: U64 = U64 { bytes: f_swift_opts_size_b };
    pos += 8;
    const f_sub_cache_array_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sub_cache_array_offset: U32 = U32 { bytes: f_sub_cache_array_offset_b };
    pos += 4;
    const f_sub_cache_array_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sub_cache_array_count: U32 = U32 { bytes: f_sub_cache_array_count_b };
    pos += 4;
    let f_symbol_file_uuid: [16]u8 = [0; 16];
    let f_symbol_file_uuid_i: usize = 0;
    while (f_symbol_file_uuid_i < 16) {
        f_symbol_file_uuid[f_symbol_file_uuid_i] = data[pos + f_symbol_file_uuid_i];
        f_symbol_file_uuid_i += 1;
    }
    pos += 16;
    const f_rosetta_read_only_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_rosetta_read_only_addr: U64 = U64 { bytes: f_rosetta_read_only_addr_b };
    pos += 8;
    const f_rosetta_read_only_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_rosetta_read_only_size: U64 = U64 { bytes: f_rosetta_read_only_size_b };
    pos += 8;
    const f_rosetta_read_write_addr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_rosetta_read_write_addr: U64 = U64 { bytes: f_rosetta_read_write_addr_b };
    pos += 8;
    const f_rosetta_read_write_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_rosetta_read_write_size: U64 = U64 { bytes: f_rosetta_read_write_size_b };
    pos += 8;
    const f_images_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_images_offset: U32 = U32 { bytes: f_images_offset_b };
    pos += 4;
    const f_images_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_images_count: U32 = U32 { bytes: f_images_count_b };
    pos += 4;
    const f_cache_sub_type_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cache_sub_type: U32 = U32 { bytes: f_cache_sub_type_b };
    pos += 4;
    const f_objc_opts_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_objc_opts_offset: U64 = U64 { bytes: f_objc_opts_offset_b };
    pos += 8;
    const f_objc_opts_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_objc_opts_size: U64 = U64 { bytes: f_objc_opts_size_b };
    pos += 8;
    const f_cache_atlas_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_cache_atlas_offset: U64 = U64 { bytes: f_cache_atlas_offset_b };
    pos += 8;
    const f_cache_atlas_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_cache_atlas_size: U64 = U64 { bytes: f_cache_atlas_size_b };
    pos += 8;
    const f_dynamic_data_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dynamic_data_offset: U64 = U64 { bytes: f_dynamic_data_offset_b };
    pos += 8;
    const f_dynamic_data_max_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_dynamic_data_max_size: U64 = U64 { bytes: f_dynamic_data_max_size_b };
    pos += 8;
    return DyldCacheHeader {
        magic: f_magic,
        mapping_offset: f_mapping_offset,
        mapping_count: f_mapping_count,
        images_offset_old: f_images_offset_old,
        images_count_old: f_images_count_old,
        dyld_base_address: f_dyld_base_address,
        code_signature_offset: f_code_signature_offset,
        code_signature_size: f_code_signature_size,
        slide_info_offset_unused: f_slide_info_offset_unused,
        slide_info_size_unused: f_slide_info_size_unused,
        local_symbols_offset: f_local_symbols_offset,
        local_symbols_size: f_local_symbols_size,
        uuid: f_uuid,
        cache_type: f_cache_type,
        branch_pools_offset: f_branch_pools_offset,
        branch_pools_count: f_branch_pools_count,
        dyld_in_cache_mh: f_dyld_in_cache_mh,
        dyld_in_cache_entry: f_dyld_in_cache_entry,
        images_text_offset: f_images_text_offset,
        images_text_count: f_images_text_count,
        patch_info_addr: f_patch_info_addr,
        patch_info_size: f_patch_info_size,
        other_image_group_addr_unused: f_other_image_group_addr_unused,
        other_image_group_size_unused: f_other_image_group_size_unused,
        prog_closures_addr: f_prog_closures_addr,
        prog_closures_size: f_prog_closures_size,
        prog_closures_trie_addr: f_prog_closures_trie_addr,
        prog_closures_trie_size: f_prog_closures_trie_size,
        platform: f_platform,
        flags: f_flags,
        shared_region_start: f_shared_region_start,
        shared_region_size: f_shared_region_size,
        max_slide: f_max_slide,
        dylibs_image_array_addr: f_dylibs_image_array_addr,
        dylibs_image_array_size: f_dylibs_image_array_size,
        dylibs_trie_addr: f_dylibs_trie_addr,
        dylibs_trie_size: f_dylibs_trie_size,
        other_image_array_addr: f_other_image_array_addr,
        other_image_array_size: f_other_image_array_size,
        other_trie_addr: f_other_trie_addr,
        other_trie_size: f_other_trie_size,
        mapping_with_slide_offset: f_mapping_with_slide_offset,
        mapping_with_slide_count: f_mapping_with_slide_count,
        dylibs_pbl_state_array_addr_unused: f_dylibs_pbl_state_array_addr_unused,
        dylibs_pbl_set_addr: f_dylibs_pbl_set_addr,
        programs_pbl_set_pool_addr: f_programs_pbl_set_pool_addr,
        programs_pbl_set_pool_size: f_programs_pbl_set_pool_size,
        program_trie_addr: f_program_trie_addr,
        os_version: f_os_version,
        alt_platform: f_alt_platform,
        alt_os_version: f_alt_os_version,
        reserved1: f_reserved1,
        swift_opts_offset: f_swift_opts_offset,
        swift_opts_size: f_swift_opts_size,
        sub_cache_array_offset: f_sub_cache_array_offset,
        sub_cache_array_count: f_sub_cache_array_count,
        symbol_file_uuid: f_symbol_file_uuid,
        rosetta_read_only_addr: f_rosetta_read_only_addr,
        rosetta_read_only_size: f_rosetta_read_only_size,
        rosetta_read_write_addr: f_rosetta_read_write_addr,
        rosetta_read_write_size: f_rosetta_read_write_size,
        images_offset: f_images_offset,
        images_count: f_images_count,
        cache_sub_type: f_cache_sub_type,
        objc_opts_offset: f_objc_opts_offset,
        objc_opts_size: f_objc_opts_size,
        cache_atlas_offset: f_cache_atlas_offset,
        cache_atlas_size: f_cache_atlas_size,
        dynamic_data_offset: f_dynamic_data_offset,
        dynamic_data_max_size: f_dynamic_data_max_size,
    };
}

/// Encode a `DyldCacheHeader` (`508` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheHeader(out: *SliceWriter, v: DyldCacheHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic[0..16])?;
    out.writeBytes(v.mapping_offset.bytes[0..4])?;
    out.writeBytes(v.mapping_count.bytes[0..4])?;
    out.writeBytes(v.images_offset_old.bytes[0..4])?;
    out.writeBytes(v.images_count_old.bytes[0..4])?;
    out.writeBytes(v.dyld_base_address.bytes[0..8])?;
    out.writeBytes(v.code_signature_offset.bytes[0..8])?;
    out.writeBytes(v.code_signature_size.bytes[0..8])?;
    out.writeBytes(v.slide_info_offset_unused.bytes[0..8])?;
    out.writeBytes(v.slide_info_size_unused.bytes[0..8])?;
    out.writeBytes(v.local_symbols_offset.bytes[0..8])?;
    out.writeBytes(v.local_symbols_size.bytes[0..8])?;
    out.writeBytes(v.uuid[0..16])?;
    out.writeBytes(v.cache_type.bytes[0..8])?;
    out.writeBytes(v.branch_pools_offset.bytes[0..4])?;
    out.writeBytes(v.branch_pools_count.bytes[0..4])?;
    out.writeBytes(v.dyld_in_cache_mh.bytes[0..8])?;
    out.writeBytes(v.dyld_in_cache_entry.bytes[0..8])?;
    out.writeBytes(v.images_text_offset.bytes[0..8])?;
    out.writeBytes(v.images_text_count.bytes[0..8])?;
    out.writeBytes(v.patch_info_addr.bytes[0..8])?;
    out.writeBytes(v.patch_info_size.bytes[0..8])?;
    out.writeBytes(v.other_image_group_addr_unused.bytes[0..8])?;
    out.writeBytes(v.other_image_group_size_unused.bytes[0..8])?;
    out.writeBytes(v.prog_closures_addr.bytes[0..8])?;
    out.writeBytes(v.prog_closures_size.bytes[0..8])?;
    out.writeBytes(v.prog_closures_trie_addr.bytes[0..8])?;
    out.writeBytes(v.prog_closures_trie_size.bytes[0..8])?;
    out.writeBytes(v.platform.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.shared_region_start.bytes[0..8])?;
    out.writeBytes(v.shared_region_size.bytes[0..8])?;
    out.writeBytes(v.max_slide.bytes[0..8])?;
    out.writeBytes(v.dylibs_image_array_addr.bytes[0..8])?;
    out.writeBytes(v.dylibs_image_array_size.bytes[0..8])?;
    out.writeBytes(v.dylibs_trie_addr.bytes[0..8])?;
    out.writeBytes(v.dylibs_trie_size.bytes[0..8])?;
    out.writeBytes(v.other_image_array_addr.bytes[0..8])?;
    out.writeBytes(v.other_image_array_size.bytes[0..8])?;
    out.writeBytes(v.other_trie_addr.bytes[0..8])?;
    out.writeBytes(v.other_trie_size.bytes[0..8])?;
    out.writeBytes(v.mapping_with_slide_offset.bytes[0..4])?;
    out.writeBytes(v.mapping_with_slide_count.bytes[0..4])?;
    out.writeBytes(v.dylibs_pbl_state_array_addr_unused.bytes[0..8])?;
    out.writeBytes(v.dylibs_pbl_set_addr.bytes[0..8])?;
    out.writeBytes(v.programs_pbl_set_pool_addr.bytes[0..8])?;
    out.writeBytes(v.programs_pbl_set_pool_size.bytes[0..8])?;
    out.writeBytes(v.program_trie_addr.bytes[0..8])?;
    out.writeBytes(v.os_version.bytes[0..4])?;
    out.writeBytes(v.alt_platform.bytes[0..4])?;
    out.writeBytes(v.alt_os_version.bytes[0..4])?;
    out.writeBytes(v.reserved1[0..4])?;
    out.writeBytes(v.swift_opts_offset.bytes[0..8])?;
    out.writeBytes(v.swift_opts_size.bytes[0..8])?;
    out.writeBytes(v.sub_cache_array_offset.bytes[0..4])?;
    out.writeBytes(v.sub_cache_array_count.bytes[0..4])?;
    out.writeBytes(v.symbol_file_uuid[0..16])?;
    out.writeBytes(v.rosetta_read_only_addr.bytes[0..8])?;
    out.writeBytes(v.rosetta_read_only_size.bytes[0..8])?;
    out.writeBytes(v.rosetta_read_write_addr.bytes[0..8])?;
    out.writeBytes(v.rosetta_read_write_size.bytes[0..8])?;
    out.writeBytes(v.images_offset.bytes[0..4])?;
    out.writeBytes(v.images_count.bytes[0..4])?;
    out.writeBytes(v.cache_sub_type.bytes[0..4])?;
    out.writeBytes(v.objc_opts_offset.bytes[0..8])?;
    out.writeBytes(v.objc_opts_size.bytes[0..8])?;
    out.writeBytes(v.cache_atlas_offset.bytes[0..8])?;
    out.writeBytes(v.cache_atlas_size.bytes[0..8])?;
    out.writeBytes(v.dynamic_data_offset.bytes[0..8])?;
    out.writeBytes(v.dynamic_data_max_size.bytes[0..8])?;
}

/// Decode a `DyldCacheMappingInfo` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheMappingInfo(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheMappingInfo {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_address: U64 = U64 { bytes: f_address_b };
    pos += 8;
    const f_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size: U64 = U64 { bytes: f_size_b };
    pos += 8;
    const f_file_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_file_offset: U64 = U64 { bytes: f_file_offset_b };
    pos += 8;
    const f_max_prot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_max_prot: U32 = U32 { bytes: f_max_prot_b };
    pos += 4;
    const f_init_prot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_init_prot: U32 = U32 { bytes: f_init_prot_b };
    pos += 4;
    return DyldCacheMappingInfo {
        address: f_address,
        size: f_size,
        file_offset: f_file_offset,
        max_prot: f_max_prot,
        init_prot: f_init_prot,
    };
}

/// Encode a `DyldCacheMappingInfo` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheMappingInfo(out: *SliceWriter, v: DyldCacheMappingInfo, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.address.bytes[0..8])?;
    out.writeBytes(v.size.bytes[0..8])?;
    out.writeBytes(v.file_offset.bytes[0..8])?;
    out.writeBytes(v.max_prot.bytes[0..4])?;
    out.writeBytes(v.init_prot.bytes[0..4])?;
}

/// Decode a `DyldCacheMappingAndSlideInfo` (`56` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheMappingAndSlideInfo(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheMappingAndSlideInfo {
    if (off + 56 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_address: U64 = U64 { bytes: f_address_b };
    pos += 8;
    const f_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size: U64 = U64 { bytes: f_size_b };
    pos += 8;
    const f_file_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_file_offset: U64 = U64 { bytes: f_file_offset_b };
    pos += 8;
    const f_slide_info_file_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_slide_info_file_offset: U64 = U64 { bytes: f_slide_info_file_offset_b };
    pos += 8;
    const f_slide_info_file_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_slide_info_file_size: U64 = U64 { bytes: f_slide_info_file_size_b };
    pos += 8;
    const f_flags_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_flags: U64 = U64 { bytes: f_flags_b };
    pos += 8;
    const f_max_prot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_max_prot: U32 = U32 { bytes: f_max_prot_b };
    pos += 4;
    const f_init_prot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_init_prot: U32 = U32 { bytes: f_init_prot_b };
    pos += 4;
    return DyldCacheMappingAndSlideInfo {
        address: f_address,
        size: f_size,
        file_offset: f_file_offset,
        slide_info_file_offset: f_slide_info_file_offset,
        slide_info_file_size: f_slide_info_file_size,
        flags: f_flags,
        max_prot: f_max_prot,
        init_prot: f_init_prot,
    };
}

/// Encode a `DyldCacheMappingAndSlideInfo` (`56` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheMappingAndSlideInfo(out: *SliceWriter, v: DyldCacheMappingAndSlideInfo, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.address.bytes[0..8])?;
    out.writeBytes(v.size.bytes[0..8])?;
    out.writeBytes(v.file_offset.bytes[0..8])?;
    out.writeBytes(v.slide_info_file_offset.bytes[0..8])?;
    out.writeBytes(v.slide_info_file_size.bytes[0..8])?;
    out.writeBytes(v.flags.bytes[0..8])?;
    out.writeBytes(v.max_prot.bytes[0..4])?;
    out.writeBytes(v.init_prot.bytes[0..4])?;
}

/// Decode a `DyldCacheImageInfo` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheImageInfo(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheImageInfo {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_address_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_address: U64 = U64 { bytes: f_address_b };
    pos += 8;
    const f_mod_time_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_mod_time: U64 = U64 { bytes: f_mod_time_b };
    pos += 8;
    const f_inode_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_inode: U64 = U64 { bytes: f_inode_b };
    pos += 8;
    const f_path_file_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_path_file_offset: U32 = U32 { bytes: f_path_file_offset_b };
    pos += 4;
    const f_pad_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_pad: U32 = U32 { bytes: f_pad_b };
    pos += 4;
    return DyldCacheImageInfo {
        address: f_address,
        mod_time: f_mod_time,
        inode: f_inode,
        path_file_offset: f_path_file_offset,
        pad: f_pad,
    };
}

/// Encode a `DyldCacheImageInfo` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheImageInfo(out: *SliceWriter, v: DyldCacheImageInfo, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.address.bytes[0..8])?;
    out.writeBytes(v.mod_time.bytes[0..8])?;
    out.writeBytes(v.inode.bytes[0..8])?;
    out.writeBytes(v.path_file_offset.bytes[0..4])?;
    out.writeBytes(v.pad.bytes[0..4])?;
}

/// Decode a `DyldCacheSlideInfo2` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheSlideInfo2(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheSlideInfo2 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_page_starts_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_page_starts_count: U32 = U32 { bytes: f_page_starts_count_b };
    pos += 4;
    const f_page_extras_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_page_extras_offset: U32 = U32 { bytes: f_page_extras_offset_b };
    pos += 4;
    const f_page_extras_count_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_page_extras_count: U32 = U32 { bytes: f_page_extras_count_b };
    pos += 4;
    return DyldCacheSlideInfo2 {
        page_starts_count: f_page_starts_count,
        page_extras_offset: f_page_extras_offset,
        page_extras_count: f_page_extras_count,
    };
}

/// Encode a `DyldCacheSlideInfo2` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheSlideInfo2(out: *SliceWriter, v: DyldCacheSlideInfo2, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.page_starts_count.bytes[0..4])?;
    out.writeBytes(v.page_extras_offset.bytes[0..4])?;
    out.writeBytes(v.page_extras_count.bytes[0..4])?;
}

/// Decode a `DyldCacheSlideInfo3` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheSlideInfo3(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheSlideInfo3 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_reserved1: [4]u8 = [0; 4];
    let f_reserved1_i: usize = 0;
    while (f_reserved1_i < 4) {
        f_reserved1[f_reserved1_i] = data[pos + f_reserved1_i];
        f_reserved1_i += 1;
    }
    pos += 4;
    const f_auth_value_add_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_auth_value_add: U64 = U64 { bytes: f_auth_value_add_b };
    pos += 8;
    return DyldCacheSlideInfo3 {
        reserved1: f_reserved1,
        auth_value_add: f_auth_value_add,
    };
}

/// Encode a `DyldCacheSlideInfo3` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheSlideInfo3(out: *SliceWriter, v: DyldCacheSlideInfo3, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.reserved1[0..4])?;
    out.writeBytes(v.auth_value_add.bytes[0..8])?;
}

/// Decode a `DyldCacheSlidePointer3` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheSlidePointer3(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheSlidePointer3 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_value_b: [8]u8 = [data[pos], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_value: u64 = endian.readU64Bytes(f_value_b) as u64;
    pos += 8;
    return DyldCacheSlidePointer3 {
        value: f_value,
    };
}

/// Encode a `DyldCacheSlidePointer3` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheSlidePointer3(out: *SliceWriter, v: DyldCacheSlidePointer3, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeU64(v.value as u64, endian)?;
}

/// Decode a `DyldCacheSlideInfo5` (`12` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheSlideInfo5(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheSlideInfo5 {
    if (off + 12 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_reserved1: [4]u8 = [0; 4];
    let f_reserved1_i: usize = 0;
    while (f_reserved1_i < 4) {
        f_reserved1[f_reserved1_i] = data[pos + f_reserved1_i];
        f_reserved1_i += 1;
    }
    pos += 4;
    const f_value_add_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_value_add: U64 = U64 { bytes: f_value_add_b };
    pos += 8;
    return DyldCacheSlideInfo5 {
        reserved1: f_reserved1,
        value_add: f_value_add,
    };
}

/// Encode a `DyldCacheSlideInfo5` (`12` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheSlideInfo5(out: *SliceWriter, v: DyldCacheSlideInfo5, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.reserved1[0..4])?;
    out.writeBytes(v.value_add.bytes[0..8])?;
}

/// Decode a `DyldCacheSlidePointer5` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldCacheSlidePointer5(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldCacheSlidePointer5 {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_value_b: [8]u8 = [data[pos], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_value: u64 = endian.readU64Bytes(f_value_b) as u64;
    pos += 8;
    return DyldCacheSlidePointer5 {
        value: f_value,
    };
}

/// Encode a `DyldCacheSlidePointer5` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldCacheSlidePointer5(out: *SliceWriter, v: DyldCacheSlidePointer5, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeU64(v.value as u64, endian)?;
}

/// Decode a `DyldSubCacheEntryV1` (`24` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldSubCacheEntryV1(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldSubCacheEntryV1 {
    if (off + 24 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_uuid: [16]u8 = [0; 16];
    let f_uuid_i: usize = 0;
    while (f_uuid_i < 16) {
        f_uuid[f_uuid_i] = data[pos + f_uuid_i];
        f_uuid_i += 1;
    }
    pos += 16;
    const f_cache_vm_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_cache_vm_offset: U64 = U64 { bytes: f_cache_vm_offset_b };
    pos += 8;
    return DyldSubCacheEntryV1 {
        uuid: f_uuid,
        cache_vm_offset: f_cache_vm_offset,
    };
}

/// Encode a `DyldSubCacheEntryV1` (`24` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldSubCacheEntryV1(out: *SliceWriter, v: DyldSubCacheEntryV1, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.uuid[0..16])?;
    out.writeBytes(v.cache_vm_offset.bytes[0..8])?;
}

/// Decode a `DyldSubCacheEntryV2` (`56` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeDyldSubCacheEntryV2(data: []const u8, off: usize, endian: Endianness): ReadObjError!DyldSubCacheEntryV2 {
    if (off + 56 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    let f_uuid: [16]u8 = [0; 16];
    let f_uuid_i: usize = 0;
    while (f_uuid_i < 16) {
        f_uuid[f_uuid_i] = data[pos + f_uuid_i];
        f_uuid_i += 1;
    }
    pos += 16;
    const f_cache_vm_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_cache_vm_offset: U64 = U64 { bytes: f_cache_vm_offset_b };
    pos += 8;
    let f_file_suffix: [32]u8 = [0; 32];
    let f_file_suffix_i: usize = 0;
    while (f_file_suffix_i < 32) {
        f_file_suffix[f_file_suffix_i] = data[pos + f_file_suffix_i];
        f_file_suffix_i += 1;
    }
    pos += 32;
    return DyldSubCacheEntryV2 {
        uuid: f_uuid,
        cache_vm_offset: f_cache_vm_offset,
        file_suffix: f_file_suffix,
    };
}

/// Encode a `DyldSubCacheEntryV2` (`56` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeDyldSubCacheEntryV2(out: *SliceWriter, v: DyldSubCacheEntryV2, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.uuid[0..16])?;
    out.writeBytes(v.cache_vm_offset.bytes[0..8])?;
    out.writeBytes(v.file_suffix[0..32])?;
}

/// Decode a `FatHeader` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeFatHeader(data: []const u8, off: usize, endian: Endianness): ReadObjError!FatHeader {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_magic_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_magic: U32 = U32 { bytes: f_magic_b };
    pos += 4;
    const f_nfat_arch_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nfat_arch: U32 = U32 { bytes: f_nfat_arch_b };
    pos += 4;
    return FatHeader {
        magic: f_magic,
        nfat_arch: f_nfat_arch,
    };
}

/// Encode a `FatHeader` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeFatHeader(out: *SliceWriter, v: FatHeader, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic.bytes[0..4])?;
    out.writeBytes(v.nfat_arch.bytes[0..4])?;
}

/// Decode a `FatArch32` (`20` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeFatArch32(data: []const u8, off: usize, endian: Endianness): ReadObjError!FatArch32 {
    if (off + 20 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cputype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cputype: U32 = U32 { bytes: f_cputype_b };
    pos += 4;
    const f_cpusubtype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cpusubtype: U32 = U32 { bytes: f_cpusubtype_b };
    pos += 4;
    const f_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_offset: U32 = U32 { bytes: f_offset_b };
    pos += 4;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
    const f_align__b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_align_: U32 = U32 { bytes: f_align__b };
    pos += 4;
    return FatArch32 {
        cputype: f_cputype,
        cpusubtype: f_cpusubtype,
        offset: f_offset,
        size: f_size,
        align_: f_align_,
    };
}

/// Encode a `FatArch32` (`20` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeFatArch32(out: *SliceWriter, v: FatArch32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cputype.bytes[0..4])?;
    out.writeBytes(v.cpusubtype.bytes[0..4])?;
    out.writeBytes(v.offset.bytes[0..4])?;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.align_.bytes[0..4])?;
}

/// Decode a `FatArch64` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeFatArch64(data: []const u8, off: usize, endian: Endianness): ReadObjError!FatArch64 {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cputype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cputype: U32 = U32 { bytes: f_cputype_b };
    pos += 4;
    const f_cpusubtype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cpusubtype: U32 = U32 { bytes: f_cpusubtype_b };
    pos += 4;
    const f_offset_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_offset: U64 = U64 { bytes: f_offset_b };
    pos += 8;
    const f_size_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_size: U64 = U64 { bytes: f_size_b };
    pos += 8;
    const f_align__b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_align_: U32 = U32 { bytes: f_align__b };
    pos += 4;
    const f_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved: U32 = U32 { bytes: f_reserved_b };
    pos += 4;
    return FatArch64 {
        cputype: f_cputype,
        cpusubtype: f_cpusubtype,
        offset: f_offset,
        size: f_size,
        align_: f_align_,
        reserved: f_reserved,
    };
}

/// Encode a `FatArch64` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeFatArch64(out: *SliceWriter, v: FatArch64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cputype.bytes[0..4])?;
    out.writeBytes(v.cpusubtype.bytes[0..4])?;
    out.writeBytes(v.offset.bytes[0..8])?;
    out.writeBytes(v.size.bytes[0..8])?;
    out.writeBytes(v.align_.bytes[0..4])?;
    out.writeBytes(v.reserved.bytes[0..4])?;
}

/// Decode a `MachHeader32` (`28` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachHeader32(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachHeader32 {
    if (off + 28 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_magic_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_magic: U32 = U32 { bytes: f_magic_b };
    pos += 4;
    const f_cputype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cputype: U32 = U32 { bytes: f_cputype_b };
    pos += 4;
    const f_cpusubtype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cpusubtype: U32 = U32 { bytes: f_cpusubtype_b };
    pos += 4;
    const f_filetype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_filetype: U32 = U32 { bytes: f_filetype_b };
    pos += 4;
    const f_ncmds_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ncmds: U32 = U32 { bytes: f_ncmds_b };
    pos += 4;
    const f_sizeofcmds_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sizeofcmds: U32 = U32 { bytes: f_sizeofcmds_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    return MachHeader32 {
        magic: f_magic,
        cputype: f_cputype,
        cpusubtype: f_cpusubtype,
        filetype: f_filetype,
        ncmds: f_ncmds,
        sizeofcmds: f_sizeofcmds,
        flags: f_flags,
    };
}

/// Encode a `MachHeader32` (`28` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachHeader32(out: *SliceWriter, v: MachHeader32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic.bytes[0..4])?;
    out.writeBytes(v.cputype.bytes[0..4])?;
    out.writeBytes(v.cpusubtype.bytes[0..4])?;
    out.writeBytes(v.filetype.bytes[0..4])?;
    out.writeBytes(v.ncmds.bytes[0..4])?;
    out.writeBytes(v.sizeofcmds.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
}

/// Decode a `MachHeader64` (`32` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachHeader64(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachHeader64 {
    if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_magic_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_magic: U32 = U32 { bytes: f_magic_b };
    pos += 4;
    const f_cputype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cputype: U32 = U32 { bytes: f_cputype_b };
    pos += 4;
    const f_cpusubtype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cpusubtype: U32 = U32 { bytes: f_cpusubtype_b };
    pos += 4;
    const f_filetype_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_filetype: U32 = U32 { bytes: f_filetype_b };
    pos += 4;
    const f_ncmds_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_ncmds: U32 = U32 { bytes: f_ncmds_b };
    pos += 4;
    const f_sizeofcmds_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_sizeofcmds: U32 = U32 { bytes: f_sizeofcmds_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    const f_reserved_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_reserved: U32 = U32 { bytes: f_reserved_b };
    pos += 4;
    return MachHeader64 {
        magic: f_magic,
        cputype: f_cputype,
        cpusubtype: f_cpusubtype,
        filetype: f_filetype,
        ncmds: f_ncmds,
        sizeofcmds: f_sizeofcmds,
        flags: f_flags,
        reserved: f_reserved,
    };
}

/// Encode a `MachHeader64` (`32` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachHeader64(out: *SliceWriter, v: MachHeader64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.magic.bytes[0..4])?;
    out.writeBytes(v.cputype.bytes[0..4])?;
    out.writeBytes(v.cpusubtype.bytes[0..4])?;
    out.writeBytes(v.filetype.bytes[0..4])?;
    out.writeBytes(v.ncmds.bytes[0..4])?;
    out.writeBytes(v.sizeofcmds.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.reserved.bytes[0..4])?;
}

/// Decode a `MachOLoadCommand` (`8` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOLoadCommand(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOLoadCommand {
    if (off + 8 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    return MachOLoadCommand {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
    };
}

/// Encode a `MachOLoadCommand` (`8` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOLoadCommand(out: *SliceWriter, v: MachOLoadCommand, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
}

/// Decode a `MachOLcStr` (`4` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOLcStr(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOLcStr {
    if (off + 4 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_offset_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_offset: U32 = U32 { bytes: f_offset_b };
    pos += 4;
    return MachOLcStr {
        offset: f_offset,
    };
}

/// Encode a `MachOLcStr` (`4` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOLcStr(out: *SliceWriter, v: MachOLcStr, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.offset.bytes[0..4])?;
}

/// Decode a `MachOSegmentCommand32` (`56` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSegmentCommand32(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSegmentCommand32 {
    if (off + 56 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    let f_segname: [16]u8 = [0; 16];
    let f_segname_i: usize = 0;
    while (f_segname_i < 16) {
        f_segname[f_segname_i] = data[pos + f_segname_i];
        f_segname_i += 1;
    }
    pos += 16;
    const f_vmaddr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vmaddr: U32 = U32 { bytes: f_vmaddr_b };
    pos += 4;
    const f_vmsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_vmsize: U32 = U32 { bytes: f_vmsize_b };
    pos += 4;
    const f_fileoff_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_fileoff: U32 = U32 { bytes: f_fileoff_b };
    pos += 4;
    const f_filesize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_filesize: U32 = U32 { bytes: f_filesize_b };
    pos += 4;
    const f_maxprot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_maxprot: U32 = U32 { bytes: f_maxprot_b };
    pos += 4;
    const f_initprot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_initprot: U32 = U32 { bytes: f_initprot_b };
    pos += 4;
    const f_nsects_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nsects: U32 = U32 { bytes: f_nsects_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    return MachOSegmentCommand32 {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        segname: f_segname,
        vmaddr: f_vmaddr,
        vmsize: f_vmsize,
        fileoff: f_fileoff,
        filesize: f_filesize,
        maxprot: f_maxprot,
        initprot: f_initprot,
        nsects: f_nsects,
        flags: f_flags,
    };
}

/// Encode a `MachOSegmentCommand32` (`56` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSegmentCommand32(out: *SliceWriter, v: MachOSegmentCommand32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.segname[0..16])?;
    out.writeBytes(v.vmaddr.bytes[0..4])?;
    out.writeBytes(v.vmsize.bytes[0..4])?;
    out.writeBytes(v.fileoff.bytes[0..4])?;
    out.writeBytes(v.filesize.bytes[0..4])?;
    out.writeBytes(v.maxprot.bytes[0..4])?;
    out.writeBytes(v.initprot.bytes[0..4])?;
    out.writeBytes(v.nsects.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
}

/// Decode a `MachOSegmentCommand64` (`72` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSegmentCommand64(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSegmentCommand64 {
    if (off + 72 > data.len) { return ReadObjError.UnexpectedEof; }
    let pos: usize = off;
    const _e = endian;
    const f_cmd_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmd: U32 = U32 { bytes: f_cmd_b };
    pos += 4;
    const f_cmdsize_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_cmdsize: U32 = U32 { bytes: f_cmdsize_b };
    pos += 4;
    let f_segname: [16]u8 = [0; 16];
    let f_segname_i: usize = 0;
    while (f_segname_i < 16) {
        f_segname[f_segname_i] = data[pos + f_segname_i];
        f_segname_i += 1;
    }
    pos += 16;
    const f_vmaddr_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_vmaddr: U64 = U64 { bytes: f_vmaddr_b };
    pos += 8;
    const f_vmsize_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_vmsize: U64 = U64 { bytes: f_vmsize_b };
    pos += 8;
    const f_fileoff_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_fileoff: U64 = U64 { bytes: f_fileoff_b };
    pos += 8;
    const f_filesize_b: [8]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3], data[pos + 4], data[pos + 5], data[pos + 6], data[pos + 7]];
    const f_filesize: U64 = U64 { bytes: f_filesize_b };
    pos += 8;
    const f_maxprot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_maxprot: U32 = U32 { bytes: f_maxprot_b };
    pos += 4;
    const f_initprot_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_initprot: U32 = U32 { bytes: f_initprot_b };
    pos += 4;
    const f_nsects_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_nsects: U32 = U32 { bytes: f_nsects_b };
    pos += 4;
    const f_flags_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_flags: U32 = U32 { bytes: f_flags_b };
    pos += 4;
    return MachOSegmentCommand64 {
        cmd: f_cmd,
        cmdsize: f_cmdsize,
        segname: f_segname,
        vmaddr: f_vmaddr,
        vmsize: f_vmsize,
        fileoff: f_fileoff,
        filesize: f_filesize,
        maxprot: f_maxprot,
        initprot: f_initprot,
        nsects: f_nsects,
        flags: f_flags,
    };
}

/// Encode a `MachOSegmentCommand64` (`72` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSegmentCommand64(out: *SliceWriter, v: MachOSegmentCommand64, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.cmd.bytes[0..4])?;
    out.writeBytes(v.cmdsize.bytes[0..4])?;
    out.writeBytes(v.segname[0..16])?;
    out.writeBytes(v.vmaddr.bytes[0..8])?;
    out.writeBytes(v.vmsize.bytes[0..8])?;
    out.writeBytes(v.fileoff.bytes[0..8])?;
    out.writeBytes(v.filesize.bytes[0..8])?;
    out.writeBytes(v.maxprot.bytes[0..4])?;
    out.writeBytes(v.initprot.bytes[0..4])?;
    out.writeBytes(v.nsects.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
}

/// Decode a `MachOSection32` (`68` bytes) from `data` starting at byte offset `off`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn decodeMachOSection32(data: []const u8, off: usize, endian: Endianness): ReadObjError!MachOSection32 {
    if (off + 68 > data.len) { return ReadObjError.UnexpectedEof; }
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
    const f_addr_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_addr: U32 = U32 { bytes: f_addr_b };
    pos += 4;
    const f_size_b: [4]u8 = [data[pos + 0], data[pos + 1], data[pos + 2], data[pos + 3]];
    const f_size: U32 = U32 { bytes: f_size_b };
    pos += 4;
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
    return MachOSection32 {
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
    };
}

/// Encode a `MachOSection32` (`68` bytes) into `out`.
@cfg(FEATURE_OBJECT_CODEC)
pub fn encodeMachOSection32(out: *SliceWriter, v: MachOSection32, endian: Endianness): WriteObjError!void {
    const _e = endian;
    out.writeBytes(v.sectname[0..16])?;
    out.writeBytes(v.segname[0..16])?;
    out.writeBytes(v.addr.bytes[0..4])?;
    out.writeBytes(v.size.bytes[0..4])?;
    out.writeBytes(v.offset.bytes[0..4])?;
    out.writeBytes(v.align_.bytes[0..4])?;
    out.writeBytes(v.reloff.bytes[0..4])?;
    out.writeBytes(v.nreloc.bytes[0..4])?;
    out.writeBytes(v.flags.bytes[0..4])?;
    out.writeBytes(v.reserved1.bytes[0..4])?;
    out.writeBytes(v.reserved2.bytes[0..4])?;
}
