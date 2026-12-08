// Directory listing parsers for Unix, DOS/Windows, and MLSD (RFC 3659) formats.
import { isDigit, isSpace, eqIgnoreCase, trim } from "cap:ascii";
const std = @import("std");
import { FileInfo, FileType, UnixPermissions, UnixPermission, FtpDateTime } from "./file_info.cp";

pub enum ListingFormat {
    Unknown,
    Unix,
    Dos,
    Mlsd,
}

fn parseUint64(s: []const u8): u64? {
    if (s.len == 0) return null;
    let val: u64 = 0;
    for (ch of s) {
        if (!isDigit(ch)) return null;
        val = val * 10 + (ch - '0');
    }
    return val;
}

fn parseUint32(s: []const u8): u32? {
    const v = parseUint64(s) orelse return null;
    if (v > std.math.maxInt(u32)) return null;
    return @intCast(v);
}

fn parseFixedUint(s: []const u8): u16? {
    if (s.len == 0) return null;
    let val: u16 = 0;
    for (ch of s) {
        if (!isDigit(ch)) return null;
        val = val * 10 + (ch - '0');
    }
    return val;
}

fn skipSpaces(line: []const u8, start: usize): usize {
    let i = start;
    while (i < line.len and (line[i] == ' ' or line[i] == '\t')) {
        i += 1;
    }
    return i;
}

fn nextToken(line: []const u8, start: usize): struct { token: []const u8, next_pos: usize }? {
    const s = skipSpaces(line, start);
    if (s >= line.len) return null;
    let e = s;
    while (e < line.len and line[e] != ' ' and line[e] != '\t') {
        e += 1;
    }
    return .{ .token = line[s..e], .next_pos = e };
}

fn isFirstLineComment(line: []const u8): bool {
    const t = trim(line);
    if (t.len == 0) return true;
    return std.mem.startsWith(u8, t, "total ") or std.mem.startsWith(u8, t, "Total ");
}

// ============================================================================
// MLSD Parser (RFC 3659 Section 7)
// ============================================================================

/// Parse date as specified in RFC 3659 Section 2.3: YYYYMMDDHHMMSS[.sss]
pub fn parseMLSxDate(fact: []const u8): FtpDateTime? {
    if (fact.len < 14) return null;
    const year = parseFixedUint(fact[0..4]) orelse return null;
    const month_u16 = parseFixedUint(fact[4..6]) orelse return null;
    const day_u16 = parseFixedUint(fact[6..8]) orelse return null;
    const hour_u16 = parseFixedUint(fact[8..10]) orelse return null;
    const min_u16 = parseFixedUint(fact[10..12]) orelse return null;
    const sec_u16 = parseFixedUint(fact[12..14]) orelse return null;

    if (month_u16 < 1 or month_u16 > 12) return null;
    if (day_u16 < 1 or day_u16 > 31) return null;
    if (hour_u16 > 23 or min_u16 > 59 or sec_u16 > 60) return null;

    let ms: u16 = 0;
    if (fact.len > 14) {
        if (fact[14] != '.') return null;
        const frac = fact[15..];
        if (frac.len == 0) return null;
        let digits: usize = 0;
        let mult: u16 = 100;
        for (ch of frac) {
            if (!isDigit(ch)) return null;
            if (digits < 3) {
                ms += @as(u16, ch - '0') * mult;
                mult /= 10;
            }
            digits += 1;
        }
    }

    return FtpDateTime.init(
        year,
        @intCast(month_u16),
        @intCast(day_u16),
        @intCast(hour_u16),
        @intCast(min_u16),
        @intCast(sec_u16),
        ms,
    );
}

