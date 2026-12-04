// Source: crates.io/object (https://github.com/gimli-rs/object)
// Unix/GNU/BSD/COFF/AIX archive file parser mirroring `object::read::archive`.

import {
    ARCHIVE_AIX_BIG_MAGIC,
    ARCHIVE_MAGIC,
    ARCHIVE_TERMINATOR,
    ARCHIVE_THIN_MAGIC,
} from "../archive.cp";
import { u32FromBeBytes, u32FromLeBytes, u64FromBeBytes } from "../endian.cp";
import {
    FileRange,
    ReadObjError,
    bytesEqual,
    bytesStartsWith,
    parseDecimalU64,
    parseOctalU64,
    trimAsciiSpaces,
} from "./mod.cp";

const FEATURE_OBJECT_ARCHIVE: bool = true;

/// Size in bytes of a standard Unix/GNU/BSD archive member header (`60`).
pub const ARCHIVE_HEADER_SIZE: usize = 60;

/// Size in bytes of an AIX big archive fixed file header (`128`).
pub const ARCHIVE_AIX_FILE_HEADER_SIZE: usize = 128;

/// Size in bytes of an AIX big archive member header (`112`).
pub const ARCHIVE_AIX_MEMBER_HEADER_SIZE: usize = 112;

/// The kind of archive format detected from header and special members.
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ArchiveKind {
    /// There are no special files that indicate the archive format.
    Unknown,
    /// The GNU (or System V) archive format.
    Gnu,
    /// The GNU (or System V) archive format with 64-bit symbol table (`/SYM64/`).
    Gnu64,
    /// The BSD archive format.
    Bsd,
    /// The BSD archive format with 64-bit symbol table (`__.SYMDEF_64`).
    Bsd64,
    /// The Windows COFF archive format (`.lib`).
    Coff,
    /// The AIX big archive format (`<bigaf>\n`).
    AixBig,
}

/// Byte offset of a member within an archive file (`object::read::archive::ArchiveOffset`).
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ArchiveOffset {
    /// Offset in bytes from the start of the archive file.
    pub offset: u64 = 0,

    /// Construct an `ArchiveOffset`.
    pub static fn new(offset: u64): ArchiveOffset {
        return ArchiveOffset { offset: offset };
    }
}

/// Parsed standard 60-byte archive member header.
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug)]
pub struct ParsedArchiveHeader {
    /// Raw 16-byte name field.
    pub name: [16]u8,
    /// Modification timestamp (Unix epoch seconds).
    pub date: u64 = 0,
    /// Owner user ID.
    pub uid: u64 = 0,
    /// Owner group ID.
    pub gid: u64 = 0,
    /// File mode (permissions).
    pub mode: u64 = 0,
    /// Member payload size in bytes.
    pub size: u64 = 0,

    /// Parse a 60-byte archive member header from `data` at `offset`.
    pub static fn parse(data: []const u8, offset: usize): ReadObjError!ParsedArchiveHeader {
        if (offset + ARCHIVE_HEADER_SIZE > data.len) {
            return ReadObjError.UnexpectedEof;
        }
        if (data[offset + 58] != ARCHIVE_TERMINATOR[0] || data[offset + 59] != ARCHIVE_TERMINATOR[1]) {
            return ReadObjError.InvalidArchive;
        }
        let name_arr: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
        let i: usize = 0;
        while (i < 16) {
            name_arr[i] = data[offset + i];
            i += 1;
        }
        const date_val = parseDecimalU64(data[(offset + 16)..(offset + 28)]) catch 0;
        const uid_val = parseDecimalU64(data[(offset + 28)..(offset + 34)]) catch 0;
        const gid_val = parseDecimalU64(data[(offset + 34)..(offset + 40)]) catch 0;
        const mode_val = parseOctalU64(data[(offset + 40)..(offset + 48)]) catch 0;
        const size_val = parseDecimalU64(data[(offset + 48)..(offset + 58)])?;
        return ParsedArchiveHeader {
            name: name_arr,
            date: date_val,
            uid: uid_val,
            gid: gid_val,
            mode: mode_val,
            size: size_val,
        };
    }
}

