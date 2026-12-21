import { ManagedVec } from "cap:col";
// goblin/src/pe/version_strings.cp — Win32 VS_VERSIONINFO StringFileInfo / VarFileInfo & File Type Tables

import { GoblinError } from "../error.cp";
import { LE, greadU16, checkedAdd, bytesEqual } from "../container.cp";
import { alignUp } from "./utils.cp";
import {
    decodeUtf16LeZ,
    VOS_UNKNOWN,
    VOS_DOS,
    VOS_OS216,
    VOS_OS232,
    VOS_NT,
    VOS_WINCE,
    VOS_NT_WINDOWS32,
    VFT_UNKNOWN,
    VFT_APP,
    VFT_DLL,
    VFT_DRV,
    VFT_FONT,
    VFT_VXD,
    VFT_STATIC_LIB,
} from "./resource_version.cp";

// Driver Subtypes (VFT2_DRV_*)
pub const VFT2_UNKNOWN: u32 = 0x0000_0000;
pub const VFT2_DRV_PRINTER: u32 = 0x0000_0001;
pub const VFT2_DRV_KEYBOARD: u32 = 0x0000_0002;
pub const VFT2_DRV_LANGUAGE: u32 = 0x0000_0003;
pub const VFT2_DRV_DISPLAY: u32 = 0x0000_0004;
pub const VFT2_DRV_MOUSE: u32 = 0x0000_0005;
pub const VFT2_DRV_NETWORK: u32 = 0x0000_0006;
pub const VFT2_DRV_SYSTEM: u32 = 0x0000_0007;
pub const VFT2_DRV_INSTALLABLE: u32 = 0x0000_0008;
pub const VFT2_DRV_SOUND: u32 = 0x0000_0009;
pub const VFT2_DRV_COMM: u32 = 0x0000_000a;
pub const VFT2_DRV_VERSIONED_PRINTER: u32 = 0x0000_000c;

// Font Subtypes (VFT2_FONT_*)
pub const VFT2_FONT_RASTER: u32 = 0x0000_0001;
pub const VFT2_FONT_VECTOR: u32 = 0x0000_0002;
pub const VFT2_FONT_TRUETYPE: u32 = 0x0000_0003;

pub fn vosToStr(vos: u32): []const u8 {
    switch (vos) {
        VOS_UNKNOWN => return "VOS_UNKNOWN",
        VOS_DOS => return "VOS_DOS",
        VOS_OS216 => return "VOS_OS216",
        VOS_OS232 => return "VOS_OS232",
        VOS_NT => return "VOS_NT",
        VOS_WINCE => return "VOS_WINCE",
        VOS_NT_WINDOWS32 => return "VOS_NT_WINDOWS32",
        else => return "VOS_OTHER",
    }
}

pub fn vftToStr(vft: u32): []const u8 {
    switch (vft) {
        VFT_UNKNOWN => return "VFT_UNKNOWN",
        VFT_APP => return "VFT_APP",
        VFT_DLL => return "VFT_DLL",
        VFT_DRV => return "VFT_DRV",
        VFT_FONT => return "VFT_FONT",
        VFT_VXD => return "VFT_VXD",
        VFT_STATIC_LIB => return "VFT_STATIC_LIB",
        else => return "VFT_OTHER",
    }
}

pub fn vft2DrvToStr(vft2: u32): []const u8 {
    switch (vft2) {
        VFT2_UNKNOWN => return "VFT2_UNKNOWN",
        VFT2_DRV_PRINTER => return "VFT2_DRV_PRINTER",
        VFT2_DRV_KEYBOARD => return "VFT2_DRV_KEYBOARD",
        VFT2_DRV_LANGUAGE => return "VFT2_DRV_LANGUAGE",
        VFT2_DRV_DISPLAY => return "VFT2_DRV_DISPLAY",
        VFT2_DRV_MOUSE => return "VFT2_DRV_MOUSE",
        VFT2_DRV_NETWORK => return "VFT2_DRV_NETWORK",
        VFT2_DRV_SYSTEM => return "VFT2_DRV_SYSTEM",
        VFT2_DRV_INSTALLABLE => return "VFT2_DRV_INSTALLABLE",
        VFT2_DRV_SOUND => return "VFT2_DRV_SOUND",
        VFT2_DRV_COMM => return "VFT2_DRV_COMM",
        VFT2_DRV_VERSIONED_PRINTER => return "VFT2_DRV_VERSIONED_PRINTER",
        else => return "VFT2_DRV_OTHER",
    }
}

