// Shebang extraction and PATH lookup helpers for `gix-command` (1:1 port of `src/lib.rs` helpers).
const std = @import("std");
import { trim } from "cap:ascii";
import { arguments } from "./parse.cp";

/// Shebang information as parsed from a buffer that should contain at least one line.
pub struct ShebangData {
    /// The interpreter to run.
    pub interpreter: []u8,
    /// Arguments following the interpreter, split like `parse.commandLine()`, or empty if malformed.
    pub args: std.ArrayList([]u8),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.interpreter); }
        for (a of _.args.items) unsafe { alloc.free(a); }
        _.args.deinit(alloc);
    }
}

/// Parse `buf` to extract all shebang (`#!<interpreter> [args...]`) information.
pub fn parseShebang(alloc: std.mem.Allocator, buf: []const u8): !ShebangData? {
    // Extract first line (stripping trailing \n or \r\n)
    let line_end: usize = buf.len;
    if (nl := std.mem.indexOfScalar(u8, buf, '\n')) {
        line_end = nl;
        if (line_end > 0 && buf[line_end - 1] == '\r') {
            line_end -= 1;
        }
    }
    let line = buf[0..line_end];
    if (line.len < 2 || line[0] != '#' || line[1] != '!') {
        return null;
    }
    line = line[2..];

    // Find last slash or backslash
    let slash_idx_opt: usize? = null;
    let i: usize = line.len;
    while (i > 0) {
        i -= 1;
        if (line[i] == '/' || line[i] == '\\') {
            slash_idx_opt = i;
            break;
        }
    }
    const slash_idx = slash_idx_opt orelse return null;

    let space_idx: usize = line.len;
    if (sp := std.mem.indexOfScalar(u8, line[slash_idx..], ' ')) {
        space_idx = slash_idx + sp;
    }

    const interp_slice = trim(line[0..space_idx]);
    const args_slice = trim(line[space_idx..]);

    const interpreter = unsafe { alloc.dupe(u8, interp_slice) }?;
    errdefer { unsafe { alloc.free(interpreter); } }

    const parsed_args = arguments(alloc, args_slice) catch std.ArrayList([]u8).empty;
    return ShebangData{
        .interpreter = interpreter,
        .args = parsed_args,
    };
}

/// Return whether `command` is a single path component eligible for `PATH` lookup
/// (no `/` or `\` separators).
pub fn isBareCommand(command: []const u8): bool {
    if (command.len == 0) return false;
    return std.mem.indexOfAny(u8, command, "/\\") == null;
}

/// Split a joined `PATH` string using the given delimiter (e.g. `':'` on POSIX, `';'` on Windows),
/// omitting empty entries.
pub fn splitPaths(alloc: std.mem.Allocator, joined_paths: []const u8, delim: u8): !std.ArrayList([]const u8) {
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(alloc);
    let it = std.mem.splitScalar(u8, joined_paths, delim);
    while (part := it.next()) {
        if (part.len > 0) {
            out.append(alloc, part)?;
        }
    }
    return out;
}

/// Check whether a path has an explicit file extension (e.g., `.exe`, `.sh`).
pub fn hasExtension(path: []const u8): bool {
    const base = std.fs.path.basename(path);
    if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
        return dot > 0 && dot + 1 < base.len;
    }
    return false;
}

/// Represent a failed lookup of `command` in `PATH` without permitting another ambient search.
pub fn preventFurtherPathLookup(
    alloc: std.mem.Allocator,
    command: []const u8,
    joined_paths: []const u8,
    delim: u8,
): ![]u8 {
    let paths = splitPaths(alloc, joined_paths, delim)?;
    defer paths.deinit(alloc);
    if (paths.items.len > 0) {
        return std.fs.path.join(alloc, &.{ paths.items[0], command });
    }
    // Trailing separator prevents ambient search
    let out = unsafe { alloc.alloc(u8, command.len + 1) }?;
    @memcpy(out[0..command.len], command);
    out[command.len] = '/';
    return out;
}

/// Parse the shebang (`#!<path>`) from the first 100 bytes of `executable` on disk.
pub fn extractInterpreter(alloc: std.mem.Allocator, io: std.Io, executable: []const u8): !ShebangData? {
    const file = std.Io.Dir.cwd().openFile(io, executable, .{}) catch return null;
    defer file.close(io);
    let buf: [100]u8 = undefined;
    const n = file.readPositionalAll(io, &buf, 0) catch return null;
    return parseShebang(alloc, buf[0..n]);
}