/// Returns true if a given line might be part of an MLSD listing.
pub fn testLineMLSD(line: []const u8): bool {
    if (line.len == 0) return false;
    // Leading space is valid MLSD (no facts, just " filename")
    if (line[0] == ' ') return line.len > 1;
    // Otherwise must start with fact-name=fact-val; ... followed by space
    const sp = std.mem.indexOfScalar(u8, line, ' ') orelse return false;
    if (sp == 0) return false;
    const facts_part = line[0..sp];
    if (facts_part[facts_part.len - 1] != ';') return false;
    const eq = std.mem.indexOfScalar(u8, facts_part, '=') orelse return false;
    if (eq == 0) return false;
    // Ensure fact name contains no ';' or '='
    for (ch of facts_part[0..eq]) {
        if (ch == ';' or ch == '=' or isSpace(ch)) return false;
    }
    return true;
}

fn parseUnixModeFact(val: []const u8): UnixPermissions? {
    if (val.len < 3) return null;
    const tail = val[val.len - 3 ..];
    for (ch of tail) {
        if (ch < '0' or ch > '7') return null;
    }
    return UnixPermissions.init(tail[0] - '0', tail[1] - '0', tail[2] - '0');
}

/// Parse a single MLSD listing line.
pub fn parseLineMLSD(allocator: std.mem.Allocator, line: []const u8): !FileInfo? {
    if (line.len == 0) return null;
    const sp = std.mem.indexOfScalar(u8, line, ' ') orelse return null;
    const facts_str = line[0..sp];
    const name = line[sp + 1 ..];
    if (name.len == 0) return null;

    let info = try FileInfo.initOwned(allocator, name);
    errdefer info.deinit();

    let is_cdir_or_pdir = false;
    let it = std.mem.splitScalar(u8, facts_str, ';');
    while (pair := it.next()) {
        if (pair.len == 0) continue;
        const eq = std.mem.indexOfScalar(u8, pair, '=') orelse continue;
        const key = pair[0..eq];
        const val = pair[eq + 1 ..];

        if (eqIgnoreCase(key, "type")) {
            if (eqIgnoreCase(val, "file")) {
                info.file_type = FileType.File;
            } else if (eqIgnoreCase(val, "dir")) {
                info.file_type = FileType.Directory;
            } else if (eqIgnoreCase(val, "cdir") or eqIgnoreCase(val, "pdir")) {
                is_cdir_or_pdir = true;
            } else if (eqIgnoreCase(val, "os.unix=symlink") or std.mem.startsWith(u8, val, "OS.unix=slink")) {
                info.file_type = FileType.SymbolicLink;
                if (colon := std.mem.indexOfScalar(u8, val, ':')) {
                    try info.setLink(allocator, val[colon + 1 ..]);
                }
            }
        } else if (eqIgnoreCase(key, "size") or eqIgnoreCase(key, "sizd")) {
            if (sz := parseUint64(val)) {
                info.size = sz;
            }
        } else if (eqIgnoreCase(key, "modify")) {
            try info.setRawModifiedAt(allocator, val);
            info.modified_at = parseMLSxDate(val);
        } else if (eqIgnoreCase(key, "unique")) {
            try info.setUniqueId(allocator, val);
        } else if (eqIgnoreCase(key, "unix.mode")) {
            info.permissions = parseUnixModeFact(val);
        } else if (eqIgnoreCase(key, "unix.owner") or eqIgnoreCase(key, "unix.ownername") or eqIgnoreCase(key, "unix.uid")) {
            try info.setUser(allocator, val);
        } else if (eqIgnoreCase(key, "unix.group") or eqIgnoreCase(key, "unix.groupname") or eqIgnoreCase(key, "unix.gid")) {
            try info.setGroup(allocator, val);
        }
    }

    if (is_cdir_or_pdir or std.mem.eql(u8, name, ".") or std.mem.eql(u8, name, "..")) {
        info.deinit();
        return null;
    }

    return info;
}

// ============================================================================
// DOS / Windows NT Parser
// ============================================================================

