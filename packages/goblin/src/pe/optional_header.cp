// goblin/src/pe/optional_header.cp — PE32 / PE32+ Optional Header parsing

import { GoblinError } from "../error.cp";
import { LE, preadU16, greadU8, greadU16, greadU32, greadU64 } from "../container.cp";
import { DataDirectories } from "./data_directories.cp";

pub const MAGIC_32: u16 = 0x010b;
pub const MAGIC_64: u16 = 0x020b;
pub const MAGIC_ROM: u16 = 0x0107;

pub const SIZEOF_STANDARD_FIELDS_32: usize = 28;
pub const SIZEOF_STANDARD_FIELDS_64: usize = 24;
pub const SIZEOF_WINDOWS_FIELDS_32: usize = 68;
pub const SIZEOF_WINDOWS_FIELDS_64: usize = 88;

/// Standard COFF Optional Header fields (unified 32/64-bit).
pub struct StandardFields {
    pub magic: u16;
    pub major_linker_version: u8;
    pub minor_linker_version: u8;
    pub size_of_code: u64;
    pub size_of_initialized_data: u64;
    pub size_of_uninitialized_data: u64;
    pub address_of_entry_point: u64;
    pub base_of_code: u64;
    pub base_of_data: u32;

    pub static fn parse32(bytes: []const u8, offset: *usize): !StandardFields {
        const magic = try greadU16(bytes, offset, LE);
        const major_linker_version = try greadU8(bytes, offset);
        const minor_linker_version = try greadU8(bytes, offset);
        const size_of_code = try greadU32(bytes, offset, LE);
        const size_of_initialized_data = try greadU32(bytes, offset, LE);
        const size_of_uninitialized_data = try greadU32(bytes, offset, LE);
        const address_of_entry_point = try greadU32(bytes, offset, LE);
        const base_of_code = try greadU32(bytes, offset, LE);
        const base_of_data = try greadU32(bytes, offset, LE);
        return StandardFields{
            magic: magic,
            major_linker_version: major_linker_version,
            minor_linker_version: minor_linker_version,
            size_of_code: @as(u64, size_of_code),
            size_of_initialized_data: @as(u64, size_of_initialized_data),
            size_of_uninitialized_data: @as(u64, size_of_uninitialized_data),
            address_of_entry_point: @as(u64, address_of_entry_point),
            base_of_code: @as(u64, base_of_code),
            base_of_data: base_of_data,
        };
    }

    pub static fn parse64(bytes: []const u8, offset: *usize): !StandardFields {
        const magic = try greadU16(bytes, offset, LE);
        const major_linker_version = try greadU8(bytes, offset);
        const minor_linker_version = try greadU8(bytes, offset);
        const size_of_code = try greadU32(bytes, offset, LE);
        const size_of_initialized_data = try greadU32(bytes, offset, LE);
        const size_of_uninitialized_data = try greadU32(bytes, offset, LE);
        const address_of_entry_point = try greadU32(bytes, offset, LE);
        const base_of_code = try greadU32(bytes, offset, LE);
        return StandardFields{
            magic: magic,
            major_linker_version: major_linker_version,
            minor_linker_version: minor_linker_version,
            size_of_code: @as(u64, size_of_code),
            size_of_initialized_data: @as(u64, size_of_initialized_data),
            size_of_uninitialized_data: @as(u64, size_of_uninitialized_data),
            address_of_entry_point: @as(u64, address_of_entry_point),
            base_of_code: @as(u64, base_of_code),
            base_of_data: 0,
        };
    }
}

/// Windows-specific Optional Header fields (unified 32/64-bit).
pub struct WindowsFields {
    pub image_base: u64;
    pub section_alignment: u32;
    pub file_alignment: u32;
    pub major_operating_system_version: u16;
    pub minor_operating_system_version: u16;
    pub major_image_version: u16;
    pub minor_image_version: u16;
    pub major_subsystem_version: u16;
    pub minor_subsystem_version: u16;
    pub win32_version_value: u32;
    pub size_of_image: u32;
    pub size_of_headers: u32;
    pub check_sum: u32;
    pub subsystem: u16;
    pub dll_characteristics: u16;
    pub size_of_stack_reserve: u64;
    pub size_of_stack_commit: u64;
    pub size_of_heap_reserve: u64;
    pub size_of_heap_commit: u64;
    pub loader_flags: u32;
    pub number_of_rva_and_sizes: u32;

