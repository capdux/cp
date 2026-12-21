// Path security validation (traversal/symlink escape prevention) and VirtualFs for safe TAR unpacking.
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Returns `true` if `path` starts with `/` or a Windows drive prefix (`C:\` / `C:/`).
pub fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/' or path[0] == '\\') return true;
    if (path.len >= 2 and path[1] == ':') return true;
    return false;
}

/// Returns `true` if any component in `path` is `..`.
pub fn hasParentTraversal(path: []const u8): bool {
    let it = std.mem.splitAny(u8, path, "/\\");
    while (comp := it.next()) {
        if (std.mem.eql(u8, comp, "..")) return true;
    }
    return false;
}

/// Validates and normalizes an archive entry path for safe extraction:
/// - Rejects embedded NUL bytes
/// - Rejects absolute paths
/// - Rejects `..` parent traversal components
/// - Collapses `.` and duplicate `/` separators
pub fn sanitizeArchivePath(allocator: std.mem.Allocator, raw_path: []const u8): ![]u8 {
    if (std.mem.indexOfScalar(u8, raw_path, 0) != null) return error.PathContainsNul;
    if (isAbsolutePath(raw_path)) return error.AbsolutePathRejected;

    let out = OwnedBytes.init(allocator);

    let it = std.mem.splitAny(u8, raw_path, "/\\");
    while (comp := it.next()) {
        if (comp.len == 0 or std.mem.eql(u8, comp, ".")) continue;
        if (std.mem.eql(u8, comp, "..")) return error.PathTraversal;
        if (out.items.len > 0) {
            out.appendByte('/')?;
        }
        out.appendSlice(comp)?;
    }

    return out.toOwnedSlice();
}

/// Validates that a symlink or hardlink target from `entry_path` does not escape the extraction root
/// when `allow_external_symlinks` is `false`.
pub fn validateLinkTarget(
    entry_path: []const u8,
    target: []const u8,
    allow_external_symlinks: bool,
): !void {
    if (std.mem.indexOfScalar(u8, target, 0) != null) return error.PathContainsNul;
    if (allow_external_symlinks) return;
    if (isAbsolutePath(target)) return error.ExternalSymlinkRejected;

    // Count directory depth of `entry_path`'s parent directory
    let depth: isize = 0;
    if (last_slash := std.mem.lastIndexOfScalar(u8, entry_path, '/')) {
        let it = std.mem.splitScalar(u8, entry_path[0..last_slash], '/');
        while (comp := it.next()) {
            if (comp.len > 0 and !std.mem.eql(u8, comp, ".")) {
                depth += 1;
            }
        }
    }

    // Walk `target` components ensuring depth never drops below 0
    let t_it = std.mem.splitAny(u8, target, "/\\");
    while (comp := t_it.next()) {
        if (comp.len == 0 or std.mem.eql(u8, comp, ".")) continue;
        if (std.mem.eql(u8, comp, "..")) {
            depth -= 1;
            if (depth < 0) return error.ExternalSymlinkRejected;
        } else {
            depth += 1;
        }
    }
}

/// Entry kind stored in `VirtualFs`.
pub const VirtualNodeKind = enum(u8) {
    File = 0,
    Directory = 1,
    Symlink = 2,
    HardLink = 3,
};

/// A single extracted filesystem node inside `VirtualFs`.
pub const VirtualNode = struct {
    path: []u8,
    kind: VirtualNodeKind,
    data: []u8,
    link_target: []u8,
    mode: u32,
    mtime: u64,
    uid: u64,
    gid: u64,
};

/// In-memory virtual filesystem for safe, deterministic TAR unpacking and verification.
pub const VirtualFs = struct {
    allocator: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(VirtualNode),

    pub static fn init(allocator: std.mem.Allocator): VirtualFs {
        return VirtualFs {
            allocator: allocator,
            nodes: std.ArrayListUnmanaged(VirtualNode).empty,
        };
    }

    pub fn deinit(*_) {
        for (node in _.nodes.items) {
            unsafe { _.allocator.free(node.path); }
            unsafe { _.allocator.free(node.data); }
            unsafe { _.allocator.free(node.link_target); }
        }
        _.nodes.deinit(_.allocator);
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn find(path: []const u8): (*const VirtualNode)? {
        for (i in 0.._.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[i].path, path)) {
                return &_.nodes.items[i];
            }
        }
        return null;
    }

    fn findIndex(path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[i].path, path)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Ensures all parent directory components of `clean_path` exist in `VirtualFs`.
    pub fn ensureParents(*_, clean_path: []const u8): !void {
        let i: usize = 0;
        while (i < clean_path.len) {
            if (clean_path[i] == '/') {
                const dir_slice = clean_path[0..i];
                if (dir_slice.len > 0) {
                    if (existing := _.find(dir_slice)) {
                        if (existing.kind != .Directory) return error.NotADirectory;
                    } else {
                        _.putDir(dir_slice, 0o755, 0, 0, 0, true)?;
                    }
                }
            }
            i += 1;
        }
    }

    pub fn putDir(*_, clean_path: []const u8, mode: u32, mtime: u64, uid: u64, gid: u64, overwrite: bool): !void {
        if (clean_path.len == 0) return;
        if (idx := _.findIndex(clean_path)) {
            if (_.nodes.items[idx].kind == .Directory) {
                _.nodes.items[idx].mode = mode;
                _.nodes.items[idx].mtime = mtime;
                return;
            }
            if (!overwrite) return error.AlreadyExists;
            _.nodes.items[idx].kind = .Directory;
            _.nodes.items[idx].mode = mode;
            _.nodes.items[idx].mtime = mtime;
            return;
        }
        const p = unsafe { _.allocator.dupe(u8, clean_path) }?;
        errdefer { unsafe { _.allocator.free(p); } }
        const empty_d = unsafe { _.allocator.alloc(u8, 0) }?;
        errdefer { unsafe { _.allocator.free(empty_d); } }
        const empty_l = unsafe { _.allocator.alloc(u8, 0) }?;
        errdefer { unsafe { _.allocator.free(empty_l); } }
        _.nodes.append(_.allocator, VirtualNode {
            path: p,
            kind: .Directory,
            data: empty_d,
            link_target: empty_l,
            mode: mode,
            mtime: mtime,
            uid: uid,
            gid: gid,
        })?;
    }

    pub fn putFile(
        *_,
        clean_path: []const u8,
        content: []const u8,
        mode: u32,
        mtime: u64,
        uid: u64,
        gid: u64,
        overwrite: bool,
    ): !void {
        _.ensureParents(clean_path)?;
        if (idx := _.findIndex(clean_path)) {
            if (!overwrite) return error.AlreadyExists;
            const new_data = unsafe { _.allocator.dupe(u8, content) }?;
            unsafe { _.allocator.free(_.nodes.items[idx].data); }
            _.nodes.items[idx].kind = .File;
            _.nodes.items[idx].data = new_data;
            _.nodes.items[idx].mode = mode;
            _.nodes.items[idx].mtime = mtime;
            _.nodes.items[idx].uid = uid;
            _.nodes.items[idx].gid = gid;
            return;
        }
        const p = unsafe { _.allocator.dupe(u8, clean_path) }?;
        errdefer { unsafe { _.allocator.free(p); } }
        const d = unsafe { _.allocator.dupe(u8, content) }?;
        errdefer { unsafe { _.allocator.free(d); } }
        const empty_l = unsafe { _.allocator.alloc(u8, 0) }?;
        errdefer { unsafe { _.allocator.free(empty_l); } }
        _.nodes.append(_.allocator, VirtualNode {
            path: p,
            kind: .File,
            data: d,
            link_target: empty_l,
            mode: mode,
            mtime: mtime,
            uid: uid,
            gid: gid,
        })?;
    }

    pub fn putLink(
        *_,
        clean_path: []const u8,
        target: []const u8,
        is_symlink: bool,
        mode: u32,
        mtime: u64,
        uid: u64,
        gid: u64,
        overwrite: bool,
    ): !void {
        _.ensureParents(clean_path)?;
        const kind: VirtualNodeKind = if (is_symlink) .Symlink else .HardLink;
        if (idx := _.findIndex(clean_path)) {
            if (!overwrite) return error.AlreadyExists;
            const new_t = unsafe { _.allocator.dupe(u8, target) }?;
            unsafe { _.allocator.free(_.nodes.items[idx].link_target); }
            _.nodes.items[idx].kind = kind;
            _.nodes.items[idx].link_target = new_t;
            _.nodes.items[idx].mode = mode;
            _.nodes.items[idx].mtime = mtime;
            return;
        }
        const p = unsafe { _.allocator.dupe(u8, clean_path) }?;
        errdefer { unsafe { _.allocator.free(p); } }
        const empty_d = unsafe { _.allocator.alloc(u8, 0) }?;
        errdefer { unsafe { _.allocator.free(empty_d); } }
        const t = unsafe { _.allocator.dupe(u8, target) }?;
        errdefer { unsafe { _.allocator.free(t); } }
        _.nodes.append(_.allocator, VirtualNode {
            path: p,
            kind: kind,
            data: empty_d,
            link_target: t,
            mode: mode,
            mtime: mtime,
            uid: uid,
            gid: gid,
        })?;
    }
};
