// packages/unenv/src/fs_promises_mem.cp
// Virtual in-memory FileSystem shim for nodeless/edge runtimes
// (runtime/node/fs + runtime/node/fs/promises).

import { FsConstants, FsStats, FsDirent, pathNormalize, pathDirname, pathBasename } from "./fs_net_path.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const VirtualNodeKind = enum(u8) {
    file = 0,
    dir = 1,
    symlink = 2,
};

pub const VirtualNode = struct {
    path: []u8,
    kind: VirtualNodeKind,
    mode: u32,
    content: std.ArrayList(u8),
    link_target: ([]u8)? = null,
    mtime_ms: i64 = 0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        _.content.deinit(alloc);
        if (lt := _.link_target) unsafe { alloc.free(lt); }
    }

    pub fn toStats(): FsStats {
        const type_bits: u32 = switch (_.kind) {
            .file => FsConstants.S_IFREG,
            .dir => FsConstants.S_IFDIR,
            .symlink => FsConstants.S_IFLNK,
        };
        return .{
            mode: type_bits | (_.mode & 0o7777),
            size: u64(_.content.items.len),
            atimeMs: _.mtime_ms,
            mtimeMs: _.mtime_ms,
            ctimeMs: _.mtime_ms,
            birthtimeMs: _.mtime_ms,
        };
    }
};

pub struct VirtualFs {
    alloc: std.mem.Allocator,
    nodes: std.ArrayList(VirtualNode),
    clock_ms: i64 = 1700000000000,

    pub static fn init(alloc: std.mem.Allocator): !VirtualFs {
        let vfs = VirtualFs{
            alloc: alloc,
            nodes: .empty,
            clock_ms: 1700000000000,
        };
        errdefer vfs.deinit();
        // Root directory "/"
        try vfs.nodes.append(alloc, .{
            path: try unsafe { alloc.dupe(u8, "/") },
            kind: .dir,
            mode: 0o755,
            content: .empty,
            link_target: null,
            mtime_ms: vfs.clock_ms,
        });
        return vfs;
    }

    pub fn deinit(*_) {
        for (*n of _.nodes.items) n.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
    }

