// goblin/src/archive/mod.cp — Unix Archive (`ar`) parser (SysV, GNU, BSD, Windows linker members)

import { GoblinError } from "../error.cp";
import { LE, BE, preadU16, preadU32, preadU64, greadU16, greadU32, preadSlice, greadSlice, bytesEqual, startsWith } from "../container.cp";
import { Strtab } from "../strtab.cp";

pub const SIZEOF_MAGIC: usize = 8;
pub const MAGIC: [8]u8 = ['!', '<', 'a', 'r', 'c', 'h', '>', 0x0a];

pub const SIZEOF_FILE_IDENTIFIER: usize = 16;
pub const SIZEOF_FILE_SIZE: usize = 10;
pub const SIZEOF_HEADER: usize = SIZEOF_FILE_IDENTIFIER + 12 + 6 + 6 + 8 + SIZEOF_FILE_SIZE + 2;

/// SysV Archive Variant Symbol Lookup Table "Magic" Name
pub const INDEX_NAME: []const u8 = "/               ";
/// SysV Archive Variant Extended Filename String Table Name
pub const NAME_INDEX_NAME: []const u8 = "//              ";
/// BSD symbol definitions
pub const BSD_SYMDEF_NAME: []const u8 = "__.SYMDEF";
pub const BSD_SYMDEF_SORTED_NAME: []const u8 = "__.SYMDEF SORTED";

fn trimEndChar(s: []const u8, ch: u8): []const u8 {
    let end = s.len;
    while (end > 0 and s[end - 1] == ch) {
        end -= 1;
    }
    return s[0..end];
}

fn trimStartChar(s: []const u8, ch: u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and s[start] == ch) {
        start += 1;
    }
    return s[start..];
}

fn parseDecimalUsize(s: []const u8): !usize {
    const trimmed = std.mem.trimEnd(u8, s, " \t\r\n");
    if (trimmed.len == 0) return GoblinError.Malformed;
    return std.fmt.parseInt(usize, trimmed, 10) catch return GoblinError.Malformed;
}

/// Raw 60-byte Unix Archive Member Header.
pub struct MemberHeader {
    pub identifier: [16]u8;
    pub timestamp: [12]u8;
    pub owner_id: [6]u8;
    pub group_id: [6]u8;
    pub mode: [8]u8;
    pub file_size: [10]u8;
    pub terminator: [2]u8;

    pub static fn parse(bytes: []const u8, offset: *usize): !MemberHeader {
        const raw = try greadSlice(bytes, offset, SIZEOF_HEADER);
        let h = MemberHeader{
            identifier: [0; 16],
            timestamp: [0; 12],
            owner_id: [0; 6],
            group_id: [0; 6],
            mode: [0; 8],
            file_size: [0; 10],
            terminator: [0; 2],
        };
        @memcpy(h.identifier[0..16], raw[0..16]);
        @memcpy(h.timestamp[0..12], raw[16..28]);
        @memcpy(h.owner_id[0..6], raw[28..34]);
        @memcpy(h.group_id[0..6], raw[34..40]);
        @memcpy(h.mode[0..8], raw[40..48]);
        @memcpy(h.file_size[0..10], raw[48..58]);
        @memcpy(h.terminator[0..2], raw[58..60]);
        return h;
    }

    pub fn name(): ![]const u8 {
        const s = _.identifier[0..16];
        if (!std.unicode.utf8ValidateSlice(s)) return GoblinError.InvalidUtf8;
        return s;
    }

    pub fn size(): !usize {
        const s = _.file_size[0..10];
        if (!std.unicode.utf8ValidateSlice(s)) return GoblinError.InvalidUtf8;
        return parseDecimalUsize(s);
    }

    pub fn timestampVal(): !u64 {
        const trimmed = std.mem.trimEnd(u8, _.timestamp[0..12], " ");
        if (trimmed.len == 0) return 0;
        return std.fmt.parseInt(u64, trimmed, 10) catch return GoblinError.Malformed;
    }

    pub fn modeVal(): !u32 {
        const trimmed = std.mem.trimEnd(u8, _.mode[0..8], " ");
        if (trimmed.len == 0) return 0;
        return std.fmt.parseInt(u32, trimmed, 8) catch return GoblinError.Malformed;
    }
}

