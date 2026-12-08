// goblin/src/hint.cp — Magic byte peeking and binary format hint detection

import { GoblinError } from "./error.cp";
import { LE, BE, preadU16, preadU32, preadU64, bytesEqual } from "./container.cp";

pub const ELF_MAG: [4]u8 = [0x7f, 'E', 'L', 'F'];
pub const ELF_EI_CLASS: usize = 4;
pub const ELF_EI_DATA: usize = 5;
pub const ELF_CLASS_32: u8 = 1;
pub const ELF_CLASS_64: u8 = 2;
pub const ELF_DATA_2LSB: u8 = 1;

pub const ARCHIVE_MAG: [8]u8 = ['!', '<', 'a', 'r', 'c', 'h', '>', 0x0a];

pub const DOS_MAGIC: u16 = 0x5a4d;
pub const TE_MAGIC: u16 = 0x5a56;
pub const COFF_MACHINE_X86: u16 = 0x014c;
pub const COFF_MACHINE_X86_64: u16 = 0x8664;
pub const COFF_MACHINE_ARM64: u16 = 0xaa64;

pub const MH_MAGIC: u32 = 0xfeedface;
pub const MH_CIGAM: u32 = 0xcefaedfe;
pub const MH_MAGIC_64: u32 = 0xfeedfacf;
pub const MH_CIGAM_64: u32 = 0xcffaedfe;
pub const FAT_MAGIC: u32 = 0xcafebabe;
pub const FAT_CIGAM: u32 = 0xbebafeca;
pub const FAT_MAGIC_64: u32 = 0xcafebabf;
pub const FAT_CIGAM_64: u32 = 0xbfbafeca;

/// Information obtained from a peek `Hint`.
pub struct HintData {
    pub is_lsb: bool;
    pub is_64: bool?;

    pub static fn defaultData(): HintData {
        return HintData{ is_lsb: false, is_64: null };
    }
}

/// A hint at the underlying binary format for 16 bytes of arbitrary data.
pub union(enum) Hint {
    Elf: HintData,
    Mach: HintData,
    MachFat: usize,
    PE: void,
    TE: void,
    COFF: void,
    Archive: void,
    Unknown: u64,
}

/// Extracts the first 16 bytes of `bytes` if at least 16 bytes are available.
pub fn takeHintBytes(bytes: []const u8): ([16]u8)? {
    if (bytes.len < 16) return null;
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) {
        out[i] = bytes[i];
        i += 1;
    }
    return out;
}

/// Peeks at Mach-O / Fat Mach-O magic bytes.
pub fn peekMachBytes(bytes: [16]u8): !Hint {
    const slice = bytes[0..16];
    const magic_be = try preadU32(slice, 0, BE);
    switch (magic_be) {
        FAT_MAGIC, FAT_MAGIC_64 => {
            const nfat = try preadU32(slice, 4, BE);
            return Hint{ MachFat: @as(usize, nfat) };
        },
        MH_CIGAM_64 => {
            return Hint{ Mach: HintData{ is_lsb: true, is_64: true } };
        },
        MH_CIGAM => {
            return Hint{ Mach: HintData{ is_lsb: true, is_64: false } };
        },
        MH_MAGIC_64 => {
            return Hint{ Mach: HintData{ is_lsb: false, is_64: true } };
        },
        MH_MAGIC => {
            return Hint{ Mach: HintData{ is_lsb: false, is_64: false } };
        },
        else => {
            const unknown_magic = try preadU64(slice, 0, LE);
            return Hint{ Unknown: unknown_magic };
        },
    }
}

/// Peeks at 16 bytes of a binary and returns a format `Hint`.
pub fn peekBytes(bytes: [16]u8): !Hint {
    const slice = bytes[0..16];
    if (bytesEqual(slice[0..4], ELF_MAG[0..4])) {
        const elf_class = bytes[ELF_EI_CLASS];
        const is_lsb = bytes[ELF_EI_DATA] == ELF_DATA_2LSB;
        let is_64: bool? = null;
        if (elf_class == ELF_CLASS_64) {
            is_64 = true;
        } else if (elf_class == ELF_CLASS_32) {
            is_64 = false;
        }
        return Hint{ Elf: HintData{ is_lsb: is_lsb, is_64: is_64 } };
    }
    if (bytesEqual(slice[0..8], ARCHIVE_MAG[0..8])) {
        return Hint.Archive;
    }
    const magic16 = try preadU16(slice, 0, LE);
    switch (magic16) {
        DOS_MAGIC => return Hint.PE,
        TE_MAGIC => return Hint.TE,
        COFF_MACHINE_X86, COFF_MACHINE_X86_64, COFF_MACHINE_ARM64 => return Hint.COFF,
        else => return peekMachBytes(bytes),
    }
}

/// Peeks at a byte slice (requires at least 16 bytes).
pub fn peekSlice(bytes: []const u8): !Hint {
    if (hint_bytes := takeHintBytes(bytes)) {
        return peekBytes(hint_bytes);
    }
    return GoblinError.Malformed;
}

/// Returns a human-readable format name for a `Hint`.
pub fn hintName(hint: Hint): []const u8 {
    switch (hint) {
        Hint.Elf => return "ELF",
        Hint.Mach => return "Mach-O",
        Hint.MachFat => return "Mach-O Fat",
        Hint.PE => return "PE",
        Hint.TE => return "TE",
        Hint.COFF => return "COFF",
        Hint.Archive => return "Archive",
        Hint.Unknown => return "Unknown",
    }
}
