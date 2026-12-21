// packages/rtoolbox/src/fix_line_issues.cp — CLI read_line normalization
const std = @import("std");

pub const FixLineError = error{
    UnexpectedEof,
    OutOfMemory,
};

/// Ctrl-U (ASCII NAK, 0x15) clears the current line in POSIX terminals.
pub const CTRL_U: u8 = 0x15;

/// Zero-allocation slice version of `fixLineIssues`.
/// Validates trailing `\n`, strips `\n` and optional `\r`, and trims everything
/// up to and including the last Ctrl-U (`0x15`) control character.
pub fn fixLineIssuesSlice(line: []const u8): FixLineError![]const u8 {
    if (line.len == 0 || line[line.len - 1] != '\n') {
        return FixLineError.UnexpectedEof;
    }

    // Remove trailing '\n'
    let end: usize = line.len - 1;

    // Remove trailing '\r' if present
    if (end > 0 && line[end - 1] == '\r') {
        end -= 1;
    }

    const trimmed = line[0..end];

    // Ctrl-U removes everything before it in terminal input
    if (last_ctrl_u := std.mem.lastIndexOfScalar(u8, trimmed, CTRL_U)) {
        return trimmed[last_ctrl_u + 1 ..];
    }

    return trimmed;
}

/// Normalizes the return of `read_line()` in the context of a CLI application,
/// returning an owned copy allocated with `allocator`.
pub fn fixLineIssues(allocator: std.mem.Allocator, line: []const u8): FixLineError![]u8 {
    const slice = try fixLineIssuesSlice(line);
    return unsafe { allocator.dupe(u8, slice) } catch return FixLineError.OutOfMemory;
}