/// Parsed AIX big archive file header (`<bigaf>\n`).
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct ParsedAixFileHeader {
    /// Offset of the member table.
    pub memoff: u64 = 0,
    /// Offset of the 32-bit global symbol table.
    pub gstoff: u64 = 0,
    /// Offset of the 64-bit global symbol table.
    pub gst64off: u64 = 0,
    /// Offset of the first member.
    pub fstmoff: u64 = 0,
    /// Offset of the last member.
    pub lstmoff: u64 = 0,
    /// Offset of the first free-list member.
    pub freeoff: u64 = 0,

    /// Parse the 128-byte AIX big archive file header from `data`.
    pub static fn parse(data: []const u8): ReadObjError!ParsedAixFileHeader {
        if (data.len < ARCHIVE_AIX_FILE_HEADER_SIZE) {
            return ReadObjError.UnexpectedEof;
        }
        if (!bytesStartsWith(data, ARCHIVE_AIX_BIG_MAGIC[0..8])) {
            return ReadObjError.InvalidArchive;
        }
        return ParsedAixFileHeader {
            memoff: parseDecimalU64(data[8..28])?,
            gstoff: parseDecimalU64(data[28..48])?,
            gst64off: parseDecimalU64(data[48..68])?,
            fstmoff: parseDecimalU64(data[68..88])?,
            lstmoff: parseDecimalU64(data[88..108])?,
            freeoff: parseDecimalU64(data[108..128])?,
        };
    }
}

/// A parsed member inside an archive (`object::read::archive::ArchiveMember`).
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug)]
pub struct ArchiveMember {
    /// Resolved member name bytes (with BSD/GNU/AIX extended name resolution).
    pub name: []const u8,
    /// Byte offset of the member's payload within the archive (0 for thin archive external files).
    pub offset: u64 = 0,
    /// Size of the member payload in bytes.
    pub size: u64 = 0,
    /// Modification timestamp (Unix epoch seconds).
    pub date: u64 = 0,
    /// Owner user ID.
    pub uid: u64 = 0,
    /// Owner group ID.
    pub gid: u64 = 0,
    /// File mode bits.
    pub mode: u64 = 0,
    /// Whether this member belongs to a thin archive (data stored externally).
    pub is_thin: bool = false,

    /// Return the member's file range `(offset, size)`.
    pub fn fileRange(): FileRange {
        return FileRange { offset: _.offset, size: _.size };
    }

    /// Return the member's raw payload bytes from `archive_data`.
    pub fn data(archive_data: []const u8): ReadObjError![]const u8 {
        if (_.is_thin) {
            return ReadObjError.Unsupported;
        }
        const start = _.offset as usize;
        const byte_len = _.size as usize;
        if (start > archive_data.len || byte_len > archive_data.len - start) {
            return ReadObjError.UnexpectedEof;
        }
        return archive_data[start..(start + byte_len)];
    }

    /// Return true if this member is a thin archive reference.
    pub fn isThin(): bool {
        return _.is_thin;
    }
}

/// A symbol entry in an archive's global symbol table (`object::read::archive::ArchiveSymbol`).
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug)]
pub struct ArchiveSymbol {
    /// Symbol name bytes.
    pub name: []const u8,
    /// Offset of the archive member defining this symbol.
    pub member_offset: ArchiveOffset = ArchiveOffset { offset: 0 },

    /// Return the symbol name bytes.
    pub fn nameBytes(): []const u8 {
        return _.name;
    }

    /// Return the offset of the member defining this symbol.
    pub fn offset(): ArchiveOffset {
        return _.member_offset;
    }
}

/// Iterator over the global symbol table of an archive (`object::read::archive::ArchiveSymbolIterator`).
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug)]
pub struct ArchiveSymbolIterator {
    /// Archive kind controlling symbol table layout.
    pub kind: ArchiveKind = ArchiveKind.Unknown,
    /// Slice containing the offset table.
    pub offsets_data: []const u8,
    /// Slice containing the NUL-terminated string table.
    pub names_data: []const u8,
    /// Total number of symbols.
    pub count: usize = 0,
    /// Current symbol index.
    pub index: usize = 0,
    /// Current byte position in `names_data`.
    pub name_pos: usize = 0,