pub struct ArchiveHeader {
    pub name: []const u8;
    pub size: usize;
}

/// Represents a single entry in the archive.
pub struct Member {
    pub header: ArchiveHeader;
    pub header_offset: u64;
    pub offset: u64;
    pub bsd_name: ([]const u8)?;
    pub sysv_name: ([]const u8)?;

    /// Parse `#1/123` as `123`.
    pub static fn bsdFilenameLength(name: []const u8): usize? {
        if (!startsWith(name, "#1/")) return null;
        const rest = name[3..];
        const trimmed = trimEndChar(rest, ' ');
        if (trimmed.len == 0) return null;
        const val = std.fmt.parseInt(usize, trimmed, 10) catch return null;
        return val;
    }

    pub static fn parse(buffer: []const u8, offset: *usize): !Member {
        const header_offset = offset.*;
        const name_slice = try preadSlice(buffer, offset.*, SIZEOF_FILE_IDENTIFIER);
        if (!std.unicode.utf8ValidateSlice(name_slice)) return GoblinError.InvalidUtf8;

        const archive_header = try MemberHeader.parse(buffer, offset);
        let header = ArchiveHeader{
            name: name_slice,
            size: try archive_header.size(),
        };

        // Skip newline padding if on an odd byte boundary
        if ((offset.* & 1) == 1) {
            offset.* += 1;
        }

        let bsd_name: ([]const u8)? = null;
        if (len := Member.bsdFilenameLength(name_slice)) {
            if (header_offset + SIZEOF_HEADER + len > buffer.len) {
                return GoblinError.BadOffset;
            }
            if (!std.unicode.utf8ValidateSlice(buffer[header_offset + SIZEOF_HEADER .. header_offset + SIZEOF_HEADER + len])) {
                return GoblinError.InvalidUtf8;
            }
            if (header.size > len) {
                offset.* = header_offset + SIZEOF_HEADER + len;
                header.size -= len;
                bsd_name = trimEndChar(buffer[header_offset + SIZEOF_HEADER .. header_offset + SIZEOF_HEADER + len], 0);
            }
        }

        return Member{
            header: header,
            header_offset: @as(u64, header_offset),
            offset: @as(u64, offset.*),
            bsd_name: bsd_name,
            sysv_name: null,
        };
    }

    pub fn size(): usize {
        return _.header.size;
    }

    pub fn extendedName(): []const u8 {
        if (bn := _.bsd_name) {
            return bn;
        }
        if (sn := _.sysv_name) {
            return sn;
        }
        return trimEndChar(trimEndChar(_.header.name, ' '), '/');
    }

    pub fn rawName(): []const u8 {
        return _.header.name;
    }
}

/// The type of symbol index present in an archive.
pub enum IndexType {
    None,
    SysV,
    Windows,
    BSD,
}

/// The special symbol index member (`/` or `__.SYMDEF`).
pub struct ArchiveIndex {
    pub size: usize;
    pub symbol_indexes: std.ArrayListUnmanaged(u32);
    pub strtab: std.ArrayListUnmanaged([]const u8);