    fn findIndex(norm_path: []const u8): usize? {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[i].path, norm_path)) return i;
            i += 1;
        }
        return null;
    }

    pub fn existsSync(raw_path: []const u8): !bool {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        return _.findIndex(norm) != null;
    }

    pub fn access(raw_path: []const u8): !void {
        if (!(try _.existsSync(raw_path))) return error.ENOENT;
    }

    pub fn mkdir(*_, raw_path: []const u8, recursive: bool): !void {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        if (_.findIndex(norm) != null) {
            if (recursive) return;
            return error.EEXIST;
        }
        const parent = pathDirname(norm);
        if (!std.mem.eql(u8, parent, norm) and _.findIndex(parent) == null) {
            if (recursive) {
                try _.mkdir(parent, true);
            } else {
                return error.ENOENT;
            }
        }
        _.clock_ms += 1;
        try _.nodes.append(_.alloc, .{
            path: try unsafe { _.alloc.dupe(u8, norm) },
            kind: .dir,
            mode: 0o755,
            content: .empty,
            link_target: null,
            mtime_ms: _.clock_ms,
        });
    }

    pub fn writeFile(*_, raw_path: []const u8, data: []const u8): !void {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        const parent = pathDirname(norm);
        if (_.findIndex(parent) == null) return error.ENOENT;

        _.clock_ms += 1;
        if (idx := _.findIndex(norm)) {
            if (_.nodes.items[idx].kind == .dir) return error.EISDIR;
            _.nodes.items[idx].content.clearRetainingCapacity();
            try _.nodes.items[idx].content.appendSlice(_.alloc, data);
            _.nodes.items[idx].mtime_ms = _.clock_ms;
            return;
        }

        let buf = OwnedBytes.init(_.alloc);
        try buf.appendSlice(data);
        try _.nodes.append(_.alloc, .{
            path: try unsafe { _.alloc.dupe(u8, norm) },
            kind: .file,
            mode: 0o644,
            content: buf,
            link_target: null,
            mtime_ms: _.clock_ms,
        });
    }

    pub fn appendFile(*_, raw_path: []const u8, data: []const u8): !void {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        if (idx := _.findIndex(norm)) {
            if (_.nodes.items[idx].kind == .dir) return error.EISDIR;
            try _.nodes.items[idx].content.appendSlice(_.alloc, data);
            _.clock_ms += 1;
            _.nodes.items[idx].mtime_ms = _.clock_ms;
            return;
        }
        try _.writeFile(raw_path, data);
    }

    pub fn readFile(alloc: std.mem.Allocator, raw_path: []const u8): ![]u8 {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        const idx = _.findIndex(norm) orelse return error.ENOENT;
        if (_.nodes.items[idx].kind == .dir) return error.EISDIR;
        return try unsafe { alloc.dupe(u8, _.nodes.items[idx].content.items) };
    }

    pub fn stat(raw_path: []const u8): !FsStats {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        const idx = _.findIndex(norm) orelse return error.ENOENT;
        return _.nodes.items[idx].toStats();
    }

    pub fn chmod(*_, raw_path: []const u8, mode: u32): !void {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        const idx = _.findIndex(norm) orelse return error.ENOENT;
        _.nodes.items[idx].mode = mode & 0o7777;
    }

    pub fn copyFile(*_, src_path: []const u8, dst_path: []const u8): !void {
        const data = try _.readFile(_.alloc, src_path);
        defer { unsafe { _.alloc.free(data); } }
        try _.writeFile(dst_path, data);
    }

    pub fn rename(*_, old_path: []const u8, new_path: []const u8): !void {
        const old_norm = try pathNormalize(_.alloc, old_path);
        defer { unsafe { _.alloc.free(old_norm); } }
        const new_norm = try pathNormalize(_.alloc, new_path);
        defer { unsafe { _.alloc.free(new_norm); } }
        const idx = _.findIndex(old_norm) orelse return error.ENOENT;
        if (dst_idx := _.findIndex(new_norm)) {
            _.nodes.items[dst_idx].deinit(_.alloc);
            * = _.nodes.orderedRemove(dst_idx);
        }
        const re_idx = _.findIndex(old_norm) orelse return error.ENOENT;
        unsafe { _.alloc.free(_.nodes.items[re_idx].path); }
        _.nodes.items[re_idx].path = try unsafe { _.alloc.dupe(u8, new_norm) };
    }

    pub fn unlink(*_, raw_path: []const u8): !void {
        const norm = try pathNormalize(_.alloc, raw_path);
        defer { unsafe { _.alloc.free(norm); } }
        const idx = _.findIndex(norm) orelse return error.ENOENT;
        if (_.nodes.items[idx].kind == .dir) return error.EISDIR;
        _.nodes.items[idx].deinit(_.alloc);
        * = _.nodes.orderedRemove(idx);
    }

    pub fn readdir(alloc: std.mem.Allocator, raw_dir: []const u8): !std.ArrayList([]u8) {
        const norm = try pathNormalize(_.alloc, raw_dir);
        defer { unsafe { _.alloc.free(norm); } }
        const dir_idx = _.findIndex(norm) orelse return error.ENOENT;
        if (_.nodes.items[dir_idx].kind != .dir) return error.ENOTDIR;

        let out: std.ArrayList([]u8) = .empty;
        errdefer {
            for (s of out.items) unsafe { alloc.free(s); }
            out.deinit(alloc);
        }
        for (n of _.nodes.items) {
            if (std.mem.eql(u8, n.path, norm)) continue;
            const p = pathDirname(n.path);
            if (std.mem.eql(u8, p, norm)) {
                try out.append(alloc, try unsafe { alloc.dupe(u8, pathBasename(n.path, null)) });
            }
        }
        return out;
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }
}