    /// Return the next symbol in the archive symbol table, or `null` when finished.
    pub fn next(*_): ReadObjError!ArchiveSymbol? {
        if (_.index >= _.count) {
            return null;
        }
        let member_off: u64 = 0;
        if (_.kind == ArchiveKind.Gnu64 || _.kind == ArchiveKind.AixBig) {
            const off_pos = _.index * 8;
            if (off_pos + 8 > _.offsets_data.len) {
                return ReadObjError.InvalidArchive;
            }
            const b8: [8]u8 = [
                _.offsets_data[off_pos], _.offsets_data[off_pos + 1],
                _.offsets_data[off_pos + 2], _.offsets_data[off_pos + 3],
                _.offsets_data[off_pos + 4], _.offsets_data[off_pos + 5],
                _.offsets_data[off_pos + 6], _.offsets_data[off_pos + 7],
            ];
            member_off = u64FromBeBytes(b8);
        } else if (_.kind == ArchiveKind.Coff) {
            // COFF 2nd linker member uses little-endian 32-bit offsets
            const off_pos = _.index * 4;
            if (off_pos + 4 > _.offsets_data.len) {
                return ReadObjError.InvalidArchive;
            }
            const b4: [4]u8 = [
                _.offsets_data[off_pos], _.offsets_data[off_pos + 1],
                _.offsets_data[off_pos + 2], _.offsets_data[off_pos + 3],
            ];
            member_off = u32FromLeBytes(b4) as u64;
        } else {
            // GNU / SysV 32-bit big-endian offsets
            const off_pos = _.index * 4;
            if (off_pos + 4 > _.offsets_data.len) {
                return ReadObjError.InvalidArchive;
            }
            const b4: [4]u8 = [
                _.offsets_data[off_pos], _.offsets_data[off_pos + 1],
                _.offsets_data[off_pos + 2], _.offsets_data[off_pos + 3],
            ];
            member_off = u32FromBeBytes(b4) as u64;
        }

        // Read next NUL-terminated name from names_data
        const start = _.name_pos;
        let end = start;
        while (end < _.names_data.len && _.names_data[end] != 0) {
            end += 1;
        }
        if (end >= _.names_data.len) {
            return ReadObjError.InvalidArchive;
        }
        const sym_name = _.names_data[start..end];
        _.name_pos = end + 1;
        _.index += 1;
        return ArchiveSymbol {
            name: sym_name,
            member_offset: ArchiveOffset.new(member_off),
        };
    }
}

/// Iterator over the members of an archive (`object::read::archive::ArchiveMemberIterator`).
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug)]
pub struct ArchiveMemberIterator {
    /// Complete archive bytes.
    pub data: []const u8,
    /// Current byte offset in `data`.
    pub offset: u64 = 0,
    /// End byte offset in `data`.
    pub end_offset: u64 = 0,
    /// Archive kind.
    pub kind: ArchiveKind = ArchiveKind.Unknown,
    /// Whether this is a thin archive.
    pub is_thin: bool = false,
    /// GNU extended filename table (`//` member payload).
    pub names: []const u8,