    pub static fn empty(): ArchiveIndex {
        return ArchiveIndex{
            size: 0,
            symbol_indexes: std.ArrayListUnmanaged(u32).empty,
            strtab: std.ArrayListUnmanaged([]const u8).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.symbol_indexes.deinit(allocator);
        _.strtab.deinit(allocator);
    }

    pub static fn parseSysvIndex(allocator: std.mem.Allocator, buffer: []const u8): !ArchiveIndex {
        let offset: usize = 0;
        const sizeof_table: usize = @as(usize, try greadU32(buffer, *offset, BE));

        if (sizeof_table > buffer.len / 4) {
            return GoblinError.BufferTooShort;
        }

        let indexes = std.ArrayListUnmanaged(u32).empty;
        errdefer indexes.deinit(allocator);

        let i: usize = 0;
        while (i < sizeof_table) {
            const idx = try greadU32(buffer, *offset, BE);
            indexes.append(allocator, idx) catch return GoblinError.OutOfMemory;
            i += 1;
        }

        const header_bytes = sizeof_table * 4 + 4;
        if (header_bytes > buffer.len) return GoblinError.BufferTooShort;
        const sizeof_strtab = buffer.len - header_bytes;
        let st = try Strtab.parse(allocator, buffer, offset, sizeof_strtab, 0);
        defer st.deinit();

        const vec = try st.toVec(allocator);
        return ArchiveIndex{
            size: sizeof_table,
            symbol_indexes: indexes,
            strtab: vec,
        };
    }

    pub static fn parseBsdSymdef(allocator: std.mem.Allocator, buffer: []const u8): !ArchiveIndex {
        const entries_bytes: usize = @as(usize, try preadU32(buffer, 0, LE));
        const entries = entries_bytes / 8;

        if (entries_bytes > buffer.len) {
            return GoblinError.BufferTooShort;
        }

        const strtab_bytes: usize = @as(usize, try preadU32(buffer, entries_bytes + 4, LE));
        let st = try Strtab.parse(allocator, buffer, entries_bytes + 8, strtab_bytes, 0);
        defer st.deinit();

        let indexes = std.ArrayListUnmanaged(u32).empty;
        errdefer indexes.deinit(allocator);
        let strings = std.ArrayListUnmanaged([]const u8).empty;
        errdefer strings.deinit(allocator);

        let i: usize = 0;
        while (i < entries) {
            const string_offset = try preadU32(buffer, i * 8 + 4, LE);
            const archive_member = try preadU32(buffer, i * 8 + 8, LE);
            if (s := st.getAt(@as(usize, string_offset))) {
                indexes.append(allocator, archive_member) catch return GoblinError.OutOfMemory;
                strings.append(allocator, s) catch return GoblinError.OutOfMemory;
            } else {
                return GoblinError.Malformed;
            }
            i += 1;
        }

        return ArchiveIndex{
            size: entries,
            symbol_indexes: indexes,
            strtab: strings,
        };
    }

    pub static fn parseWindowsLinkerMember(allocator: std.mem.Allocator, buffer: []const u8): !ArchiveIndex {
        let offset: usize = 0;
        const members: usize = @as(usize, try greadU32(buffer, *offset, LE));

        if (members > buffer.len / 4) {
            return GoblinError.BufferTooShort;
        }

        let member_offsets = std.ArrayListUnmanaged(u32).empty;
        defer member_offsets.deinit(allocator);

        let i: usize = 0;
        while (i < members) {
            const mo = try greadU32(buffer, *offset, LE);
            member_offsets.append(allocator, mo) catch return GoblinError.OutOfMemory;
            i += 1;
        }

        const symbols: usize = @as(usize, try greadU32(buffer, *offset, LE));
        if (symbols > buffer.len / 2) {
            return GoblinError.BufferTooShort;
        }

        let symbol_offsets = std.ArrayListUnmanaged(u32).empty;
        errdefer symbol_offsets.deinit(allocator);

        let j: usize = 0;
        while (j < symbols) {
            const idx = try greadU16(buffer, *offset, LE);
            if (idx == 0 or @as(usize, idx - 1) >= member_offsets.items.len) {
                return GoblinError.BufferTooShort;
            }
            symbol_offsets.append(allocator, member_offsets.items[@as(usize, idx - 1)]) catch return GoblinError.OutOfMemory;
            j += 1;
        }

        let st = try Strtab.parse(allocator, buffer, offset, buffer.len - offset, 0);
        defer st.deinit();
        const vec = try st.toVec(allocator);

        return ArchiveIndex{
            size: symbols,
            symbol_indexes: symbol_offsets,
            strtab: vec,
        };
    }
}

pub struct NameIndex {
    pub strtab: Strtab;

    pub static fn empty(): NameIndex {
        return NameIndex{ strtab: Strtab.empty() };
    }

    pub fn deinit(*_) {
        _.strtab.deinit();
    }

    pub static fn parse(allocator: std.mem.Allocator, buffer: []const u8, offset: *usize, size: usize): !NameIndex {
        const hacked_size = size + 1;
        if (hacked_size < 2 or offset.* == 0) {
            return GoblinError.Malformed;
        }
        const st = try Strtab.parse(allocator, buffer, offset.* - 1, hacked_size, '\n');
        offset.* += hacked_size - 2;
        return NameIndex{ strtab: st };
    }

