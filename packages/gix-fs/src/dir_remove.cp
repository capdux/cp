// packages/gix-fs/src/dir_remove.cp — Upward and depth-first empty directory removal (mirrors gix_fs::dir::remove)

const std = @import("std");
import { exists } from "cap:fs";
import { CpVec } from "cap:col";
import { FsErrorKind, mapErrno, parentPath, joinPath } from "./permissions.cp";

fn posixRmdir(alloc: std.mem.Allocator, dir: string): FsErrorKind {
    const zdir = alloc.dupeSentinel(u8, dir, 0) catch return FsErrorKind.Other;
    defer { unsafe { alloc.free(zdir); } }
    const rc = std.posix.system.rmdir(zdir.ptr);
    if (rc != 0) return mapErrno(std.posix.errno(rc));
    return FsErrorKind.None;
}

fn pathStartsWith(target: string, boundary: string): bool {
    if (boundary.len == 0) return true;
    if (target.len < boundary.len) return false;
    if (!std.mem.eql(u8, target[0..boundary.len], boundary)) return false;
    if (target.len == boundary.len) return true;
    if (boundary[boundary.len - 1] == '/') return true;
    return target[boundary.len] == '/';
}

/// Step yielded by `DirRemoveIter`.
pub struct DirRemoveStep {
    pub dir: string = "";
    pub err: FsErrorKind = FsErrorKind.None;

    pub fn isOk(): bool { return _.err == FsErrorKind.None; }
}

/// Iterator that deletes empty directories upward from `target` stopping before `boundary`.
pub struct DirRemoveIter {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    cursor: ([]const u8)? = null;
    boundary: string = "";
    pub init_err: FsErrorKind = FsErrorKind.None;

    pub static fn new(alloc: std.mem.Allocator, target: string, boundary: string): DirRemoveIter {
        if (!pathStartsWith(target, boundary)) {
            return DirRemoveIter {
                alloc: alloc,
                cursor: null,
                boundary: boundary,
                init_err: FsErrorKind.InvalidInput,
            };
        }
        let cur: ([]const u8)? = null;
        if (!std.mem.eql(u8, target, boundary) and exists(target)) {
            cur = target;
        }
        return DirRemoveIter {
            alloc: alloc,
            cursor: cur,
            boundary: boundary,
            init_err: FsErrorKind.None,
        };
    }

    pub fn next(*_): DirRemoveStep? {
        const dir = _.cursor orelse return null;
        _.cursor = null;

        const rc = posixRmdir(_.alloc, dir);
        if (rc != FsErrorKind.None and rc != FsErrorKind.NotFound) {
            return DirRemoveStep { dir: dir, err: rc };
        }
        if (parent := parentPath(dir)) {
            if (!std.mem.eql(u8, parent, _.boundary)) {
                _.cursor = parent;
            }
        }
        return DirRemoveStep { dir: dir, err: FsErrorKind.None };
    }
}

/// Delete all empty directories from `delete_dir` upward until (excluding) `boundary_dir`.
pub fn emptyUpwardUntilBoundary(alloc: std.mem.Allocator, delete_dir: string, boundary_dir: string): FsErrorKind {
    let it = DirRemoveIter.new(alloc, delete_dir, boundary_dir);
    if (it.init_err != FsErrorKind.None) return it.init_err;
    while (step := it.next()) {
        if (!step.isOk()) return step.err;
    }
    return FsErrorKind.None;
}

/// Delete all empty directories reachable from `delete_dir` from leaves upward,
/// aborting if any encountered directory contains a non-directory entry.
pub fn emptyDepthFirst(alloc: std.mem.Allocator, delete_dir: string): FsErrorKind {
    const fast = posixRmdir(alloc, delete_dir);
    if (fast == FsErrorKind.None) return FsErrorKind.None;

    let stack: CpVec<string> = CpVec<string>.new();
    defer {
        for (i of 0..stack.len) {
            if (p := stack.get(i)) unsafe { alloc.free(p); }
        }
        stack.deinit();
    }
    const root_dup = unsafe { alloc.dupe(u8, delete_dir) } catch return FsErrorKind.Other;
    stack.push(root_dup);

    while (dir_to_del := stack.pop()) {
        const zdir = alloc.dupeSentinel(u8, dir_to_del, 0) catch {
            unsafe { alloc.free(dir_to_del); }
            return FsErrorKind.Other;
        };
        const dir_handle = std.c.opendir(zdir.ptr);
        unsafe { alloc.free(zdir); }
        if (dir_handle == null) {
            unsafe { alloc.free(dir_to_del); }
            return FsErrorKind.Other;
        }
        let children: CpVec<string> = CpVec<string>.new();
        let found_file = false;

        while (entry := std.c.readdir(dir_handle.?)) {
            let name_len: usize = 0;
            while (name_len < 256 && entry.name[name_len] != 0) {
                name_len += 1;
            }
            if (name_len == 0) continue;
            const name = entry.name[0..name_len];
            if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
            if (entry.type == 4) {
                const child_path = joinPath(alloc, dir_to_del, name);
                children.push(child_path);
            } else {
                found_file = true;
                break;
            }
        }
        * = std.c.closedir(dir_handle.?);

        if (found_file) {
            for (i of 0..children.len) {
                if (c := children.get(i)) unsafe { alloc.free(c); }
            }
            children.deinit();
            unsafe { alloc.free(dir_to_del); }
            return FsErrorKind.DirectoryNotEmpty;
        }

        if (children.len == 0) {
            children.deinit();
            const r = posixRmdir(alloc, dir_to_del);
            unsafe { alloc.free(dir_to_del); }
            if (r != FsErrorKind.None) return r;
        } else {
            stack.push(dir_to_del);
            for (i of 0..children.len) {
                if (c := children.get(i)) stack.push(c);
            }
            children.deinit();
        }
    }
    return FsErrorKind.None;
}
