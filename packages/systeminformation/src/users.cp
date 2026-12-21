// Logged-in users (Linux binary utmp parser + POSIX `who` & Windows `quser` parsers).
// Ported from systeminformation/lib/users.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    readFileAlloc,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    startsWithIgnoreCase,
    toU32,
} from "./util.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct UserData {
    pub user: SmallStr = SmallStr.empty(),
    pub tty: SmallStr = SmallStr.empty(),
    pub date: SmallStr = SmallStr.empty(),
    pub time: SmallStr = SmallStr.empty(),
    pub ip: SmallStr = SmallStr.empty(),
    pub command: SmallStr = SmallStr.empty(),
}

// ============================================================================
// Linux x86_64/arm64 `struct utmp` Binary Record Parser (384 bytes per record)
// ============================================================================

const UTMP_RECORD_SIZE: usize = 384;
const UTMP_USER_PROCESS: i16 = 7;

fn readCstrField(bytes: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes.len and bytes[i] != 0) : (i += 1) {}
    return bytes[0..i];
}

/// Parses Linux binary `/run/utmp` or `/var/run/utmp` buffer into active `UserData` entries.
pub fn parseLinuxUtmpBytes(allocator: std.mem.Allocator, raw: []const u8): ![]UserData {
    let list = std.ArrayListUnmanaged(UserData).empty;
    errdefer list.deinit(allocator);

    let off: usize = 0;
    while (off + UTMP_RECORD_SIZE <= raw.len) : (off += UTMP_RECORD_SIZE) {
        const rec = raw[off .. off + UTMP_RECORD_SIZE];
        const ut_type = std.mem.readInt(i16, rec[0..2], .little);
        if (ut_type != UTMP_USER_PROCESS) continue;

        const tty = readCstrField(rec[8..40]);
        const user = readCstrField(rec[44..76]);
        const host = readCstrField(rec[76..332]);

        if (user.len == 0) continue;
        let item = UserData{};
        item.user.set(user);
        item.tty.set(tty);
        item.ip.set(host);
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Reads currently logged-in users from `/run/utmp` or `/var/run/utmp` on Linux.
pub fn users(allocator: std.mem.Allocator): ![]UserData {
    if (comptime builtin.os.tag == .linux) {
        const raw = readFileAlloc(allocator, "/run/utmp", 256 * 1024) catch blk: {
            break :blk readFileAlloc(allocator, "/var/run/utmp", 256 * 1024) catch return unsafe { allocator.alloc(UserData, 0) };
        };
        defer { unsafe { allocator.free(raw); } }
        return parseLinuxUtmpBytes(allocator, raw);
    }
    return unsafe { allocator.alloc(UserData, 0) };
}

// ============================================================================
// POSIX `who` & Windows `quser` Parsers
// ============================================================================

/// Parses standard POSIX `who` output lines into `UserData`.
pub fn parseWhoOutput(allocator: std.mem.Allocator, text: []const u8): ![]UserData {
    let list = std.ArrayListUnmanaged(UserData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 4) continue;

        let item = UserData{};
        item.user.set(toks[0]);
        item.tty.set(toks[1]);
        item.date.set(toks[2]);
        item.time.set(toks[3]);
        if (n >= 5) {
            const host = std.mem.trim(u8, toks[4], "()");
            item.ip.set(host);
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}

/// Parses Windows `quser` output into `UserData`.
pub fn parseQuserOutput(allocator: std.mem.Allocator, text: []const u8): ![]UserData {
    let list = std.ArrayListUnmanaged(UserData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    let first = true;
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        if (first) {
            first = false;
            if (startsWithIgnoreCase(line, "USERNAME")) continue;
        }
        let toks: [8][]const u8 = undefined;
        const n = splitWhitespace(line, &toks);
        if (n < 5) continue;

        let item = UserData{};
        item.user.set(std.mem.trimStart(u8, toks[0], ">"));
        item.tty.set(toks[1]);
        if (n >= 7) {
            item.date.set(toks[5]);
            item.time.set(toks[6]);
        }
        list.append(allocator, item)?;
    }
    return list.toOwnedSlice(allocator);
}