    pub fn get(name: []const u8): ![]const u8 {
        if (_.strtab.isEmpty()) return GoblinError.Malformed;
        if (!startsWith(name, "/")) return GoblinError.Malformed;
        const stripped = std.mem.trimEnd(u8, trimStartChar(name, '/'), " ");
        if (stripped.len == 0) return GoblinError.Malformed;
        const idx = std.fmt.parseInt(usize, stripped, 10) catch return GoblinError.Malformed;
        if (_.strtab.getAt(idx + 1) == null) return GoblinError.Malformed;
        if ((_.strtab.getAt(idx + 1).?).len == 0) return GoblinError.Malformed;
        return trimEndChar(_.strtab.getAt(idx + 1).?, '/');
    }
}

pub struct NamedMemberEntry {
    pub name: []const u8;
    pub member_index: usize;
}

pub struct SymbolMemberEntry {
    pub symbol: []const u8;
    pub member_index: usize;
}

pub struct MemberSummary {
    pub name: []const u8;
    pub member: Member;
    pub symbols: std.ArrayListUnmanaged([]const u8);

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.symbols.deinit(allocator);
    }
}

/// An in-memory representation of a parsed Unix Archive.
pub struct Archive {
    pub member_array: std.ArrayListUnmanaged(Member);
    pub member_map: std.ArrayListUnmanaged(NamedMemberEntry);
    pub symbol_map: std.ArrayListUnmanaged(SymbolMemberEntry);
    pub index_type: IndexType;
    pub allocator: std.mem.Allocator;

