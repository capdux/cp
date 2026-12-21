// Functions for expanding repository paths (user home directories).
//
// Ported 1:1 from `gix_url::expand_path` (crates.io/gix-url@0.41.0).

const std = @import("std");
import { UrlError } from "./scheme.cp";

/// Discriminant for `ForUser`.
pub enum ForUserKind {
    /// The currently logged-in user.
    Current,
    /// The user with a specific username.
    Name,
}

/// The user whose home directory a repository path refers to.
pub struct ForUser {
    pub kind: ForUserKind;
    pub name: ([]const u8)?;

    /// Represent the currently logged-in user (`~`).
    pub static fn current(): ForUser {
        return ForUser { kind: ForUserKind.Current, name: null };
    }

    /// Represent a named user (`~user`).
    pub static fn named(username: []const u8): ForUser {
        return ForUser { kind: ForUserKind.Name, name: username };
    }

    /// Convert to optional username (`null` for `Current`, `name` for `Name`).
    pub fn intoName(): ([]const u8)? {
        if (_.kind == ForUserKind.Name) {
            return _.name;
        }
        return null;
    }

    /// Compare two `ForUser` values for equality.
    pub fn eql(other: ForUser): bool {
        if (_.kind != other.kind) return false;
        if (a := _.name) {
            if (b := other.name) {
                return std.mem.eql(u8, a, b);
            }
            return false;
        }
        return other.name == null;
    }
}

/// Result of parsing a repository path for a leading `/~` or `/~user` prefix.
pub struct ParsedExpandPath {
    pub user: ForUser?;
    pub path: []const u8;
}

/// Parse user information from `path`, returning `(possible user, adjusted path)`.
///
/// Supported formats for user extraction:
/// - `/~/repopath` -> `(ForUser.current(), "/repopath")`
/// - `/~user/repopath` -> `(ForUser.named("user"), "/repopath")`
///
/// Paths without a leading slash or home marker are returned unchanged with `user = null`.
pub fn expandPathParse(allocator: std.mem.Allocator, path: []const u8): ParsedExpandPath! {
    if (path.len == 0 || path[0] != '/') {
        const dup = unsafe { allocator.dupe(u8, path) } catch return UrlError.OutOfMemory;
        return ParsedExpandPath { user: null, path: dup };
    }

    // Extract first path segment after leading '/'.
    const rest = path[1..];
    let firstSlash: usize = rest.len;
    let i: usize = 0;
    while (i < rest.len) {
        if (rest[i] == '/') {
            firstSlash = i;
            break;
        }
        i += 1;
    }

    const firstSeg = rest[0..firstSlash];
    if (firstSeg.len == 0 || firstSeg[0] != '~') {
        const dup = unsafe { allocator.dupe(u8, path) } catch return UrlError.OutOfMemory;
        return ParsedExpandPath { user: null, path: dup };
    }

    let user: ForUser = ForUser.current();
    if (firstSeg.len > 1) {
        const userDup = unsafe { allocator.dupe(u8, firstSeg[1..]) } catch return UrlError.OutOfMemory;
        user = ForUser.named(userDup);
    }

    if (firstSlash >= rest.len) {
        const root = unsafe { allocator.dupe(u8, "/") } catch return UrlError.OutOfMemory;
        return ParsedExpandPath { user: user, path: root };
    }

    const tail = rest[firstSlash..];
    const tailDup = unsafe { allocator.dupe(u8, tail) } catch return UrlError.OutOfMemory;
    return ParsedExpandPath { user: user, path: tailDup };
}

/// Convert a leading URL-style `/~/` or `/~user/` path into shell-style `~/` or `~user/` syntax.
///
/// Other paths are returned unchanged.
pub fn expandPathForShell(allocator: std.mem.Allocator, path: []const u8): ([]const u8)! {
    const parsed = expandPathParse(allocator, path) catch {
        return unsafe { allocator.dupe(u8, path) } catch return UrlError.OutOfMemory;
    };

    if (u := parsed.user) {
        if (u.kind == ForUserKind.Current) {
            return std.fmt.allocPrint(allocator, "~{s}", .{parsed.path}) catch return UrlError.OutOfMemory;
        }
        const uname = u.name ?? "";
        return std.fmt.allocPrint(allocator, "~{s}{s}", .{ uname, parsed.path }) catch return UrlError.OutOfMemory;
    }
    return parsed.path;
}

/// Strip leading `/` characters from `path` so it can be joined beneath a home directory.
fn stripLeadingSlashes(path: []const u8): []const u8 {
    let i: usize = 0;
    while (i < path.len && path[i] == '/') {
        i += 1;
    }
    return path[i..];
}

/// Expand `path` for the given `user`, resolving the home directory using `resolvedHome`.
///
/// When `user` is present, `resolvedHome` must be provided (otherwise `UrlError.HomeDirNotFound`
/// is returned) and the slash-prefixed adjusted `path` is joined below `resolvedHome`.
/// When `user` is `null`, `path` is returned unchanged.
pub fn expandPathWith(
    allocator: std.mem.Allocator,
    user: ForUser?,
    path: []const u8,
    resolvedHome: ([]const u8)?,
): ([]const u8)! {
    if (user != null) {
        const home = resolvedHome ?? return UrlError.HomeDirNotFound;
        const rel = stripLeadingSlashes(path);
        if (rel.len == 0) {
            return unsafe { allocator.dupe(u8, home) } catch return UrlError.OutOfMemory;
        }
        if (home.len > 0 && home[home.len - 1] == '/') {
            return std.fmt.allocPrint(allocator, "{s}{s}", .{ home, rel }) catch return UrlError.OutOfMemory;
        }
        return std.fmt.allocPrint(allocator, "{s}/{s}", .{ home, rel }) catch return UrlError.OutOfMemory;
    }
    return unsafe { allocator.dupe(u8, path) } catch return UrlError.OutOfMemory;
}

/// Expand `path` for the given `user` using an explicit `currentHome` directory.
///
/// For `ForUser.Current`, joins below `currentHome`.
/// For `ForUser.Name(u)`, joins below `<parent(currentHome)>/<u>`.
pub fn expandPath(
    allocator: std.mem.Allocator,
    user: ForUser?,
    path: []const u8,
    currentHome: ([]const u8)?,
): ([]const u8)! {
    if (u := user) {
        const home = currentHome ?? return UrlError.HomeDirNotFound;
        if (u.kind == ForUserKind.Current) {
            return expandPathWith(allocator, user, path, home);
        }
        const uname = u.name ?? "";
        const parent = std.fs.path.dirname(home) ?? return UrlError.HomeDirNotFound;
        const userHome = if (parent.len > 0 && parent[parent.len - 1] == '/')
            std.fmt.allocPrint(allocator, "{s}{s}", .{ parent, uname }) catch return UrlError.OutOfMemory
        else
            std.fmt.allocPrint(allocator, "{s}/{s}", .{ parent, uname }) catch return UrlError.OutOfMemory;
        return expandPathWith(allocator, user, path, userHome);
    }
    return unsafe { allocator.dupe(u8, path) } catch return UrlError.OutOfMemory;
}