    /// Advance to the next member in the archive, returning `null` at the end.
    pub fn next(*_): ReadObjError!ArchiveMember? {
        if (_.offset >= _.end_offset) {
            return null;
        }
        if (_.kind == ArchiveKind.AixBig) {
            return _.nextAixMember();
        }
        const pos = _.offset as usize;
        if (pos + ARCHIVE_HEADER_SIZE > (_.end_offset as usize)) {
            return ReadObjError.UnexpectedEof;
        }
        const hdr = ParsedArchiveHeader.parse(_.data, pos)?;
        let data_start = _.offset + (ARCHIVE_HEADER_SIZE as u64);
        let data_size = hdr.size;
        let member_name = trimAsciiSpaces(hdr.name[0..16]);

        // Handle BSD extended names: `#1/<len>`
        const bsd_prefix: [3]u8 = [0x23, 0x31, 0x2F];
        if (bytesStartsWith(member_name, bsd_prefix[0..3])) {
            const name_len = parseDecimalU64(member_name[3..member_name.len])?;
            if (name_len > data_size) {
                return ReadObjError.InvalidArchive;
            }
            const ns = data_start as usize;
            const nl = name_len as usize;
            if (ns + nl > _.data.len) {
                return ReadObjError.UnexpectedEof;
            }
            // Strip trailing NULs from BSD extended name
            let actual_len = nl;
            while (actual_len > 0 && _.data[ns + actual_len - 1] == 0) {
                actual_len -= 1;
            }
            member_name = _.data[ns..(ns + actual_len)];
            data_start += name_len;
            data_size -= name_len;
        } else if (member_name.len > 0 && member_name[0] == 0x2F) {
            // GNU extended name `/<offset>`
            if (member_name.len > 1 && member_name[1] >= 0x30 && member_name[1] <= 0x39) {
                const name_off = (parseDecimalU64(member_name[1..member_name.len])?) as usize;
                if (name_off < _.names.len) {
                    let end = name_off;
                    while (end < _.names.len && _.names[end] != 0x0A && _.names[end] != 0) {
                        end += 1;
                    }
                    if (end > name_off && _.names[end - 1] == 0x2F) {
                        end -= 1;
                    }
                    member_name = _.names[name_off..end];
                }
            }
        } else if (member_name.len > 0 && member_name[member_name.len - 1] == 0x2F) {
            // Strip trailing `/` from GNU short names
            member_name = member_name[0..(member_name.len - 1)];
        }

        // Advance offset to next 2-byte aligned member header
        if (_.is_thin) {
            _.offset = data_start;
        } else {
            let next_off = _.offset + (ARCHIVE_HEADER_SIZE as u64) + hdr.size;
            if ((next_off & 1) != 0) {
                next_off += 1;
            }
            _.offset = next_off;
        }

        return ArchiveMember {
            name: member_name,
            offset: data_start,
            size: data_size,
            date: hdr.date,
            uid: hdr.uid,
            gid: hdr.gid,
            mode: hdr.mode,
            is_thin: _.is_thin,
        };
    }

    /// Parse the next AIX big archive member at `_.offset`.
    fn nextAixMember(*_): ReadObjError!ArchiveMember? {
        const pos = _.offset as usize;
        if (pos == 0 || pos + ARCHIVE_AIX_MEMBER_HEADER_SIZE > _.data.len) {
            _.offset = _.end_offset;
            return null;
        }
        const size_val = parseDecimalU64(_.data[pos..(pos + 20)])?;
        const nxtmem = parseDecimalU64(_.data[(pos + 20)..(pos + 40)])?;
        const date_val = parseDecimalU64(_.data[(pos + 60)..(pos + 72)]) catch 0;
        const uid_val = parseDecimalU64(_.data[(pos + 72)..(pos + 84)]) catch 0;
        const gid_val = parseDecimalU64(_.data[(pos + 84)..(pos + 96)]) catch 0;
        const mode_val = parseOctalU64(_.data[(pos + 96)..(pos + 108)]) catch 0;
        const namlen = parseDecimalU64(_.data[(pos + 108)..(pos + 112)])?;
        const name_start = pos + ARCHIVE_AIX_MEMBER_HEADER_SIZE;
        const name_end = name_start + (namlen as usize);
        if (name_end + 2 > _.data.len) {
            return ReadObjError.UnexpectedEof;
        }
        const member_name = _.data[name_start..name_end];
        let payload_start = (name_end + 2) as u64;
        if ((payload_start & 1) != 0) {
            payload_start += 1;
        }
        if (nxtmem == 0 || nxtmem <= _.offset) {
            _.offset = _.end_offset;
        } else {
            _.offset = nxtmem;
        }
        return ArchiveMember {
            name: member_name,
            offset: payload_start,
            size: size_val,
            date: date_val,
            uid: uid_val,
            gid: gid_val,
            mode: mode_val,
            is_thin: false,
        };
    }
}