    pub static fn parse(allocator: std.mem.Allocator, buffer: []const u8): !Archive {
        let offset: usize = 0;
        const magic = try greadSlice(buffer, *offset, SIZEOF_MAGIC);
        if (!bytesEqual(magic, MAGIC[0..SIZEOF_MAGIC])) {
            return GoblinError.BadMagic;
        }

        let member_array = std.ArrayListUnmanaged(Member).empty;
        errdefer member_array.deinit(allocator);

        let index = ArchiveIndex.empty();
        defer index.deinit(allocator);

        let index_type = IndexType.None;
        let sysv_name_index = NameIndex.empty();
        defer sysv_name_index.deinit();

        while (offset + 1 < buffer.len) {
            if ((offset & 1) == 1) {
                offset += 1;
            }
            if (offset + SIZEOF_HEADER > buffer.len) break;

            const member = try Member.parse(buffer, *offset);
            offset = @as(usize, member.offset) + member.size();

            const raw_name = member.rawName();
            if (bytesEqual(raw_name, INDEX_NAME)) {
                const data = try preadSlice(buffer, @as(usize, member.offset), member.size());
                switch (index_type) {
                    IndexType.None => {
                        index_type = IndexType.SysV;
                        index.deinit(allocator);
                        index = try ArchiveIndex.parseSysvIndex(allocator, data);
                    },
                    IndexType.SysV => {
                        index_type = IndexType.Windows;
                        index.deinit(allocator);
                        index = try ArchiveIndex.parseWindowsLinkerMember(allocator, data);
                    },
                    IndexType.BSD => {
                        return GoblinError.Malformed;
                    },
                    IndexType.Windows => {
                        return GoblinError.Malformed;
                    },
                }
            } else if (member.bsd_name != null and (bytesEqual(member.bsd_name.?, BSD_SYMDEF_NAME) or bytesEqual(member.bsd_name.?, BSD_SYMDEF_SORTED_NAME))) {
                if (index_type != IndexType.None) {
                    return GoblinError.Malformed;
                }
                index_type = IndexType.BSD;
                const data = try preadSlice(buffer, @as(usize, member.offset), member.size());
                index.deinit(allocator);
                index = try ArchiveIndex.parseBsdSymdef(allocator, data);
            } else if (bytesEqual(raw_name, NAME_INDEX_NAME)) {
                let name_idx_off: usize = @as(usize, member.offset);
                sysv_name_index.deinit();
                sysv_name_index = try NameIndex.parse(allocator, buffer, *name_idx_off, member.size());
            } else {
                member_array.append(allocator, member) catch return GoblinError.OutOfMemory;
            }
        }

        let member_map = std.ArrayListUnmanaged(NamedMemberEntry).empty;
        errdefer member_map.deinit(allocator);

        let i: usize = 0;
        while (i < member_array.items.len) {
            const sysv_opt: ([]const u8)? = sysv_name_index.get(member_array.items[i].rawName()) catch null;
            if (sn := sysv_opt) {
                member_array.items[i].sysv_name = sn;
            }
            const key = member_array.items[i].extendedName();
            member_map.append(allocator, NamedMemberEntry{ name: key, member_index: i }) catch return GoblinError.OutOfMemory;
            i += 1;
        }

        let symbol_map = std.ArrayListUnmanaged(SymbolMemberEntry).empty;
        errdefer symbol_map.deinit(allocator);

        const sym_count = if (index.symbol_indexes.items.len < index.strtab.items.len) index.symbol_indexes.items.len else index.strtab.items.len;
        let s: usize = 0;
        while (s < sym_count) {
            const target_off = index.symbol_indexes.items[s];
            const sym_name = index.strtab.items[s];
            let found_idx: usize? = null;
            let m: usize = 0;
            while (m < member_array.items.len) {
                if (@as(u32, @truncate(member_array.items[m].header_offset)) == target_off) {
                    found_idx = m;
                    break;
                }
                m += 1;
            }
            if (mi := found_idx) {
                symbol_map.append(allocator, SymbolMemberEntry{ symbol: sym_name, member_index: mi }) catch return GoblinError.OutOfMemory;
            } else {
                return GoblinError.Malformed;
            }
            s += 1;
        }

        return Archive{
            member_array: member_array,
            member_map: member_map,
            symbol_map: symbol_map,
            index_type: index_type,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.member_array.deinit(_.allocator);
        _.member_map.deinit(_.allocator);
        _.symbol_map.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.member_array.items.len;
    }

    pub fn get(member_name: []const u8): Member? {
        let i: usize = 0;
        while (i < _.member_map.items.len) {
            if (bytesEqual(_.member_map.items[i].name, member_name)) {
                return _.member_array.items[_.member_map.items[i].member_index];
            }
            i += 1;
        }
        return null;
    }

    pub fn getAt(index: usize): Member? {
        if (index >= _.member_array.items.len) return null;
        return _.member_array.items[index];
    }

    pub fn extract(member_name: []const u8, buffer: []const u8): ![]const u8 {
        if (m := _.get(member_name)) {
            return preadSlice(buffer, @as(usize, m.offset), m.size());
        }
        return GoblinError.Malformed;
    }

    pub fn members(allocator: std.mem.Allocator): !std.ArrayListUnmanaged([]const u8) {
        let out = std.ArrayListUnmanaged([]const u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.member_map.items.len) {
            out.append(allocator, _.member_map.items[i].name) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        return out;
    }

    pub fn memberOfSymbol(symbol: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.symbol_map.items.len) {
            if (bytesEqual(_.symbol_map.items[i].symbol, symbol)) {
                return _.member_array.items[_.symbol_map.items[i].member_index].extendedName();
            }
            i += 1;
        }
        return null;
    }

    pub fn summarize(allocator: std.mem.Allocator): !std.ArrayListUnmanaged(MemberSummary) {
        let out = std.ArrayListUnmanaged(MemberSummary).empty;
        errdefer {
            let k: usize = 0;
            while (k < out.items.len) {
                out.items[k].deinit(allocator);
                k += 1;
            }
            out.deinit(allocator);
        }
        let i: usize = 0;
        while (i < _.member_array.items.len) {
            const m = _.member_array.items[i];
            out.append(allocator, MemberSummary{
                name: m.extendedName(),
                member: m,
                symbols: std.ArrayListUnmanaged([]const u8).empty,
            }) catch return GoblinError.OutOfMemory;
            i += 1;
        }
        let s: usize = 0;
        while (s < _.symbol_map.items.len) {
            const entry = _.symbol_map.items[s];
            out.items[entry.member_index].symbols.append(allocator, entry.symbol) catch return GoblinError.OutOfMemory;
            s += 1;
        }
        return out;
    }
}
