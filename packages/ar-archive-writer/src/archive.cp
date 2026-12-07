// Archive kinds, alignment math, and AIX Big Archive header layout constants
// 1:1 port of crates.io/ar_archive_writer@0.5.5 src/{archive,alignment,math_extras}.rs

/// Maximum member size representable in the 10-digit decimal size field of standard ar headers.
pub const MAX_MEMBER_SIZE: u64 = 9999999999;

/// Standard `ar` archive header length (60 bytes).
pub const AR_HEADER_SIZE: u64 = 60;

/// Fixed-length header size for AIX Big Archive (`<bigaf>\n` + 6 * 20-byte decimal offsets = 128 bytes).
pub const BIG_AR_FIX_LEN_HDR_SIZE: u64 = 128;

/// Fixed prefix size of AIX Big Archive member header (`BigArMemHdrType` = 114 bytes).
pub const BIG_AR_MEM_HDR_SIZE: u64 = 114;

/// Supported archive output formats matching `ar_archive_writer::ArchiveKind`.
pub enum ArchiveKind {
    Gnu,
    Gnu64,
    Bsd,
    Darwin,
    Darwin64,
    Coff,
    AixBig,

    pub fn isDarwin(): bool {
        return _ == .Darwin || _ == .Darwin64;
    }

    pub fn isAixBigArchive(): bool {
        return _ == .AixBig;
    }

    pub fn isCoffArchive(): bool {
        return _ == .Coff;
    }

    pub fn isBsdLike(): bool {
        return _ == .Bsd || _ == .Darwin || _ == .Darwin64;
    }

    pub fn is64BitKind(): bool {
        return _ == .AixBig || _ == .Darwin64 || _ == .Gnu64;
    }
}

/// AIX Big Archive member header layout (114 bytes).
pub struct BigArMemHdrType {
    size: [20]u8,
    next_offset: [20]u8,
    prev_offset: [20]u8,
    last_modified: [12]u8,
    uid: [12]u8,
    gid: [12]u8,
    access_mode: [12]u8,
    name_len: [4]u8,
    terminator: [2]u8,
}

/// AIX Big Archive fixed-length file header (128 bytes).
pub struct FixLenHdr {
    magic: [8]u8,
    mem_offset: [20]u8,
    glob_sym_offset: [20]u8,
    glob_sym64_offset: [20]u8,
    first_child_offset: [20]u8,
    last_child_offset: [20]u8,
    free_offset: [20]u8,
}

/// Returns a multiple of `alignment` needed to store `size` bytes (`alignment` must be power of 2).
pub fn alignTo(size: u64, alignment: u64): u64 {
    return (size + alignment - 1) & ~(alignment - 1);
}

/// Returns the padding needed to advance `value` to the next multiple of `alignment`.
pub fn offsetToAlignment(value: u64, alignment: u64): u64 {
    return alignTo(value, alignment) - value;
}

/// Returns true if `value` is a power of two (nonzero).
pub fn isPowerOf2_64(value: u64): bool {
    return value != 0 && (value & (value - 1)) == 0;
}

/// Returns true if `value` is a power of two (nonzero).
pub fn isPowerOf2_32(value: u32): bool {
    return value != 0 && (value & (value - 1)) == 0;
}

/// Returns true if `kind` is Darwin or Darwin64.
pub fn isDarwin(kind: ArchiveKind): bool {
    return kind.isDarwin();
}

/// Returns true if `kind` is AIX Big Archive.
pub fn isAixBigArchive(kind: ArchiveKind): bool {
    return kind.isAixBigArchive();
}

/// Returns true if `kind` is Windows COFF archive.
pub fn isCoffArchive(kind: ArchiveKind): bool {
    return kind.isCoffArchive();
}

/// Returns true if `kind` uses BSD-style `#1/<len>` headers.
pub fn isBsdLike(kind: ArchiveKind): bool {
    return kind.isBsdLike();
}

/// Returns true if `kind` uses 64-bit symbol table offsets.
pub fn is64BitKind(kind: ArchiveKind): bool {
    return kind.is64BitKind();
}

/// Returns true if a GNU/COFF member name must be stored in the `//` string table.
pub fn useStringTable(thin: bool, name: []const u8): bool {
    if (thin || name.len >= 16) return true;
    for (b of name) {
        if (b == '/') return true;
    }
    return false;
}
