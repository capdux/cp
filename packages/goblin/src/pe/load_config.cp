// goblin/src/pe/load_config.cp — PE Load Configuration Directory (`IMAGE_LOAD_CONFIG_DIRECTORY`)

import { GoblinError } from "../error.cp";
import { LE, greadU16, greadU32, greadU64, checkedAdd } from "../container.cp";
import { DataDirectory } from "./data_directories.cp";
import { SectionTable } from "./section_table.cp";
import { PeOptions } from "./options.cp";
import { findOffset } from "./utils.cp";

// Control Flow Guard (CFG) flags
pub const IMAGE_GUARD_CF_INSTRUMENTED: u32 = 0x0000_0100;
pub const IMAGE_GUARD_CFW_INSTRUMENTED: u32 = 0x0000_0200;
pub const IMAGE_GUARD_CF_FUNCTION_TABLE_PRESENT: u32 = 0x0000_0400;
pub const IMAGE_GUARD_SECURITY_COOKIE_UNUSED: u32 = 0x0000_0800;
pub const IMAGE_GUARD_PROTECT_DELAYLOAD_IAT: u32 = 0x0000_1000;
pub const IMAGE_GUARD_DELAYLOAD_IAT_IN_ITS_OWN_SECTION: u32 = 0x0000_2000;
pub const IMAGE_GUARD_CF_EXPORT_SUPPRESSION_INFO_PRESENT: u32 = 0x0000_4000;
pub const IMAGE_GUARD_CF_ENABLE_EXPORT_SUPPRESSION: u32 = 0x0000_8000;
pub const IMAGE_GUARD_CF_LONGJUMP_TABLE_PRESENT: u32 = 0x0001_0000;
pub const IMAGE_GUARD_RF_INSTRUMENTED: u32 = 0x0002_0000;
pub const IMAGE_GUARD_RF_ENABLE: u32 = 0x0004_0000;
pub const IMAGE_GUARD_RF_STRICT: u32 = 0x0008_0000;
pub const IMAGE_GUARD_RETPOLINE_PRESENT: u32 = 0x0010_0000;
pub const IMAGE_GUARD_EH_CONTINUATION_TABLE_PRESENT: u32 = 0x0040_0000;

pub struct CodeIntegrity {
    pub flags: u16;
    pub catalog: u16;
    pub catalog_offset: u32;
    pub reserved: u32;
}

/// Unified 32/64-bit PE Load Configuration Directory.
pub struct LoadConfigData {
    pub size: u32;
    pub time_date_stamp: u32;
    pub major_version: u16;
    pub minor_version: u16;
    pub global_flags_clear: u32;
    pub global_flags_set: u32;
    pub critical_section_default_timeout: u32;
    pub decommit_free_block_threshold: u64;
    pub decommit_total_free_threshold: u64;
    pub lock_prefix_table: u64;
    pub maximum_allocation_size: u64;
    pub virtual_memory_threshold: u64;
    pub process_affinity_mask: u64;
    pub process_heap_flags: u32;
    pub csd_version: u16;
    pub dependent_load_flags: u16;
    pub edit_list: u64;
    pub security_cookie: u64;
    pub se_handler_table: u64;
    pub se_handler_count: u64;
    pub guard_cf_check_function_pointer: u64;
    pub guard_cf_dispatch_function_pointer: u64;
    pub guard_cf_function_table: u64;
    pub guard_cf_function_count: u64;
    pub guard_flags: u32;
    pub code_integrity: CodeIntegrity;