/// Returns true if a given line might be a DOS-style listing.
/// Example: `12-05-96  05:03PM       <DIR>          myDir`
pub fn testLineDOS(line: []const u8): bool {
    if (line.len < 16) return false;
    if (!isDigit(line[0]) or !isDigit(line[1])) return false;
    const t1 = nextToken(line, 0) orelse return false;
    const t2 = nextToken(line, t1.next_pos) orelse return false;
    const t3 = nextToken(line, t2.next_pos) orelse return false;
    const is_dir = std.mem.eql(u8, t3.token, "<DIR>");
    const is_num = parseUint64(t3.token) != null;
    if (!is_dir and !is_num) return false;
    const name_start = skipSpaces(line, t3.next_pos);
    return name_start < line.len;
}

/// Parse a single line of a DOS-style directory listing.
pub fn parseLineDOS(allocator: std.mem.Allocator, line: []const u8): !FileInfo? {
    const t1 = nextToken(line, 0) orelse return null;
    const t2 = nextToken(line, t1.next_pos) orelse return null;
    const t3 = nextToken(line, t2.next_pos) orelse return null;
    const name_start = skipSpaces(line, t3.next_pos);
    if (name_start >= line.len) return null;
    const name = line[name_start..];
    if (std.mem.eql(u8, name, ".") or std.mem.eql(u8, name, "..")) return null;

    let info = try FileInfo.initOwned(allocator, name);
    errdefer info.deinit();

    if (std.mem.eql(u8, t3.token, "<DIR>")) {
        info.file_type = FileType.Directory;
        info.size = 0;
    } else if (sz := parseUint64(t3.token)) {
        info.file_type = FileType.File;
        info.size = sz;
    } else {
        info.deinit();
        return null;
    }

    const raw_mod = try std.fmt.allocPrint(allocator, "{s} {s}", .{ t1.token, t2.token });
    info.raw_modified_at = raw_mod;
    return info;
}

// ============================================================================
// Unix Parser (ls -l style)
// ============================================================================

fn parsePermissionTriad(triad: []const u8): u8 {
    let bits: u8 = 0;
    if (triad.len >= 1 and triad[0] == 'r') bits |= UnixPermission.Read;
    if (triad.len >= 2 and triad[1] == 'w') bits |= UnixPermission.Write;
    if (triad.len >= 3) {
        const c = triad[2];
        if (c == 'x' or c == 's' or c == 't') bits |= UnixPermission.Execute;
    }
    return bits;
}

fn isUnixTypeChar(ch: u8): bool {
    return ch == '-' or ch == 'd' or ch == 'l' or ch == 'b' or ch == 'c' or ch == 'p' or ch == 's';
}

fn isPermChar(ch: u8): bool {
    return ch == '-' or ch == 'r' or ch == 'w' or ch == 'x' or ch == 's' or ch == 'S' or ch == 't' or ch == 'T';
}

/// Returns true if a given line might be a Unix-style listing.
/// Example: `-rw-r--r--+   1 patrick  staff   1057 Dec 11 14:35 test.txt`
pub fn testLineUnix(line: []const u8): bool {
    if (line.len < 10) return false;
    if (!isUnixTypeChar(line[0])) return false;
    for (i of 1..10) {
        if (!isPermChar(line[i])) return false;
    }
    return true;
}

