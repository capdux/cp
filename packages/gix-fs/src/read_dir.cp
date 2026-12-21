// packages/gix-fs/src/read_dir.cp — Precompose-aware readDir and Git-sorted WalkDir (mirrors read_dir/walkdir/precompose)

const std = @import("std");
import { CpVec } from "cap:col";
import { lstat } from "cap:sys";
import { precompose, precomposePath } from "gix-utils";
import { FsErrorKind, joinPath } from "./permissions.cp";

/// Filesystem entry type.
pub enum EntryKind {
    File,
    Directory,
    Symlink,
    Other,
}

fn mapDirentType(d_type: u8, full_path: string): EntryKind {
    if (d_type == 8) return EntryKind.File;
    if (d_type == 4) return EntryKind.Directory;
    if (d_type == 10) return EntryKind.Symlink;
    if (st := lstat(full_path) catch null) {
        const m = st.mode & 0o170000;
        if (m == 0o100000) return EntryKind.File;
        if (m == 0o040000) return EntryKind.Directory;
        if (m == 0o120000) return EntryKind.Symlink;
    }
    return EntryKind.Other;
}

/// Directory entry with optional Unicode precomposition (`gix_fs::precompose::DirEntry`).
pub struct DirEntry {
    pub full_path: string = "";
    pub name: string = "";
    pub kind: EntryKind = EntryKind.File;
    pub depth: usize = 0;
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub fn isDir(): bool { return _.kind == EntryKind.Directory; }
    pub fn isFile(): bool { return _.kind == EntryKind.File; }
    pub fn isSymlink(): bool { return _.kind == EntryKind.Symlink; }

    pub fn deinit(*_) {
        if (_.full_path.len > 0) { unsafe { _.alloc.free(_.full_path); } _.full_path = ""; }
        if (_.name.len > 0) { unsafe { _.alloc.free(_.name); } _.name = ""; }
    }
}

/// Result of `readDir` or `WalkDir.collect()`.
pub struct DirEntries {
    pub entries: CpVec<DirEntry> = CpVec<DirEntry>.new();
    pub err: FsErrorKind = FsErrorKind.None;

    pub fn isOk(): bool { return _.err == FsErrorKind.None; }
    pub fn len(): usize { return _.entries.len; }

    pub fn deinit(*_) {
        for (i of 0.._.entries.len) {
            if (e := _.entries.getMut(i)) e.deinit();
        }
        _.entries.deinit();
    }
}

/// Git's directory-aware name comparison: `"common." < "common/" < "common0"`.
pub fn gitCompareDirEntry(a_name: string, a_is_dir: bool, b_name: string, b_is_dir: bool): i32 {
    const common = if (a_name.len < b_name.len) a_name.len else b_name.len;
    for (i of 0..common) {
        if (a_name[i] < b_name[i]) return -1;
        if (a_name[i] > b_name[i]) return 1;
    }
    const a_next: i32 = if (common < a_name.len) @as(i32, a_name[common]) else if (a_is_dir) @as(i32, '/') else -1;
    const b_next: i32 = if (common < b_name.len) @as(i32, b_name[common]) else if (b_is_dir) @as(i32, '/') else -1;
    if (a_next < b_next) return -1;
    if (a_next > b_next) return 1;
    return 0;
}

fn sortEntriesGitOrder(entries: *CpVec<DirEntry>) {
    // Insertion sort (stable, fast for typical directory sizes)
    if (entries.len <= 1) return;
    for (i of 1..entries.len) {
        let j = i;
        while (j > 0) {
            const a = entries.get(j - 1).?;
            const b = entries.get(j).?;
            if (gitCompareDirEntry(a.name, a.isDir(), b.name, b.isDir()) > 0) {
                entries.set(j - 1, b);
                entries.set(j, a);
                j -= 1;
            } else {
                break;
            }
        }
    }
}

