// goblin/src/archive/writer.cp — Unix Archive (`ar`) Builder and Serializer

import { GoblinError } from "../error.cp";
import { MAGIC, SIZEOF_MAGIC, SIZEOF_HEADER } from "./mod.cp";

pub struct ArchiveMemberInput {
    pub name: []const u8;
    pub data: []const u8;
    pub timestamp: u64;
    pub uid: u32;
    pub gid: u32;
    pub mode: u32;
}

/// Formats a 60-byte Unix `ar` member header into `out`.
pub fn formatMemberHeader(
    out: *[SIZEOF_HEADER]u8,
    identifier: []const u8,
    timestamp: u64,
    uid: u32,
    gid: u32,
    mode: u32,
    file_size: usize,
): !void {
    @memset(out.*[0..SIZEOF_HEADER], ' ');

    const id_len = if (identifier.len <= 16) identifier.len else 16;
    @memcpy(out.*[0..id_len], identifier[0..id_len]);

    let tmp: [32]u8 = [0; 32];
    const ts_s = std.fmt.bufPrint(tmp[0..32], "{d}", .{timestamp}) catch return GoblinError.Malformed;
    const ts_len = if (ts_s.len <= 12) ts_s.len else 12;
    @memcpy(out.*[16 .. 16 + ts_len], ts_s[0..ts_len]);

    const uid_s = std.fmt.bufPrint(tmp[0..32], "{d}", .{uid}) catch return GoblinError.Malformed;
    const uid_len = if (uid_s.len <= 6) uid_s.len else 6;
    @memcpy(out.*[28 .. 28 + uid_len], uid_s[0..uid_len]);

    const gid_s = std.fmt.bufPrint(tmp[0..32], "{d}", .{gid}) catch return GoblinError.Malformed;
    const gid_len = if (gid_s.len <= 6) gid_s.len else 6;
    @memcpy(out.*[34 .. 34 + gid_len], gid_s[0..gid_len]);

    const mode_s = std.fmt.bufPrint(tmp[0..32], "{o}", .{mode}) catch return GoblinError.Malformed;
    const mode_len = if (mode_s.len <= 8) mode_s.len else 8;
    @memcpy(out.*[40 .. 40 + mode_len], mode_s[0..mode_len]);

    const sz_s = std.fmt.bufPrint(tmp[0..32], "{d}", .{file_size}) catch return GoblinError.Malformed;
    const sz_len = if (sz_s.len <= 10) sz_s.len else 10;
    @memcpy(out.*[48 .. 48 + sz_len], sz_s[0..sz_len]);

    out.*[58] = 0x60;
    out.*[59] = 0x0a;
}

/// Builder for creating valid SysV/GNU Unix `ar` archives in memory.
pub struct ArchiveBuilder {
    pub members: std.ArrayListUnmanaged(ArchiveMemberInput);
    pub allocator: std.mem.Allocator;

    pub static fn init(allocator: std.mem.Allocator): ArchiveBuilder {
        return ArchiveBuilder{
            members: std.ArrayListUnmanaged(ArchiveMemberInput).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.members.deinit(_.allocator);
    }

    pub fn addMember(*_, name: []const u8, data: []const u8): !void {
        _.members.append(_.allocator, ArchiveMemberInput{
            name: name,
            data: data,
            timestamp: 0,
            uid: 0,
            gid: 0,
            mode: 0o100644,
        }) catch return GoblinError.OutOfMemory;
    }

    /// Serializes all added members into a complete Unix `ar` byte buffer (including GNU `//` long names if needed).
    pub fn build(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);

        out.appendSlice(allocator, MAGIC[0..SIZEOF_MAGIC]) catch return GoblinError.OutOfMemory;

        // Build GNU `//` long filename table if any member name exceeds 15 bytes (leaving room for '/')
        let long_names = std.ArrayListUnmanaged(u8).empty;
        defer long_names.deinit(allocator);
        let long_offsets = std.ArrayListUnmanaged(usize?).empty;
        defer long_offsets.deinit(allocator);

        let i: usize = 0;
        while (i < _.members.items.len) {
            const m = _.members.items[i];
            if (m.name.len > 15) {
                const start_off = long_names.items.len;
                long_offsets.append(allocator, start_off) catch return GoblinError.OutOfMemory;
                long_names.appendSlice(allocator, m.name) catch return GoblinError.OutOfMemory;
                long_names.appendSlice(allocator, "/\n") catch return GoblinError.OutOfMemory;
            } else {
                long_offsets.append(allocator, null) catch return GoblinError.OutOfMemory;
            }
            i += 1;
        }

        if (long_names.items.len > 0) {
            let hdr: [SIZEOF_HEADER]u8 = [0; SIZEOF_HEADER];
            try formatMemberHeader(*hdr, "//", 0, 0, 0, 0, long_names.items.len);
            out.appendSlice(allocator, hdr[0..SIZEOF_HEADER]) catch return GoblinError.OutOfMemory;
            out.appendSlice(allocator, long_names.items) catch return GoblinError.OutOfMemory;
            if ((long_names.items.len & 1) == 1) {
                out.append(allocator, '\n') catch return GoblinError.OutOfMemory;
            }
        }

        let j: usize = 0;
        while (j < _.members.items.len) {
            const m = _.members.items[j];
            let id_buf: [16]u8 = [' '; 16];
            if (loff := long_offsets.items[j]) {
                const s = std.fmt.bufPrint(id_buf[0..16], "/{d}", .{loff}) catch return GoblinError.Malformed;
                * = s;
            } else {
                @memcpy(id_buf[0..m.name.len], m.name);
                id_buf[m.name.len] = '/';
            }
            let hdr: [SIZEOF_HEADER]u8 = [0; SIZEOF_HEADER];
            try formatMemberHeader(*hdr, id_buf[0..16], m.timestamp, m.uid, m.gid, m.mode, m.data.len);
            out.appendSlice(allocator, hdr[0..SIZEOF_HEADER]) catch return GoblinError.OutOfMemory;
            out.appendSlice(allocator, m.data) catch return GoblinError.OutOfMemory;
            if ((m.data.len & 1) == 1) {
                out.append(allocator, '\n') catch return GoblinError.OutOfMemory;
            }
            j += 1;
        }

        return out.toOwnedSlice(allocator) catch return GoblinError.OutOfMemory;
    }
}