/// Parse a single line of a Unix-style directory listing.
pub fn parseLineUnix(allocator: std.mem.Allocator, line: []const u8): !FileInfo? {
    if (!testLineUnix(line)) return null;
    const t_perm = nextToken(line, 0) orelse return null;
    const t_links = nextToken(line, t_perm.next_pos) orelse return null;
    const t_user = nextToken(line, t_links.next_pos) orelse return null;
    const t_group = nextToken(line, t_user.next_pos) orelse return null;
    const t_size = nextToken(line, t_group.next_pos) orelse return null;
    const t_month = nextToken(line, t_size.next_pos) orelse return null;
    const t_day = nextToken(line, t_month.next_pos) orelse return null;
    const t_time_or_year = nextToken(line, t_day.next_pos) orelse return null;

    const name_start = skipSpaces(line, t_time_or_year.next_pos);
    if (name_start >= line.len) return null;
    const full_name = line[name_start..];
    if (std.mem.eql(u8, full_name, ".") or std.mem.eql(u8, full_name, "..")) return null;

    let actual_name = full_name;
    let link_target: ([]const u8)? = null;
    if (t_perm.token[0] == 'l') {
        if (arrow := std.mem.indexOf(u8, full_name, " -> ")) {
            actual_name = full_name[0..arrow];
            link_target = full_name[arrow + 4 ..];
        }
    }

    let info = try FileInfo.initOwned(allocator, actual_name);
    errdefer info.deinit();

    info.file_type = switch (t_perm.token[0]) {
        'd' => FileType.Directory,
        'l' => FileType.SymbolicLink,
        '-' => FileType.File,
        else => FileType.Unknown,
    };

    info.permissions = UnixPermissions.init(
        parsePermissionTriad(t_perm.token[1..4]),
        parsePermissionTriad(t_perm.token[4..7]),
        parsePermissionTriad(t_perm.token[7..10]),
    );

    info.hard_link_count = parseUint32(t_links.token);
    try info.setUser(allocator, t_user.token);
    try info.setGroup(allocator, t_group.token);
    info.size = parseUint64(t_size.token) orelse 0;
    info.raw_modified_at = try std.fmt.allocPrint(
        allocator,
        "{s} {s} {s}",
        .{ t_month.token, t_day.token, t_time_or_year.token },
    );

    if (lt := link_target) {
        try info.setLink(allocator, lt);
    }

    return info;
}

// ============================================================================
// Auto-detecting parseList
// ============================================================================

pub struct ParsedList {
    items: std.ArrayListUnmanaged(FileInfo) = .empty,
    format: ListingFormat = ListingFormat.Unknown,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        for (*item of _.items.items) {
            item.deinit();
        }
        _.items.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn get(idx: usize): FileInfo? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }
}

/// Detect the directory listing format from the first non-blank, non-comment line.
pub fn detectListingFormat(raw_list: []const u8): ListingFormat {
    let it = std.mem.splitScalar(u8, raw_list, '\n');
    while (raw_line := it.next()) {
        let line = raw_line;
        if (line.len > 0 and line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }
        if (isFirstLineComment(line)) continue;
        if (testLineUnix(line)) return ListingFormat.Unix;
        if (testLineDOS(line)) return ListingFormat.Dos;
        if (testLineMLSD(line)) return ListingFormat.Mlsd;
        return ListingFormat.Unknown;
    }
    return ListingFormat.Unknown;
}

/// Parse a raw FTP directory listing (Unix, DOS, or MLSD) into a list of FileInfo entries.
pub fn parseList(allocator: std.mem.Allocator, raw_list: []const u8): !ParsedList {
    const fmt = detectListingFormat(raw_list);
    let result = ParsedList{
        .items = .empty,
        .format = fmt,
        .allocator = allocator,
    };
    errdefer result.deinit();

    if (fmt == ListingFormat.Unknown) return result;

    let it = std.mem.splitScalar(u8, raw_list, '\n');
    while (raw_line := it.next()) {
        let line = raw_line;
        if (line.len > 0 and line[line.len - 1] == '\r') {
            line = line[0 .. line.len - 1];
        }
        if (trim(line).len == 0) continue;
        if (isFirstLineComment(line)) continue;

        const maybe_entry: FileInfo? = switch (fmt) {
            ListingFormat.Unix => try parseLineUnix(allocator, line),
            ListingFormat.Dos => try parseLineDOS(allocator, line),
            ListingFormat.Mlsd => try parseLineMLSD(allocator, line),
            ListingFormat.Unknown => null,
        };

        if (entry := maybe_entry) {
            try result.items.append(allocator, entry);
        }
    }

    return result;
}