pub fn vft2FontToStr(vft2: u32): []const u8 {
    switch (vft2) {
        VFT2_FONT_RASTER => return "VFT2_FONT_RASTER",
        VFT2_FONT_VECTOR => return "VFT2_FONT_VECTOR",
        VFT2_FONT_TRUETYPE => return "VFT2_FONT_TRUETYPE",
        else => return "VFT2_FONT_OTHER",
    }
}

/// Key/value string pair inside a Win32 `StringTable` (e.g. `FileDescription`, `ProductVersion`).
pub struct VersionStringEntry {
    pub key: []u8;
    pub value: []u8;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
        unsafe { allocator.free(_.value); }
    }
}

/// Language/Codepage translation entry inside `VarFileInfo`.
pub struct TranslationPair {
    pub language_id: u16;
    pub codepage: u16;
}

/// Parsed Win32 `StringTable` block inside `StringFileInfo`.
pub struct VersionStringTable {
    pub lang_codepage: []u8;
    pub entries: std.ArrayListUnmanaged(VersionStringEntry);
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8, offset: usize): !VersionStringTable {
        if (offset + 6 > bytes.len) return GoblinError.BufferTooShort;
        let off: usize = offset + 0;
        const tbl_len: usize = @as(usize, try greadU16(bytes, *off, LE));
        * = try greadU16(bytes, *off, LE); // wValueLength
        * = try greadU16(bytes, *off, LE); // wType
        const tbl_end = if (offset + tbl_len <= bytes.len) offset + tbl_len else bytes.len;

        const lang_cp = try decodeUtf16LeZ(allocator, bytes[0..tbl_end], *off);
        errdefer { unsafe { allocator.free(lang_cp); } }
        off = alignUp(off, 4);

        let entries = ManagedVec<VersionStringEntry>.init(allocator);
        errdefer {
            let k: usize = 0;
            while (k < entries.items.len) {
                entries.items[k].deinit(allocator);
                k += 1;
            }
            entries.deinit();
        }

        while (off + 6 <= tbl_end) {
            const entry_start = off;
            const elen: usize = @as(usize, try greadU16(bytes, *off, LE));
            const evlen: usize = @as(usize, try greadU16(bytes, *off, LE));
            * = try greadU16(bytes, *off, LE); // wType
            if (elen < 6) break;
            const entry_end = if (entry_start + elen <= tbl_end) entry_start + elen else tbl_end;

            const key = try decodeUtf16LeZ(allocator, bytes[0..entry_end], *off);
            errdefer { unsafe { allocator.free(key); } }
            off = alignUp(off, 4);

            let val: []u8 = unsafe { allocator.alloc(u8, 0) } catch return GoblinError.OutOfMemory;
            if (evlen > 0 and off < entry_end) {
                unsafe { allocator.free(val); }
                val = try decodeUtf16LeZ(allocator, bytes[0..entry_end], *off);
            }

            entries.push(VersionStringEntry{ key: key, value: val }) catch {
                unsafe { allocator.free(key); }
                unsafe { allocator.free(val); }
                return GoblinError.OutOfMemory;
            };
            off = alignUp(entry_end, 4);
        }

        return VersionStringTable{
            lang_codepage: lang_cp,
            entries: entries,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.lang_codepage); }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn get(key_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (bytesEqual(_.entries.items[i].key, key_name)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }
}
