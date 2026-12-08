// goblin/src/pe/load_config_ext.cp — Extended Load Config (DVRT, CHPE/ARM64EC, Enclave Config)

import { GoblinError } from "../error.cp";
import { LE, greadU16, greadU32, greadU64, greadSlice, checkedAdd } from "../container.cp";

// Dynamic Value Relocation Table (DVRT) symbols
pub const IMAGE_DYNAMIC_RELOCATION_GUARD_RF_PROLOGUE: u64 = 0x0000_0001;
pub const IMAGE_DYNAMIC_RELOCATION_GUARD_RF_EPILOGUE: u64 = 0x0000_0002;
pub const IMAGE_DYNAMIC_RELOCATION_GUARD_IMPORT_CONTROL_TRANSFER: u64 = 0x0000_0003;
pub const IMAGE_DYNAMIC_RELOCATION_GUARD_INDIR_CONTROL_TRANSFER: u64 = 0x0000_0004;
pub const IMAGE_DYNAMIC_RELOCATION_GUARD_SWITCHTABLE_BRANCH: u64 = 0x0000_0005;
pub const IMAGE_DYNAMIC_RELOCATION_ARM64X: u64 = 0x0000_0006;
pub const IMAGE_DYNAMIC_RELOCATION_FUNCTION_OVERRIDE: u64 = 0x0000_0007;

// Enclave policy flags
pub const IMAGE_ENCLAVE_POLICY_DEBUGGABLE: u32 = 0x0000_0001;
pub const IMAGE_ENCLAVE_FLAG_PRIMARY_IMAGE: u32 = 0x0000_0001;

// Enclave import match types
pub const IMAGE_ENCLAVE_IMPORT_MATCH_NONE: u32 = 0x0000_0000;
pub const IMAGE_ENCLAVE_IMPORT_MATCH_UNIQUE_ID: u32 = 0x0000_0001;
pub const IMAGE_ENCLAVE_IMPORT_MATCH_AUTHOR_ID: u32 = 0x0000_0002;
pub const IMAGE_ENCLAVE_IMPORT_MATCH_FAMILY_ID: u32 = 0x0000_0003;
pub const IMAGE_ENCLAVE_IMPORT_MATCH_IMAGE_ID: u32 = 0x0000_0004;

/// Dynamic Value Relocation Table Header (`IMAGE_DYNAMIC_RELOCATION_TABLE`, 8 bytes).
pub struct DynamicRelocationTableHeader {
    pub version: u32;
    pub size: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !DynamicRelocationTableHeader {
        const version = try greadU32(bytes, offset, LE);
        const size = try greadU32(bytes, offset, LE);
        return DynamicRelocationTableHeader{ version: version, size: size };
    }
}

/// A single Dynamic Relocation entry header (v1).
pub struct DynamicRelocationEntry {
    pub symbol: u64;
    pub base_reloc_size: u32;

    pub static fn parse(bytes: []const u8, offset: *usize, is_64: bool): !DynamicRelocationEntry {
        const sym: u64 = if (is_64)
            try greadU64(bytes, offset, LE)
        else
            @as(u64, try greadU32(bytes, offset, LE));
        const sz = try greadU32(bytes, offset, LE);
        return DynamicRelocationEntry{ symbol: sym, base_reloc_size: sz };
    }
}

/// CHPE / ARM64EC Metadata Header (`IMAGE_CHPE_METADATA_X86` / `IMAGE_ARM64EC_METADATA`).
pub struct ChpeMetadata {
    pub version: u32;
    pub chpe_code_address_range_offset: u32;
    pub chpe_code_address_range_count: u32;
    pub wow_a64_exception_handler_function_pointer: u32;
    pub wow_a64_dispatch_call_function_pointer: u32;
    pub wow_a64_dispatch_indirect_call_function_pointer: u32;
    pub wow_a64_dispatch_indirect_call_cfg_function_pointer: u32;
    pub wow_a64_dispatch_ret_function_pointer: u32;
    pub wow_a64_dispatch_ret_leaf_function_pointer: u32;
    pub wow_a64_dispatch_jump_function_pointer: u32;

