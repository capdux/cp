// goblin/src/mach/dyld_cache.cp — Apple dyld_shared_cache Header, Mappings, and Image Info Parser

import { GoblinError } from "../error.cp";
import { LE, greadU32, greadU64, greadSlice, preadCStr, checkedAdd, checkedMul, startsWith } from "../container.cp";

pub const DYLD_CACHE_MAGIC_PREFIX: []const u8 = "dyld_v1 ";
pub const SIZEOF_DYLD_CACHE_MAPPING_INFO: usize = 32;
pub const SIZEOF_DYLD_CACHE_IMAGE_INFO: usize = 32;

/// Apple `dyld_cache_header` core fields (first 128 bytes).
pub struct DyldCacheHeader {
    pub magic: [16]u8;
    pub mapping_offset: u32;
    pub mapping_count: u32;
    pub images_offset: u32;
    pub images_count: u32;
    pub dyld_base_address: u64;
    pub code_signature_offset: u64;
    pub code_signature_size: u64;
    pub slide_info_offset_unused: u64;
    pub slide_info_size_unused: u64;
    pub local_symbols_offset: u64;
    pub local_symbols_size: u64;
    pub uuid: [16]u8;

    pub static fn parse(bytes: []const u8): !DyldCacheHeader {
        if (bytes.len < 104) return GoblinError.BufferTooShort;
        let off: usize = 0;
        const raw_magic = try greadSlice(bytes, *off, 16);
        if (!startsWith(raw_magic, DYLD_CACHE_MAGIC_PREFIX)) {
            return GoblinError.BadMagic;
        }
        let magic: [16]u8 = [0; 16];
        @memcpy(magic[0..16], raw_magic);
        const mapping_offset = try greadU32(bytes, *off, LE);
        const mapping_count = try greadU32(bytes, *off, LE);
        const images_offset = try greadU32(bytes, *off, LE);
        const images_count = try greadU32(bytes, *off, LE);
        const dyld_base_address = try greadU64(bytes, *off, LE);
        const code_sig_off = try greadU64(bytes, *off, LE);
        const code_sig_sz = try greadU64(bytes, *off, LE);
        const slide_off = try greadU64(bytes, *off, LE);
        const slide_sz = try greadU64(bytes, *off, LE);
        const local_off = try greadU64(bytes, *off, LE);
        const local_sz = try greadU64(bytes, *off, LE);
        const raw_uuid = try greadSlice(bytes, *off, 16);
        let uuid: [16]u8 = [0; 16];
        @memcpy(uuid[0..16], raw_uuid);
        return DyldCacheHeader{
            magic: magic,
            mapping_offset: mapping_offset,
            mapping_count: mapping_count,
            images_offset: images_offset,
            images_count: images_count,
            dyld_base_address: dyld_base_address,
            code_signature_offset: code_sig_off,
            code_signature_size: code_sig_sz,
            slide_info_offset_unused: slide_off,
            slide_info_size_unused: slide_sz,
            local_symbols_offset: local_off,
            local_symbols_size: local_sz,
            uuid: uuid,
        };
    }

    pub fn archStr(*_): []const u8 {
        let end: usize = 16;
        while (end > 8 and (_.magic[end - 1] == 0 or _.magic[end - 1] == ' ')) {
            end -= 1;
        }
        let start: usize = 8;
        while (start < end and _.magic[start] == ' ') {
            start += 1;
        }
        return _.magic[start..end];
    }
}

/// 32-byte `dyld_cache_mapping_info`.
pub struct DyldCacheMappingInfo {
    pub address: u64;
    pub size: u64;
    pub file_offset: u64;
    pub max_prot: u32;
    pub init_prot: u32;

    pub static fn parse(bytes: []const u8, offset: *usize): !DyldCacheMappingInfo {
        const end = try checkedAdd(offset.*, SIZEOF_DYLD_CACHE_MAPPING_INFO);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const address = try greadU64(bytes, offset, LE);
        const size = try greadU64(bytes, offset, LE);
        const file_offset = try greadU64(bytes, offset, LE);
        const max_prot = try greadU32(bytes, offset, LE);
        const init_prot = try greadU32(bytes, offset, LE);
        return DyldCacheMappingInfo{
            address: address,
            size: size,
            file_offset: file_offset,
            max_prot: max_prot,
            init_prot: init_prot,
        };
    }

    pub fn containsAddress(addr: u64): bool {
        return addr >= _.address and addr < _.address +| _.size;
    }
}

/// 32-byte `dyld_cache_image_info`.
pub struct DyldCacheImageInfo {
    pub address: u64;
    pub mod_time: u64;
    pub inode: u64;
    pub path_file_offset: u32;
    pub pad: u32;
    pub path: []const u8;

    pub static fn parse(bytes: []const u8, offset: *usize): !DyldCacheImageInfo {
        const end = try checkedAdd(offset.*, SIZEOF_DYLD_CACHE_IMAGE_INFO);
        if (end > bytes.len) return GoblinError.BufferTooShort;
        const address = try greadU64(bytes, offset, LE);
        const mod_time = try greadU64(bytes, offset, LE);
        const inode = try greadU64(bytes, offset, LE);
        const path_off = try greadU32(bytes, offset, LE);
        const pad = try greadU32(bytes, offset, LE);
        const path = if (@as(usize, path_off) < bytes.len) preadCStr(bytes, @as(usize, path_off)) catch "" else "";
        return DyldCacheImageInfo{
            address: address,
            mod_time: mod_time,
            inode: inode,
            path_file_offset: path_off,
            pad: pad,
            path: path,
        };
    }
}

pub fn parseDyldCacheMappings(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    hdr: DyldCacheHeader,
): !std.ArrayListUnmanaged(DyldCacheMappingInfo) {
    let out = std.ArrayListUnmanaged(DyldCacheMappingInfo).empty;
    errdefer out.deinit(allocator);
    const total = try checkedMul(@as(usize, hdr.mapping_count), SIZEOF_DYLD_CACHE_MAPPING_INFO);
    const end = try checkedAdd(@as(usize, hdr.mapping_offset), total);
    if (end > bytes.len) return GoblinError.BufferTooShort;
    let cur: usize = @as(usize, hdr.mapping_offset);
    let i: u32 = 0;
    while (i < hdr.mapping_count) {
        const m = try DyldCacheMappingInfo.parse(bytes, *cur);
        out.append(allocator, m) catch return GoblinError.OutOfMemory;
        i += 1;
    }
    return out;
}

pub fn parseDyldCacheImages(
    allocator: std.mem.Allocator,
    bytes: []const u8,
    hdr: DyldCacheHeader,
): !std.ArrayListUnmanaged(DyldCacheImageInfo) {
    let out = std.ArrayListUnmanaged(DyldCacheImageInfo).empty;
    errdefer out.deinit(allocator);
    const total = try checkedMul(@as(usize, hdr.images_count), SIZEOF_DYLD_CACHE_IMAGE_INFO);
    const end = try checkedAdd(@as(usize, hdr.images_offset), total);
    if (end > bytes.len) return GoblinError.BufferTooShort;
    let cur: usize = @as(usize, hdr.images_offset);
    let i: u32 = 0;
    while (i < hdr.images_count) {
        const img = try DyldCacheImageInfo.parse(bytes, *cur);
        out.append(allocator, img) catch return GoblinError.OutOfMemory;
        i += 1;
    }
    return out;
}
