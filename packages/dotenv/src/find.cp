// packages/dotenv/src/find.cp — Upward directory search for .env files (mirrors dotenv::find)

const std = @import("std");
import { exists, isDirectory, readFileSync } from "cap:fs";
import { DotenvError } from "./errors.cp";
import { Iter } from "./iter.cp";

pub struct FindPathResult {
    pub path: string = "";
    pub err: DotenvError = DotenvError {};
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub fn isOk(): bool { return _.err.isOk(); }
    pub fn deinit(*_) {
        if (_.path.len > 0) { unsafe { _.alloc.free(_.path); } _.path = ""; }
        _.err.deinit();
    }
}

pub struct FinderResult {
    pub path: string = "";
    pub iter: Iter = Iter {};
    pub err: DotenvError = DotenvError {};
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub fn isOk(): bool { return _.err.isOk(); }
    pub fn deinit(*_) {
        _.iter.deinit();
        if (_.path.len > 0) { unsafe { _.alloc.free(_.path); } _.path = ""; }
        _.err.deinit();
    }
}

fn joinDirFile(alloc: std.mem.Allocator, dir: string, filename: string): string {
    if (dir.len == 0) return unsafe { alloc.dupe(u8, filename) } catch "";
    if (dir[dir.len - 1] == '/') return std.fmt.allocPrint(alloc, "{s}{s}", .{ dir, filename }) catch "";
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir, filename }) catch "";
}

fn parentDir(dir: string): ([]const u8)? {
    if (dir.len == 0) return null;
    let end = dir.len;
    while (end > 1 and dir[end - 1] == '/') end -= 1;
    if (end == 1 and dir[0] == '/') return null;
    let idx = end;
    while (idx > 0) {
        idx -= 1;
        if (dir[idx] == '/') return if (idx == 0) "/" else dir[0..idx];
    }
    return null;
}

/// Searches for `filename` in `directory` and parent directories until found or root is reached.
pub fn find(alloc: std.mem.Allocator, directory: string, filename: string): FindPathResult {
    let cur = directory;
    while (true) {
        const candidate = joinDirFile(alloc, cur, filename);
        if (candidate.len > 0 and exists(candidate) and !isDirectory(candidate)) {
            return FindPathResult { path: candidate, alloc: alloc };
        }
        if (candidate.len > 0) unsafe { alloc.free(candidate); }
        if (parent := parentDir(cur)) {
            cur = parent;
        } else {
            return FindPathResult { err: DotenvError.ioNotFound("path not found"), alloc: alloc };
        }
    }
}

/// Builder that searches upward from a starting directory for a `.env` file.
pub struct Finder {
    pub file_name: string = ".env";

    pub static fn new(): Finder { return Finder { file_name: ".env" }; }

    pub fn filename(*_, name: string): Finder {
        _.file_name = name;
        return _.*;
    }

    pub fn findIn(alloc: std.mem.Allocator, start_dir: string): FinderResult {
        let found = find(alloc, start_dir, _.file_name);
        if (!found.isOk()) {
            const e = found.err;
            found.err = DotenvError.ok();
            found.deinit();
            return FinderResult { err: e, alloc: alloc };
        }
        const content = readFileSync(found.path);
        const dup_content = unsafe { alloc.dupe(u8, content) } catch "";
        const found_path = found.path;
        found.path = "";
        found.deinit();
        return FinderResult { path: found_path, iter: Iter.fromOwned(alloc, dup_content), alloc: alloc };
    }
}
