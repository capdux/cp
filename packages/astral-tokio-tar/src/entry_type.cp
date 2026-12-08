// TAR entry type flags (POSIX UStar, GNU extensions, PAX, Solaris).
const std = @import("std");

/// Indicates the type of filesystem object or metadata record described by a TAR header.
pub const EntryType = union(enum) {
    /// Regular file (`b'0'` or `b'\0'`).
    Regular: void,
    /// Hard link (`b'1'`).
    Link: void,
    /// Symbolic link (`b'2'`).
    Symlink: void,
    /// Character special device (`b'3'`).
    Char: void,
    /// Block special device (`b'4'`).
    Block: void,
    /// Directory (`b'5'`).
    Directory: void,
    /// Named pipe / FIFO (`b'6'`).
    Fifo: void,
    /// Contiguous high-performance regular file (`b'7'`).
    Continuous: void,
    /// GNU extension: long file name (`b'L'`).
    GNULongName: void,
    /// GNU extension: long link target name (`b'K'`).
    GNULongLink: void,
    /// GNU extension: sparse file (`b'S'`).
    GNUSparse: void,
    /// POSIX PAX global extended header (`b'g'`).
    XGlobalHeader: void,
    /// POSIX PAX local extended header (`b'x'`).
    XHeader: void,
    /// Solaris extended header (`b'X'`).
    SolarisXHeader: void,
    /// Unknown / vendor-specific type flag byte.
    Other: u8,

    /// Parses a raw TAR header typeflag byte into an `EntryType`.
    pub static fn fromByte(byte: u8): EntryType {
        return switch (byte) {
            0, '0' => .Regular,
            '1' => .Link,
            '2' => .Symlink,
            '3' => .Char,
            '4' => .Block,
            '5' => .Directory,
            '6' => .Fifo,
            '7' => .Continuous,
            'x' => .XHeader,
            'g' => .XGlobalHeader,
            'X' => .SolarisXHeader,
            'L' => .GNULongName,
            'K' => .GNULongLink,
            'S' => .GNUSparse,
            else => EntryType { .Other = byte },
        };
    }

    /// Converts this `EntryType` back to its canonical TAR header byte.
    pub fn asByte(): u8 {
        return switch (_) {
            .Regular => '0',
            .Link => '1',
            .Symlink => '2',
            .Char => '3',
            .Block => '4',
            .Directory => '5',
            .Fifo => '6',
            .Continuous => '7',
            .XHeader => 'x',
            .XGlobalHeader => 'g',
            .SolarisXHeader => 'X',
            .GNULongName => 'L',
            .GNULongLink => 'K',
            .GNUSparse => 'S',
            .Other => _.Other,
        };
    }

    // Named constructors matching upstream `EntryType::file()`, etc.
    pub static fn file(): EntryType { return .Regular; }
    pub static fn hardLink(): EntryType { return .Link; }
    pub static fn symlink(): EntryType { return .Symlink; }
    pub static fn characterSpecial(): EntryType { return .Char; }
    pub static fn blockSpecial(): EntryType { return .Block; }
    pub static fn dir(): EntryType { return .Directory; }
    pub static fn fifo(): EntryType { return .Fifo; }
    pub static fn contiguous(): EntryType { return .Continuous; }

    // Type predicates matching upstream `EntryType::is_*()`.
    pub fn isFile(): bool { return switch (_) { .Regular => true, else => false }; }
    pub fn isHardLink(): bool { return switch (_) { .Link => true, else => false }; }
    pub fn isSymlink(): bool { return switch (_) { .Symlink => true, else => false }; }
    pub fn isCharacterSpecial(): bool { return switch (_) { .Char => true, else => false }; }
    pub fn isBlockSpecial(): bool { return switch (_) { .Block => true, else => false }; }
    pub fn isDir(): bool { return switch (_) { .Directory => true, else => false }; }
    pub fn isFifo(): bool { return switch (_) { .Fifo => true, else => false }; }
    pub fn isContiguous(): bool { return switch (_) { .Continuous => true, else => false }; }
    pub fn isGnuLongname(): bool { return switch (_) { .GNULongName => true, else => false }; }
    pub fn isGnuLonglink(): bool { return switch (_) { .GNULongLink => true, else => false }; }
    pub fn isGnuSparse(): bool { return switch (_) { .GNUSparse => true, else => false }; }
    pub fn isPaxGlobalExtensions(): bool { return switch (_) { .XGlobalHeader => true, else => false }; }
    pub fn isPaxLocalExtensions(): bool { return switch (_) { .XHeader => true, else => false }; }
    pub fn isSolarisXHeader(): bool { return switch (_) { .SolarisXHeader => true, else => false }; }

    /// Returns true for metadata-only extension records (PAX / GNU longname / GNU longlink).
    pub fn isExtension(): bool {
        return switch (_) {
            .GNULongName, .GNULongLink, .XHeader, .XGlobalHeader, .SolarisXHeader => true,
            else => false,
        };
    }

    pub fn eql(other: EntryType): bool {
        return _.asByte() == other.asByte();
    }

    pub fn name(): []const u8 {
        return switch (_) {
            .Regular => "Regular",
            .Link => "Link",
            .Symlink => "Symlink",
            .Char => "Char",
            .Block => "Block",
            .Directory => "Directory",
            .Fifo => "Fifo",
            .Continuous => "Continuous",
            .GNULongName => "GNULongName",
            .GNULongLink => "GNULongLink",
            .GNUSparse => "GNUSparse",
            .XGlobalHeader => "XGlobalHeader",
            .XHeader => "XHeader",
            .SolarisXHeader => "SolarisXHeader",
            .Other => "Other",
        };
    }
};