/// A partially parsed archive file (`object::read::archive::ArchiveFile`).
@cfg(FEATURE_OBJECT_ARCHIVE)
@[derive(Clone, Copy, Debug)]
pub struct ArchiveFile {
    /// Complete raw archive bytes.
    pub data: []const u8,
    /// Detected archive format kind.
    pub kind: ArchiveKind = ArchiveKind.Unknown,
    /// True if this is a GNU thin archive (`!<thin>\n`).
    pub is_thin: bool = false,
    /// Byte offset of the first regular member.
    pub members_start: u64 = 0,
    /// End byte offset of the members region.
    pub members_end: u64 = 0,
    /// Slice of the symbol table member payload (if present).
    pub symbols_data: []const u8,
    /// Slice of the GNU extended names (`//`) member payload (if present).
    pub names_data: []const u8,

    /// Parse an archive file from `data`.
    pub static fn parse(data: []const u8): ReadObjError!ArchiveFile {
        if (data.len < 8) {
            return ReadObjError.UnexpectedEof;
        }
        const empty: []const u8 = data[0..0];

        // Check AIX big archive
        if (bytesStartsWith(data, ARCHIVE_AIX_BIG_MAGIC[0..8])) {
            const aix_hdr = ParsedAixFileHeader.parse(data)?;
            let sym_slice = empty;
            if (aix_hdr.gst64off != 0 && (aix_hdr.gst64off as usize) < data.len) {
                sym_slice = data[(aix_hdr.gst64off as usize)..data.len];
            } else if (aix_hdr.gstoff != 0 && (aix_hdr.gstoff as usize) < data.len) {
                sym_slice = data[(aix_hdr.gstoff as usize)..data.len];
            }
            return ArchiveFile {
                data: data,
                kind: ArchiveKind.AixBig,
                is_thin: false,
                members_start: aix_hdr.fstmoff,
                members_end: if (aix_hdr.memoff != 0) aix_hdr.memoff else (data.len as u64),
                symbols_data: sym_slice,
                names_data: empty,
            };
        }

        let thin = false;
        if (bytesStartsWith(data, ARCHIVE_MAGIC[0..8])) {
            thin = false;
        } else if (bytesStartsWith(data, ARCHIVE_THIN_MAGIC[0..8])) {
            thin = true;
        } else {
            return ReadObjError.InvalidArchive;
        }

        let detected_kind = ArchiveKind.Unknown;
        let pos: u64 = 8;
        let sym_data = empty;
        let names_buf = empty;

        // Inspect leading special members (`/`, `/SYM64/`, `//`, `__.SYMDEF`, `__.SYMDEF SORTED`, `__.SYMDEF_64`)
        const slash: [1]u8 = [0x2F];
        const slash_slash: [2]u8 = [0x2F, 0x2F];
        const sym64: [7]u8 = [0x2F, 0x53, 0x59, 0x4D, 0x36, 0x34, 0x2F];
        const bsd_sym: [9]u8 = [0x5F, 0x5F, 0x2E, 0x53, 0x59, 0x4D, 0x44, 0x45, 0x46];

        let special_count: usize = 0;
        while (special_count < 4 && (pos as usize) + ARCHIVE_HEADER_SIZE <= data.len) {
            const hdr = ParsedArchiveHeader.parse(data, pos as usize)?;
            const raw_name = trimAsciiSpaces(hdr.name[0..16]);
            const payload_start = (pos as usize) + ARCHIVE_HEADER_SIZE;
            const payload_end = payload_start + (hdr.size as usize);
            if (payload_end > data.len) {
                break;
            }
            let next_pos = pos + (ARCHIVE_HEADER_SIZE as u64) + hdr.size;
            if ((next_pos & 1) != 0) {
                next_pos += 1;
            }

            if (bytesEqual(raw_name, slash[0..1])) {
                if (sym_data.len == 0) {
                    sym_data = data[payload_start..payload_end];
                    detected_kind = ArchiveKind.Gnu;
                } else {
                    // Second `/` member indicates COFF archive format
                    sym_data = data[payload_start..payload_end];
                    detected_kind = ArchiveKind.Coff;
                }
                pos = next_pos;
            } else if (bytesEqual(raw_name, sym64[0..7])) {
                sym_data = data[payload_start..payload_end];
                detected_kind = ArchiveKind.Gnu64;
                pos = next_pos;
            } else if (bytesEqual(raw_name, slash_slash[0..2])) {
                names_buf = data[payload_start..payload_end];
                if (detected_kind == ArchiveKind.Unknown) {
                    detected_kind = ArchiveKind.Gnu;
                }
                pos = next_pos;
            } else if (bytesStartsWith(raw_name, bsd_sym[0..9])) {
                sym_data = data[payload_start..payload_end];
                detected_kind = ArchiveKind.Bsd;
                pos = next_pos;
            } else {
                break;
            }
            special_count += 1;
        }

        return ArchiveFile {
            data: data,
            kind: detected_kind,
            is_thin: thin,
            members_start: pos,
            members_end: data.len as u64,
            symbols_data: sym_data,
            names_data: names_buf,
        };
    }