    pub static fn parse32(bytes: []const u8, offset: *usize): !WindowsFields {
        const image_base = try greadU32(bytes, offset, LE);
        const section_alignment = try greadU32(bytes, offset, LE);
        const file_alignment = try greadU32(bytes, offset, LE);
        const major_os = try greadU16(bytes, offset, LE);
        const minor_os = try greadU16(bytes, offset, LE);
        const major_img = try greadU16(bytes, offset, LE);
        const minor_img = try greadU16(bytes, offset, LE);
        const major_sub = try greadU16(bytes, offset, LE);
        const minor_sub = try greadU16(bytes, offset, LE);
        const win32_ver = try greadU32(bytes, offset, LE);
        const size_of_image = try greadU32(bytes, offset, LE);
        const size_of_headers = try greadU32(bytes, offset, LE);
        const check_sum = try greadU32(bytes, offset, LE);
        const subsystem = try greadU16(bytes, offset, LE);
        const dll_characteristics = try greadU16(bytes, offset, LE);
        const stack_reserve = try greadU32(bytes, offset, LE);
        const stack_commit = try greadU32(bytes, offset, LE);
        const heap_reserve = try greadU32(bytes, offset, LE);
        const heap_commit = try greadU32(bytes, offset, LE);
        const loader_flags = try greadU32(bytes, offset, LE);
        const number_of_rva_and_sizes = try greadU32(bytes, offset, LE);
        return WindowsFields{
            image_base: @as(u64, image_base),
            section_alignment: section_alignment,
            file_alignment: file_alignment,
            major_operating_system_version: major_os,
            minor_operating_system_version: minor_os,
            major_image_version: major_img,
            minor_image_version: minor_img,
            major_subsystem_version: major_sub,
            minor_subsystem_version: minor_sub,
            win32_version_value: win32_ver,
            size_of_image: size_of_image,
            size_of_headers: size_of_headers,
            check_sum: check_sum,
            subsystem: subsystem,
            dll_characteristics: dll_characteristics,
            size_of_stack_reserve: @as(u64, stack_reserve),
            size_of_stack_commit: @as(u64, stack_commit),
            size_of_heap_reserve: @as(u64, heap_reserve),
            size_of_heap_commit: @as(u64, heap_commit),
            loader_flags: loader_flags,
            number_of_rva_and_sizes: number_of_rva_and_sizes,
        };
    }

    pub static fn parse64(bytes: []const u8, offset: *usize): !WindowsFields {
        const image_base = try greadU64(bytes, offset, LE);
        const section_alignment = try greadU32(bytes, offset, LE);
        const file_alignment = try greadU32(bytes, offset, LE);
        const major_os = try greadU16(bytes, offset, LE);
        const minor_os = try greadU16(bytes, offset, LE);
        const major_img = try greadU16(bytes, offset, LE);
        const minor_img = try greadU16(bytes, offset, LE);
        const major_sub = try greadU16(bytes, offset, LE);
        const minor_sub = try greadU16(bytes, offset, LE);
        const win32_ver = try greadU32(bytes, offset, LE);
        const size_of_image = try greadU32(bytes, offset, LE);
        const size_of_headers = try greadU32(bytes, offset, LE);
        const check_sum = try greadU32(bytes, offset, LE);
        const subsystem = try greadU16(bytes, offset, LE);
        const dll_characteristics = try greadU16(bytes, offset, LE);
        const stack_reserve = try greadU64(bytes, offset, LE);
        const stack_commit = try greadU64(bytes, offset, LE);
        const heap_reserve = try greadU64(bytes, offset, LE);
        const heap_commit = try greadU64(bytes, offset, LE);
        const loader_flags = try greadU32(bytes, offset, LE);
        const number_of_rva_and_sizes = try greadU32(bytes, offset, LE);
        return WindowsFields{
            image_base: image_base,
            section_alignment: section_alignment,
            file_alignment: file_alignment,
            major_operating_system_version: major_os,
            minor_operating_system_version: minor_os,
            major_image_version: major_img,
            minor_image_version: minor_img,
            major_subsystem_version: major_sub,
            minor_subsystem_version: minor_sub,
            win32_version_value: win32_ver,
            size_of_image: size_of_image,
            size_of_headers: size_of_headers,
            check_sum: check_sum,
            subsystem: subsystem,
            dll_characteristics: dll_characteristics,
            size_of_stack_reserve: stack_reserve,
            size_of_stack_commit: stack_commit,
            size_of_heap_reserve: heap_reserve,
            size_of_heap_commit: heap_commit,
            loader_flags: loader_flags,
            number_of_rva_and_sizes: number_of_rva_and_sizes,
        };
    }
}

/// Unified PE32 / PE32+ Optional Header.
pub struct OptionalHeader {
    pub standard_fields: StandardFields;
    pub windows_fields: WindowsFields;
    pub data_directories: DataDirectories;

    pub static fn parse(bytes: []const u8, offset: *usize): !OptionalHeader {
        const magic = try preadU16(bytes, offset.*, LE);
        let standard_fields: StandardFields = undefined;
        let windows_fields: WindowsFields = undefined;
        if (magic == MAGIC_32) {
            standard_fields = try StandardFields.parse32(bytes, offset);
            windows_fields = try WindowsFields.parse32(bytes, offset);
        } else if (magic == MAGIC_64) {
            standard_fields = try StandardFields.parse64(bytes, offset);
            windows_fields = try WindowsFields.parse64(bytes, offset);
        } else {
            return GoblinError.BadMagic;
        }
        const data_directories = try DataDirectories.parse(bytes, windows_fields.number_of_rva_and_sizes, offset);
        return OptionalHeader{
            standard_fields: standard_fields,
            windows_fields: windows_fields,
            data_directories: data_directories,
        };
    }

    pub fn is64(): bool {
        return _.standard_fields.magic == MAGIC_64;
    }
}
