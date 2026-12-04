// Source: crates.io/object (https://github.com/gimli-rs/object)
// Unix/GNU/BSD/AIX archive binary format definitions mirroring `object::archive`.

const FEATURE_OBJECT_ARCHIVE: bool = true;

/// File identification bytes stored at the beginning of the file.
pub const ARCHIVE_MAGIC: [8]u8 = [0x21, 0x3C, 0x61, 0x72, 0x63, 0x68, 0x3E, 0x0A];

/// File identification bytes at the beginning of AIX big archive.
pub const ARCHIVE_AIX_BIG_MAGIC: [8]u8 = [0x3C, 0x62, 0x69, 0x67, 0x61, 0x66, 0x3E, 0x0A];

/// File identification bytes stored at the beginning of a thin archive.
///
/// A thin archive only contains a symbol table and file names.
pub const ARCHIVE_THIN_MAGIC: [8]u8 = [0x21, 0x3C, 0x74, 0x68, 0x69, 0x6E, 0x3E, 0x0A];

/// The terminator for each archive member header.
pub const ARCHIVE_TERMINATOR: [2]u8 = [0x60, 0x0A];

/// The header at the start of an archive member.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ArchiveHeader {
    /// The file name.
    pub name: [16]u8,
    /// File modification timestamp in decimal.
    pub date: [12]u8,
    /// User ID in decimal.
    pub uid: [6]u8,
    /// Group ID in decimal.
    pub gid: [6]u8,
    /// File mode in octal.
    pub mode: [8]u8,
    /// File size in decimal.
    pub size: [10]u8,
    /// Must be equal to `TERMINATOR`.
    pub terminator: [2]u8,
}

/// The header at the start of an AIX big archive member, without name.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ArchiveAixHeader {
    /// File member size in decimal.
    pub size: [20]u8,
    /// Next member offset in decimal.
    pub nxtmem: [20]u8,
    /// Previous member offset in decimal.
    pub prvmem: [20]u8,
    /// File member date in decimal.
    pub date: [12]u8,
    /// File member user id in decimal.
    pub uid: [12]u8,
    /// File member group id in decimal.
    pub gid: [12]u8,
    /// File member mode in octal.
    pub mode: [12]u8,
    /// File member name length in decimal.
    pub namlen: [4]u8,
}

/// The AIX big archive's fixed length header at file beginning.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ArchiveAixFileHeader {
    /// Archive magic string.
    pub magic: [8]u8,
    /// Offset of member table.
    pub memoff: [20]u8,
    /// Offset of global symbol table.
    pub gstoff: [20]u8,
    /// Offset of global symbol table for 64-bit objects.
    pub gst64off: [20]u8,
    /// Offset of first member.
    pub fstmoff: [20]u8,
    /// Offset of last member.
    pub lstmoff: [20]u8,
    /// Offset of first member on free list.
    pub freeoff: [20]u8,
}

/// Offset of a member in an AIX big archive.
///
/// This is used in the member index.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ArchiveAixMemberOffset {
    /// Underlying binary value.
    pub value: [20]u8,
}