    /// Return the detected archive kind.
    pub fn archiveKind(): ArchiveKind {
        return _.kind;
    }

    /// Return true if this is a thin archive.
    pub fn isThin(): bool {
        return _.is_thin;
    }

    /// Return an iterator over all regular members in the archive.
    pub fn members(): ArchiveMemberIterator {
        return ArchiveMemberIterator {
            data: _.data,
            offset: _.members_start,
            end_offset: _.members_end,
            kind: _.kind,
            is_thin: _.is_thin,
            names: _.names_data,
        };
    }

    /// Parse a single member at a known `ArchiveOffset`.
    pub fn member(offset: ArchiveOffset): ReadObjError!ArchiveMember {
        let iter = ArchiveMemberIterator {
            data: _.data,
            offset: offset.offset,
            end_offset: _.data.len as u64,
            kind: _.kind,
            is_thin: _.is_thin,
            names: _.names_data,
        };
        const m = iter.next()?;
        if (m == null) {
            return ReadObjError.InvalidArchive;
        }
        return m ?? ArchiveMember {
            name: _.data[0..0],
            offset: 0,
            size: 0,
            date: 0,
            uid: 0,
            gid: 0,
            mode: 0,
            is_thin: false,
        };
    }

    /// Return an iterator over the global symbol table if present.
    pub fn symbols(): ReadObjError!ArchiveSymbolIterator? {
        if (_.symbols_data.len < 4) {
            return null;
        }
        if (_.kind == ArchiveKind.Gnu) {
            const b4: [4]u8 = [_.symbols_data[0], _.symbols_data[1], _.symbols_data[2], _.symbols_data[3]];
            const count = u32FromBeBytes(b4) as usize;
            const offs_end = 4 + count * 4;
            if (offs_end > _.symbols_data.len) {
                return ReadObjError.InvalidArchive;
            }
            return ArchiveSymbolIterator {
                kind: _.kind,
                offsets_data: _.symbols_data[4..offs_end],
                names_data: _.symbols_data[offs_end.._.symbols_data.len],
                count: count,
                index: 0,
                name_pos: 0,
            };
        }
        if (_.kind == ArchiveKind.Gnu64) {
            if (_.symbols_data.len < 8) {
                return ReadObjError.InvalidArchive;
            }
            const b8: [8]u8 = [
                _.symbols_data[0], _.symbols_data[1], _.symbols_data[2], _.symbols_data[3],
                _.symbols_data[4], _.symbols_data[5], _.symbols_data[6], _.symbols_data[7],
            ];
            const count = u64FromBeBytes(b8) as usize;
            const offs_end = 8 + count * 8;
            if (offs_end > _.symbols_data.len) {
                return ReadObjError.InvalidArchive;
            }
            return ArchiveSymbolIterator {
                kind: _.kind,
                offsets_data: _.symbols_data[8..offs_end],
                names_data: _.symbols_data[offs_end.._.symbols_data.len],
                count: count,
                index: 0,
                name_pos: 0,
            };
        }
        return null;
    }
}
