import { fileExists, isDirectoryPath, joinPath, readdirR } from "./file_utils.cp";
import { ManagedVec } from "cap:col";
const std = @import("std");

pub const IMPLICIT_JAKEFILES: [6][]const u8 = [
    "jakefile",
    "Jakefile",
    "jakefile.js",
    "Jakefile.js",
    "jakefile.cjs",
    "Jakefile.cjs",
];

pub const IMPLICIT_JAKELIB_DIR: []const u8 = "jakelib";

pub struct Loader {
    pub cwd: []u8 = "",
    pub loaded_files: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator, cwd: []const u8): !Loader {
        return Loader{
            cwd: try unsafe { allocator.dupe(u8, if (cwd.len > 0) cwd else ".") },
            loaded_files: ManagedVec<[]u8>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.cwd.len > 0) unsafe { allocator.free(_.cwd); }
        for (f of _.loaded_files.items) unsafe { allocator.free(f); }
        _.loaded_files.deinit();
    }

    /// Search for an implicit Jakefile in `dir` (checking standard Jakefile names).
    pub fn findImplicitJakefile(allocator: std.mem.Allocator, dir: []const u8): !([]u8)? {
        for (candidate of IMPLICIT_JAKEFILES) {
            const full = try joinPath(allocator, dir, candidate);
            if (fileExists(full) && !isDirectoryPath(full)) {
                return full;
            }
            unsafe { allocator.free(full); }
        }
        return null;
    }

    /// Resolve an explicit jakefile path or fall back to implicit discovery in `_.cwd`.
    pub fn resolveJakefile(allocator: std.mem.Allocator, explicit_opt: ([]const u8)?): !([]u8)? {
        if (exp := explicit_opt) {
            if (exp.len > 0) {
                const candidate = try joinPath(allocator, _.cwd, exp);
                if (fileExists(candidate)) return candidate;
                unsafe { allocator.free(candidate); }
                return null;
            }
        }
        return try _.findImplicitJakefile(allocator, _.cwd);
    }

    /// Discover all `*.jake.js` / `*.jake.cp` task library files in `jakelib_dir`.
    pub fn findJakeLibFiles(allocator: std.mem.Allocator, jakelib_dir: []const u8): ![][]u8 {
        let out = ManagedVec<[]u8>.init(allocator);
        errdefer {
            for (p of out.items) unsafe { allocator.free(p); }
            out.deinit();
        }
        if (!fileExists(jakelib_dir) || !isDirectoryPath(jakelib_dir)) {
            return try out.toOwnedSlice();
        }
        const all = try readdirR(allocator, jakelib_dir);
        defer {
            for (p of all) unsafe { allocator.free(p); }
            unsafe { allocator.free(all); }
        }
        for (p of all) {
            if (std.mem.endsWith(u8, p, ".jake.js") ||
                std.mem.endsWith(u8, p, ".jake.cjs") ||
                std.mem.endsWith(u8, p, ".jake.cp") ||
                std.mem.endsWith(u8, p, ".jake"))
            {
                try out.push(try unsafe { allocator.dupe(u8, p) });
            }
        }
        return try out.toOwnedSlice();
    }

    pub fn recordLoaded(*_, allocator: std.mem.Allocator, path: []const u8): !void {
        if (_.loaded_files.buf.len == 0) _.loaded_files.alloc = allocator;
        try _.loaded_files.push(try unsafe { allocator.dupe(u8, path) });
    }
}