/// List direct children of `dir_path`, optionally precomposing Unicode names (`gix_fs::read_dir`).
pub fn readDir(alloc: std.mem.Allocator, dir_path: string, precompose_unicode: bool): DirEntries {
    const zdir = alloc.dupeSentinel(u8, dir_path, 0) catch {
        return DirEntries { err: FsErrorKind.Other };
    };
    const dir = std.c.opendir(zdir.ptr);
    unsafe { alloc.free(zdir); }
    if (dir == null) {
        return DirEntries { err: FsErrorKind.NotFound };
    }
    defer * = std.c.closedir(dir.?);

    let out: CpVec<DirEntry> = CpVec<DirEntry>.new();
    while (entry := std.c.readdir(dir.?)) {
        let name_len: usize = 0;
        while (name_len < 256 && entry.name[name_len] != 0) {
            name_len += 1;
        }
        if (name_len == 0) continue;
        const entry_name = entry.name[0..name_len];
        if (std.mem.eql(u8, entry_name, ".") || std.mem.eql(u8, entry_name, "..")) continue;

        let final_name: string = "";
        if (precompose_unicode) {
            let pc = precompose(alloc, entry_name);
            defer pc.deinit();
            final_name = unsafe { alloc.dupe(u8, pc.text) } catch "";
        } else {
            final_name = unsafe { alloc.dupe(u8, entry_name) } catch "";
        }

        const raw_full = joinPath(alloc, dir_path, entry_name);
        let final_full: string = raw_full;
        if (precompose_unicode) {
            let pcp = precomposePath(alloc, raw_full);
            defer pcp.deinit();
            if (pcp.owned) {
                final_full = unsafe { alloc.dupe(u8, pcp.text) } catch raw_full;
                if (final_full.ptr != raw_full.ptr) unsafe { alloc.free(raw_full); }
            }
        }

        out.push(DirEntry {
            full_path: final_full,
            name: final_name,
            kind: mapDirentType(entry.type, raw_full),
            depth: 1,
            alloc: alloc,
        });
    }
    return DirEntries { entries: out, err: FsErrorKind.None };
}

/// Recursive directory walker with optional Unicode precomposition and Git-aware sorting (`gix_fs::WalkDir`).
pub struct WalkDir {
    alloc: std.mem.Allocator = std.heap.page_allocator;
    pub root: string = "";
    pub min_depth: usize = 0;
    pub max_depth: usize = 1024;
    pub precompose_unicode: bool = false;
    pub git_sorted: bool = false;

    pub static fn new(alloc: std.mem.Allocator, root: string, precompose_unicode: bool): WalkDir {
        return WalkDir {
            alloc: alloc,
            root: root,
            min_depth: 0,
            max_depth: 1024,
            precompose_unicode: precompose_unicode,
            git_sorted: false,
        };
    }

    pub static fn sortedNew(alloc: std.mem.Allocator, root: string, max_depth: usize, precompose_unicode: bool): WalkDir {
        return WalkDir {
            alloc: alloc,
            root: root,
            min_depth: 0,
            max_depth: max_depth,
            precompose_unicode: precompose_unicode,
            git_sorted: true,
        };
    }

    pub fn minDepth(*_, min: usize) { _.min_depth = min; }
    pub fn maxDepth(*_, max: usize) { _.max_depth = max; }

    fn walkRec(dir_path: string, depth: usize, out: *CpVec<DirEntry>): FsErrorKind {
        if (depth >= _.max_depth) return FsErrorKind.None;
        let children = readDir(_.alloc, dir_path, _.precompose_unicode);
        if (!children.isOk()) {
            const e = children.err;
            children.deinit();
            return e;
        }
        if (_.git_sorted) {
            sortEntriesGitOrder(&children.entries);
        }
        for (i of 0..children.entries.len) {
            let item = children.entries.get(i).?;
            item.depth = depth + 1;
            const is_dir = item.isDir();
            const child_path = unsafe { _.alloc.dupe(u8, item.full_path) } catch "";
            defer if (child_path.len > 0) unsafe { _.alloc.free(child_path); }

            if (item.depth >= _.min_depth) {
                out.push(item);
            } else {
                item.deinit();
            }
            if (is_dir and child_path.len > 0) {
                const sub_err = _.walkRec(child_path, depth + 1, out);
                if (sub_err != FsErrorKind.None) {
                    // free remaining unmoved entries
                    for (k of (i + 1)..children.entries.len) {
                        if (rem := children.entries.getMut(k)) rem.deinit();
                    }
                    children.entries.deinit();
                    return sub_err;
                }
            }
        }
        children.entries.deinit();
        return FsErrorKind.None;
    }

    /// Collect all matching entries in traversal order.
    pub fn collect(): DirEntries {
        let out: CpVec<DirEntry> = CpVec<DirEntry>.new();
        if (_.min_depth == 0) {
            const root_dup = unsafe { _.alloc.dupe(u8, _.root) } catch "";
            const name_dup = unsafe { _.alloc.dupe(u8, _.root) } catch "";
            out.push(DirEntry {
                full_path: root_dup,
                name: name_dup,
                kind: EntryKind.Directory,
                depth: 0,
                alloc: _.alloc,
            });
        }
        const err = _.walkRec(_.root, 0, &out);
        return DirEntries { entries: out, err: err };
    }
}
