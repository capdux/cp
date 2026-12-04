// Source: crates.io/object (https://github.com/gimli-rs/object)
// Apple dyld shared cache reader mirroring `object::read::macho::dyld_cache`.

import { Architecture, Endianness } from "../common.cp";
import { ReadObjError, bytesStartsWith, trimNulBytes } from "./mod.cp";
import { machoReadU32, machoReadU64 } from "./macho_file.cp";

const FEATURE_OBJECT_MACHO: bool = true;

/// Magic prefix of an Apple dyld shared cache (`"dyld_v1 "`).
pub const DYLD_CACHE_MAGIC_PREFIX: [8]u8 = [0x64, 0x79, 0x6C, 0x64, 0x5F, 0x76, 0x31, 0x20];

/// Parsed `DyldCacheMappingInfo` entry (32 bytes).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedDyldMapping {
    /// Virtual address of the mapping.
    pub address: u64 = 0,
    /// Size of the mapping in bytes.
    pub size: u64 = 0,
    /// File offset of the mapping.
    pub file_offset: u64 = 0,
    /// Maximum VM protection.
    pub max_prot: u32 = 0,
    /// Initial VM protection.
    pub init_prot: u32 = 0,

    /// Parse a 32-byte mapping record at `off`.
    pub static fn parse(data: []const u8, off: usize, endian: Endianness): ReadObjError!ParsedDyldMapping {
        if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
        return ParsedDyldMapping {
            address: machoReadU64(data, off, endian)?,
            size: machoReadU64(data, off + 8, endian)?,
            file_offset: machoReadU64(data, off + 16, endian)?,
            max_prot: machoReadU32(data, off + 24, endian)?,
            init_prot: machoReadU32(data, off + 28, endian)?,
        };
    }
}

/// Parsed `DyldCacheImageInfo` entry (32 bytes).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct ParsedDyldImage {
    /// Virtual address of the image's Mach-O header.
    pub address: u64 = 0,
    /// Modification timestamp.
    pub mod_time: u64 = 0,
    /// Inode number.
    pub inode: u64 = 0,
    /// File offset of the NUL-terminated dylib install path.
    pub path_file_offset: u32 = 0,
    /// Resolved dylib install path bytes.
    pub path: []const u8,

    /// Parse a 32-byte image info record at `off`.
    pub static fn parse(data: []const u8, off: usize, endian: Endianness): ReadObjError!ParsedDyldImage {
        if (off + 32 > data.len) { return ReadObjError.UnexpectedEof; }
        const path_off = machoReadU32(data, off + 24, endian)?;
        let p_slice = data[0..0];
        if ((path_off as usize) < data.len) {
            let end = path_off as usize;
            while (end < data.len && data[end] != 0) { end += 1; }
            p_slice = data[(path_off as usize)..end];
        }
        return ParsedDyldImage {
            address: machoReadU64(data, off, endian)?,
            mod_time: machoReadU64(data, off + 8, endian)?,
            inode: machoReadU64(data, off + 16, endian)?,
            path_file_offset: path_off,
            path: p_slice,
        };
    }
}

/// A parsed Apple dyld shared cache (`object::read::macho::DyldCache`).
@cfg(FEATURE_OBJECT_MACHO)
@[derive(Clone, Copy, Debug)]
pub struct DyldCache {
    /// Raw cache file bytes.
    pub data: []const u8,
    /// 16-byte magic header (e.g., `dyld_v1   arm64e`).
    pub magic: [16]u8,
    /// Detected endianness.
    pub endian: Endianness = Endianness.Little,
    /// File offset of the mappings array.
    pub mapping_offset: u32 = 0,
    /// Number of mappings.
    pub mapping_count: u32 = 0,
    /// File offset of the images array.
    pub images_offset: u32 = 0,
    /// Number of images.
    pub images_count: u32 = 0,
    /// Base virtual address of the shared cache.
    pub dyld_base_address: u64 = 0,

    /// Parse a dyld shared cache header from `data`.
    pub static fn parse(data: []const u8): ReadObjError!DyldCache {
        if (data.len < 48) { return ReadObjError.UnexpectedEof; }
        if (!bytesStartsWith(data, DYLD_CACHE_MAGIC_PREFIX[0..8])) {
            return ReadObjError.InvalidMagic;
        }
        let m: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            m[i] = data[i];
            i += 1;
        }
        const end = Endianness.Little;
        return DyldCache {
            data: data,
            magic: m,
            endian: end,
            mapping_offset: machoReadU32(data, 16, end)?,
            mapping_count: machoReadU32(data, 20, end)?,
            images_offset: machoReadU32(data, 24, end)?,
            images_count: machoReadU32(data, 28, end)?,
            dyld_base_address: machoReadU64(data, 32, end)?,
        };
    }

    /// Return the architecture suffix embedded in the 16-byte magic string.
    pub fn architectureName(): []const u8 {
        let start: usize = 8;
        while (start < 16 && _.magic[start] == 0x20) {
            start += 1;
        }
        return trimNulBytes(_.magic[start..16]);
    }

    /// Parse the `idx`-th mapping record.
    pub fn mappingAt(idx: usize): ReadObjError!ParsedDyldMapping? {
        if (idx >= (_.mapping_count as usize)) { return null; }
        const off = (_.mapping_offset as usize) + idx * 32;
        return ParsedDyldMapping.parse(_.data, off, _.endian);
    }

    /// Parse the `idx`-th image record.
    pub fn imageAt(idx: usize): ReadObjError!ParsedDyldImage? {
        if (idx >= (_.images_count as usize)) { return null; }
        const off = (_.images_offset as usize) + idx * 32;
        return ParsedDyldImage.parse(_.data, off, _.endian);
    }

    /// Translate a virtual address inside the shared cache to a file offset.
    pub fn addressToFileOffset(addr: u64): ReadObjError!u64? {
        let i: usize = 0;
        while (i < (_.mapping_count as usize)) {
            const m_opt = _.mappingAt(i)?;
            if (m_opt != null) {
                const m = m_opt ?? ParsedDyldMapping {};
                if (addr >= m.address && addr < m.address + m.size) {
                    return m.file_offset + (addr - m.address);
                }
            }
            i += 1;
        }
        return null;
    }
}
