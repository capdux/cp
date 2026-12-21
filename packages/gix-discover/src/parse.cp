// Gitdir file parsing and core constants/errors for `gix-discover`.
// Ported 1:1 from `gix-discover/src/lib.rs` and `gix-discover/src/parse.rs`.

const std = @import("std");

/// The name of the `.git` directory.
export const DOT_GIT_DIR: []const u8 = ".git";

/// The name of the `modules` sub-directory within a `.git` directory for submodule checkouts.
export const MODULES: []const u8 = "modules";

/// Maximum size in bytes allowed when reading `.git` / `commondir` / `gitdir` files.
export const MAX_GITFILE_SIZE: usize = 1024 * 64;

/// Error classification for `gix-discover` operations.
export enum DiscoverError {
    None,
    IoError,
    NotFound,
    NotADirectory,
    FileTooLarge,
    EmptyPathFile,
    InvalidGitdirFormat,
    InvalidHead,
    MissingHead,
    MissingObjectsDir,
    MissingRefsDir,
    InvalidCommondir,
    PathEscapesRoot,
    NoCeilingMatch,
    NoGitRepository,
    NoGitRepositoryWithinCeiling,
    NoGitRepositoryWithinFs,
    NoTrustedGitRepository,
    TrustCheckFailed,
    OutOfMemory,
}

/// Result of parsing or resolving a path string.
export union(enum) PathBufResult {
    ok: []u8,
    err: DiscoverError,
}

/// Trim trailing ASCII whitespace (` `, `\t`, `\r`, `\n`, `\x0b`, `\x0c`).
export fn trimAsciiEnd(bytes: []const u8): []const u8 {
    let end = bytes.len;
    while (end > 0) {
        const c = bytes[end - 1];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == 0x0b || c == 0x0c) {
            end -= 1;
        } else {
            break;
        }
    }
    return bytes[0..end];
}

/// Parse typical `gitdir: <path>` files as seen in worktrees and submodules.
/// Mirrors `gix_discover::parse::gitdir`.
export fn parseGitdir(alloc: std.mem.Allocator, input: []const u8): PathBufResult {
    const prefix = "gitdir: ";
    if (!std.mem.startsWith(u8, input, prefix)) {
        return PathBufResult { err: DiscoverError.InvalidGitdirFormat };
    }
    const rest = trimAsciiEnd(input[prefix.len..]);
    if (rest.len == 0) {
        return PathBufResult { err: DiscoverError.InvalidGitdirFormat };
    }
    if (!std.unicode.utf8ValidateSlice(rest)) {
        return PathBufResult { err: DiscoverError.InvalidGitdirFormat };
    }
    const dup = unsafe { alloc.dupe(u8, rest) } catch return PathBufResult { err: DiscoverError.OutOfMemory };
    return PathBufResult { ok: dup };
}