    pub static fn parse(bytes: []const u8, offset: usize): !ChpeMetadata {
        const end = try checkedAdd(offset, 40);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const version = try greadU32(bytes, *off, LE);
        const range_off = try greadU32(bytes, *off, LE);
        const range_cnt = try greadU32(bytes, *off, LE);
        const exc_fp = try greadU32(bytes, *off, LE);
        const call_fp = try greadU32(bytes, *off, LE);
        const ind_fp = try greadU32(bytes, *off, LE);
        const ind_cfg_fp = try greadU32(bytes, *off, LE);
        const ret_fp = try greadU32(bytes, *off, LE);
        const ret_leaf_fp = try greadU32(bytes, *off, LE);
        const jmp_fp = try greadU32(bytes, *off, LE);
        return ChpeMetadata{
            version: version,
            chpe_code_address_range_offset: range_off,
            chpe_code_address_range_count: range_cnt,
            wow_a64_exception_handler_function_pointer: exc_fp,
            wow_a64_dispatch_call_function_pointer: call_fp,
            wow_a64_dispatch_indirect_call_function_pointer: ind_fp,
            wow_a64_dispatch_indirect_call_cfg_function_pointer: ind_cfg_fp,
            wow_a64_dispatch_ret_function_pointer: ret_fp,
            wow_a64_dispatch_ret_leaf_function_pointer: ret_leaf_fp,
            wow_a64_dispatch_jump_function_pointer: jmp_fp,
        };
    }
}

/// Windows VBS Enclave Configuration (`IMAGE_ENCLAVE_CONFIG64` / `32`).
pub struct ImageEnclaveConfig {
    pub size: u32;
    pub minimum_required_config_size: u32;
    pub policy_flags: u32;
    pub number_of_imports: u32;
    pub import_list: u32;
    pub import_entry_size: u32;
    pub family_id: [16]u8;
    pub image_id: [16]u8;
    pub image_version: u32;
    pub security_version: u32;
    pub enclave_size: u64;
    pub number_of_threads: u32;
    pub enclave_flags: u32;

    pub static fn parse(bytes: []const u8, offset: usize, is_64: bool): !ImageEnclaveConfig {
        const min_sz: usize = if (is_64) 80 else 76;
        const end = try checkedAdd(offset, min_sz);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const size = try greadU32(bytes, *off, LE);
        const min_req = try greadU32(bytes, *off, LE);
        const policy_flags = try greadU32(bytes, *off, LE);
        const num_imports = try greadU32(bytes, *off, LE);
        const import_list = try greadU32(bytes, *off, LE);
        const import_entry_size = try greadU32(bytes, *off, LE);
        const raw_fam = try greadSlice(bytes, *off, 16);
        let family_id: [16]u8 = [0; 16];
        @memcpy(family_id[0..16], raw_fam);
        const raw_img = try greadSlice(bytes, *off, 16);
        let image_id: [16]u8 = [0; 16];
        @memcpy(image_id[0..16], raw_img);
        const image_version = try greadU32(bytes, *off, LE);
        const security_version = try greadU32(bytes, *off, LE);
        const enclave_size: u64 = if (is_64)
            try greadU64(bytes, *off, LE)
        else
            @as(u64, try greadU32(bytes, *off, LE));
        const number_of_threads = try greadU32(bytes, *off, LE);
        const enclave_flags = try greadU32(bytes, *off, LE);
        return ImageEnclaveConfig{
            size: size,
            minimum_required_config_size: min_req,
            policy_flags: policy_flags,
            number_of_imports: num_imports,
            import_list: import_list,
            import_entry_size: import_entry_size,
            family_id: family_id,
            image_id: image_id,
            image_version: image_version,
            security_version: security_version,
            enclave_size: enclave_size,
            number_of_threads: number_of_threads,
            enclave_flags: enclave_flags,
        };
    }

    pub fn isDebuggable(): bool {
        return (_.policy_flags & IMAGE_ENCLAVE_POLICY_DEBUGGABLE) != 0;
    }

    pub fn isPrimaryImage(): bool {
        return (_.enclave_flags & IMAGE_ENCLAVE_FLAG_PRIMARY_IMAGE) != 0;
    }
}
