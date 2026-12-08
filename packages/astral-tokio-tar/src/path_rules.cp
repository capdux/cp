// POSIX permission bitflags, --strip-components, glob matching, and Windows reserved name checks.
const std = @import("std");
import { EntryType } from "./entry_type.cp";

/// Structured POSIX file mode bits (`rwxrwxrwx` + setuid/setgid/sticky).
pub const PermissionBits = struct {
    raw: u32,

    pub static fn fromMode(mode: u32): PermissionBits {
        return PermissionBits { raw: mode & 0o7777 };
    }

    pub fn ownerRead(): bool { return (_.raw & 0o400) != 0; }
    pub fn ownerWrite(): bool { return (_.raw & 0o200) != 0; }
    pub fn ownerExec(): bool { return (_.raw & 0o100) != 0; }
    pub fn groupRead(): bool { return (_.raw & 0o040) != 0; }
    pub fn groupWrite(): bool { return (_.raw & 0o020) != 0; }
    pub fn groupExec(): bool { return (_.raw & 0o010) != 0; }
    pub fn otherRead(): bool { return (_.raw & 0o004) != 0; }
    pub fn otherWrite(): bool { return (_.raw & 0o002) != 0; }
    pub fn otherExec(): bool { return (_.raw & 0o001) != 0; }
    pub fn hasSetuid(): bool { return (_.raw & 0o4000) != 0; }
    pub fn hasSetgid(): bool { return (_.raw & 0o2000) != 0; }
    pub fn hasSticky(): bool { return (_.raw & 0o1000) != 0; }

    /// Strips setuid/setgid/sticky bits for safe unprivileged extraction.
    pub fn sanitized(): PermissionBits {
        return PermissionBits { raw: _.raw & 0o0777 };
    }

    /// Formats a 10-character `ls -l` mode string (e.g. `"-rwxr-xr-x"`, `"drwxr-xr-x"`).
    pub fn formatLsMode(entry_type: EntryType): [10]u8 {
        let out: [10]u8 = undefined;
        out[0] = if (entry_type.isDir())
            'd'
        else if (entry_type.isSymlink())
            'l'
        else if (entry_type.isFifo())
            'p'
        else if (entry_type.isCharacterSpecial())
            'c'
        else if (entry_type.isBlockSpecial())
            'b'
        else
            '-';

        out[1] = if (_.ownerRead()) 'r' else '-';
        out[2] = if (_.ownerWrite()) 'w' else '-';
        out[3] = if (_.hasSetuid()) (if (_.ownerExec()) 's' else 'S') else (if (_.ownerExec()) 'x' else '-');
        out[4] = if (_.groupRead()) 'r' else '-';
        out[5] = if (_.groupWrite()) 'w' else '-';
        out[6] = if (_.hasSetgid()) (if (_.groupExec()) 's' else 'S') else (if (_.groupExec()) 'x' else '-');
        out[7] = if (_.otherRead()) 'r' else '-';
        out[8] = if (_.otherWrite()) 'w' else '-';
        out[9] = if (_.hasSticky()) (if (_.otherExec()) 't' else 'T') else (if (_.otherExec()) 'x' else '-');
        return out;
    }
};

/// Strips the first `count` leading path components (like GNU `tar --strip-components=N`).
/// Returns `null` if the path has `<= count` components.
pub fn stripPathComponents(path: []const u8, count: usize): ([]const u8)? {
    if (count == 0) return path;
    let remaining = count;
    let i: usize = 0;
    while (i < path.len and remaining > 0) {
        // Skip leading slashes
        while (i < path.len and path[i] == '/') i += 1;
        if (i >= path.len) return null;
        // Advance to next slash
        while (i < path.len and path[i] != '/') i += 1;
        remaining -= 1;
    }
    while (i < path.len and path[i] == '/') i += 1;
    if (i >= path.len) return null;
    return path[i..];
}

/// Matches `text` against a glob `pattern` supporting `*` (any sequence) and `?` (any single byte).
pub fn matchGlob(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len and (pattern[pi] == '?' or pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len and pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }

    while (pi < pattern.len and pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

/// Checks whether a filename component is a Windows reserved DOS device name
/// (`CON`, `PRN`, `AUX`, `NUL`, `COM1`..`COM9`, `LPT1`..`LPT9`), case-insensitively.
pub fn isWindowsReservedName(component: []const u8): bool {
    const dot = std.mem.indexOfScalar(u8, component, '.');
    const stem = if (d := dot) component[0..d] else component;
    if (stem.len < 3 or stem.len > 4) return false;

    let upper: [4]u8 = undefined;
    for (i in 0..stem.len) {
        const ch = stem[i];
        upper[i] = if (ch >= 'a' and ch <= 'z') ch - 32 else ch;
    }
    const s = upper[0..stem.len];
    if (stem.len == 3) {
        return std.mem.eql(u8, s, "CON") or
            std.mem.eql(u8, s, "PRN") or
            std.mem.eql(u8, s, "AUX") or
            std.mem.eql(u8, s, "NUL");
    }
    if (std.mem.startsWith(u8, s, "COM") or std.mem.startsWith(u8, s, "LPT")) {
        return s[3] >= '1' and s[3] <= '9';
    }
    return false;
}

/// Returns `true` if any component of `path` is a Windows reserved device name.
pub fn hasWindowsReservedComponent(path: []const u8): bool {
    let it = std.mem.splitAny(u8, path, "/\\");
    while (comp := it.next()) {
        if (isWindowsReservedName(comp)) return true;
    }
    return false;
}
