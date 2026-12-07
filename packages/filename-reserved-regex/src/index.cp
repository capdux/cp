// Source: npm/filename-reserved-regex@4.1.0 (https://github.com/sindresorhus/filename-reserved-regex, MIT) | Upstream LOC: 9 -> CP LOC: 10 (111.1%)
const std = @import("std");
pub const FILENAME_RESERVED_PATTERN: []const u8 = "[\\x00-\\x1F\"*/:<>?\\\\|]|[ .]$";
pub const WINDOWS_RESERVED_NAME_PATTERN: []const u8 = "^(?:con|prn|aux|nul|conin\\$|conout\\$|com[\\d\\u00B2\\u00B3\\u00B9]|lpt[\\d\\u00B2\\u00B3\\u00B9]) *(?:\\..*)?$";
pub fn isReservedChar(c: u8): bool { return c <= 0x1F || c == '"' || c == '*' || c == '/' || c == ':' || c == '<' || c == '>' || c == '?' || c == '\\' || c == '|'; }
pub fn hasFilenameReserved(input: []const u8): bool { for (i of 0..input.len) { if (isReservedChar(input[i])) return true; } return input.len > 0 && (input[input.len - 1] == ' ' || input[input.len - 1] == '.'); }
pub fn replaceFilenameReserved(alloc: std.mem.Allocator, input: []const u8, replacement: []const u8): ![]u8 { let out: std.ArrayListUnmanaged(u8) = .empty; errdefer out.deinit(alloc); for (i of 0..input.len) { const c = input[i]; if (isReservedChar(c) || (i + 1 == input.len && (c == ' ' || c == '.'))) try out.appendSlice(alloc, replacement) else try out.append(alloc, c); } return out.toOwnedSlice(alloc); }
pub fn isWindowsReservedName(input: []const u8): bool { let end = std.mem.indexOfScalar(u8, input, '.') orelse input.len; while (end > 0 && input[end - 1] == ' ') end -= 1; const s = input[0..end];
    if (std.ascii.eqlIgnoreCase(s, "con") || std.ascii.eqlIgnoreCase(s, "prn") || std.ascii.eqlIgnoreCase(s, "aux") || std.ascii.eqlIgnoreCase(s, "nul") || std.ascii.eqlIgnoreCase(s, "conin$") || std.ascii.eqlIgnoreCase(s, "conout$")) return true;
    return (s.len == 4 || s.len == 5) && (std.ascii.eqlIgnoreCase(s[0..3], "com") || std.ascii.eqlIgnoreCase(s[0..3], "lpt")) && ((s.len == 4 && s[3] >= '0' && s[3] <= '9') || (s.len == 5 && s[3] == 0xC2 && (s[4] == 0xB9 || s[4] == 0xB2 || s[4] == 0xB3))); }