    pub static fn parse(
        bytes: []const u8,
        dd: DataDirectory,
        sections: []const SectionTable,
        file_alignment: u32,
        is_64: bool,
        opts: PeOptions,
    ): !LoadConfigData {
        const dir_off = findOffset(@as(usize, dd.virtual_address), sections, file_alignment, opts) orelse return GoblinError.Malformed;
        let off: usize = dir_off + 0;
        const sz = try greadU32(bytes, *off, LE);
        const struct_end = try checkedAdd(dir_off, @as(usize, sz));
        if (struct_end > bytes.len) return GoblinError.BufferTooShort;

        let out = LoadConfigData{
            size: sz,
            time_date_stamp: 0,
            major_version: 0,
            minor_version: 0,
            global_flags_clear: 0,
            global_flags_set: 0,
            critical_section_default_timeout: 0,
            decommit_free_block_threshold: 0,
            decommit_total_free_threshold: 0,
            lock_prefix_table: 0,
            maximum_allocation_size: 0,
            virtual_memory_threshold: 0,
            process_affinity_mask: 0,
            process_heap_flags: 0,
            csd_version: 0,
            dependent_load_flags: 0,
            edit_list: 0,
            security_cookie: 0,
            se_handler_table: 0,
            se_handler_count: 0,
            guard_cf_check_function_pointer: 0,
            guard_cf_dispatch_function_pointer: 0,
            guard_cf_function_table: 0,
            guard_cf_function_count: 0,
            guard_flags: 0,
            code_integrity: CodeIntegrity{ flags: 0, catalog: 0, catalog_offset: 0, reserved: 0 },
        };

        if (off + 20 > struct_end) return out;
        out.time_date_stamp = try greadU32(bytes, *off, LE);
        out.major_version = try greadU16(bytes, *off, LE);
        out.minor_version = try greadU16(bytes, *off, LE);
        out.global_flags_clear = try greadU32(bytes, *off, LE);
        out.global_flags_set = try greadU32(bytes, *off, LE);
        out.critical_section_default_timeout = try greadU32(bytes, *off, LE);

        if (is_64) {
            if (off + 48 <= struct_end) {
                out.decommit_free_block_threshold = try greadU64(bytes, *off, LE);
                out.decommit_total_free_threshold = try greadU64(bytes, *off, LE);
                out.lock_prefix_table = try greadU64(bytes, *off, LE);
                out.maximum_allocation_size = try greadU64(bytes, *off, LE);
                out.virtual_memory_threshold = try greadU64(bytes, *off, LE);
                out.process_affinity_mask = try greadU64(bytes, *off, LE);
            }
            if (off + 8 <= struct_end) {
                out.process_heap_flags = try greadU32(bytes, *off, LE);
                out.csd_version = try greadU16(bytes, *off, LE);
                out.dependent_load_flags = try greadU16(bytes, *off, LE);
            }
            if (off + 32 <= struct_end) {
                out.edit_list = try greadU64(bytes, *off, LE);
                out.security_cookie = try greadU64(bytes, *off, LE);
                out.se_handler_table = try greadU64(bytes, *off, LE);
                out.se_handler_count = try greadU64(bytes, *off, LE);
            }
            if (off + 36 <= struct_end) {
                out.guard_cf_check_function_pointer = try greadU64(bytes, *off, LE);
                out.guard_cf_dispatch_function_pointer = try greadU64(bytes, *off, LE);
                out.guard_cf_function_table = try greadU64(bytes, *off, LE);
                out.guard_cf_function_count = try greadU64(bytes, *off, LE);
                out.guard_flags = try greadU32(bytes, *off, LE);
            }
        } else {
            if (off + 28 <= struct_end) {
                out.decommit_free_block_threshold = @as(u64, try greadU32(bytes, *off, LE));
                out.decommit_total_free_threshold = @as(u64, try greadU32(bytes, *off, LE));
                out.lock_prefix_table = @as(u64, try greadU32(bytes, *off, LE));
                out.maximum_allocation_size = @as(u64, try greadU32(bytes, *off, LE));
                out.virtual_memory_threshold = @as(u64, try greadU32(bytes, *off, LE));
                out.process_heap_flags = try greadU32(bytes, *off, LE);
                out.process_affinity_mask = @as(u64, try greadU32(bytes, *off, LE));
            }
            if (off + 4 <= struct_end) {
                out.csd_version = try greadU16(bytes, *off, LE);
                out.dependent_load_flags = try greadU16(bytes, *off, LE);
            }
            if (off + 16 <= struct_end) {
                out.edit_list = @as(u64, try greadU32(bytes, *off, LE));
                out.security_cookie = @as(u64, try greadU32(bytes, *off, LE));
                out.se_handler_table = @as(u64, try greadU32(bytes, *off, LE));
                out.se_handler_count = @as(u64, try greadU32(bytes, *off, LE));
            }
            if (off + 20 <= struct_end) {
                out.guard_cf_check_function_pointer = @as(u64, try greadU32(bytes, *off, LE));
                out.guard_cf_dispatch_function_pointer = @as(u64, try greadU32(bytes, *off, LE));
                out.guard_cf_function_table = @as(u64, try greadU32(bytes, *off, LE));
                out.guard_cf_function_count = @as(u64, try greadU32(bytes, *off, LE));
                out.guard_flags = try greadU32(bytes, *off, LE);
            }
        }

        if (off + 12 <= struct_end) {
            out.code_integrity.flags = try greadU16(bytes, *off, LE);
            out.code_integrity.catalog = try greadU16(bytes, *off, LE);
            out.code_integrity.catalog_offset = try greadU32(bytes, *off, LE);
            out.code_integrity.reserved = try greadU32(bytes, *off, LE);
        }

        return out;
    }

    pub fn isCfgEnabled(): bool {
        return (_.guard_flags & IMAGE_GUARD_CF_INSTRUMENTED) != 0;
    }
}
