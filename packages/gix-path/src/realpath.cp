// packages/gix-path/src/realpath.cp — Symlink-resolving realpath without requiring leaf existence (mirrors gix_path::realpath)

const std = @import("std");
import { CpVec } from "cap:col";
import { isSymlink, readLink } from "gix-fs";
import { CowPath, PathErrorKind } from "./convert.cp";
import { isAbsolute, isNativeSeparator } from "./util.cp";

/// Default maximum number of symlinks followed when resolving a path (`gix_path::realpath::MAX_SYMLINKS`).
pub const MAX_SYMLINKS: u8 = 32;

/// Maximum number of component symlink checks before aborting (`MAX_SYMLINK_CHECKS`).
pub const MAX_SYMLINK_CHECKS: usize = 2048;

fn splitIntoOwnedQueue(alloc: std.mem.Allocator, path: []const u8, out: *CpVec<string>) {
    let start: usize = 0;
    for (i of 0..path.len + 1) {
        if (i == path.len or isNativeSeparator(path[i])) {
            const comp = path[start..i];
            start = i + 1;
            if (comp.len == 0) continue;
            const dup = unsafe { alloc.dupe(u8, comp) } catch return;
            out.push(dup);
        }
    }
}

fn renderStack(alloc: std.mem.Allocator, has_root: bool, parts: []const string): string {
    let buf: CpVec<u8> = CpVec<u8>.new();
    defer buf.deinit();
    if (has_root) buf.push('/');
    for (i of 0..parts.len) {
        if (i > 0) buf.push('/');
        const p = parts[i];
        for (j of 0..p.len) buf.push(p[j]);
    }
    return unsafe { alloc.dupe(u8, buf.asSlice()) } catch "";
}

fn freeStringVec(alloc: std.mem.Allocator, v: *CpVec<string>) {
    for (i of 0..v.len) {
        if (s := v.get(i)) unsafe { alloc.free(s); }
    }
    v.deinit();
}

/// Resolve symlinks in each component of `path` using `cwd` as base for relative paths,
/// allowing non-existent trailing components and bounding symlink expansion by `max_symlinks`.
/// Mirrors `gix_path::realpath_opts`.
pub fn realpathOpts(alloc: std.mem.Allocator, path: []const u8, cwd: []const u8, max_symlinks: u8): CowPath {
    if (path.len == 0) {
        return CowPath.fail(PathErrorKind.EmptyPath);
    }

    let real_parts: CpVec<string> = CpVec<string>.new();
    defer freeStringVec(alloc, &real_parts);
    let has_root = false;

    if (!isAbsolute(path)) {
        if (isAbsolute(cwd)) has_root = true;
        splitIntoOwnedQueue(alloc, cwd, &real_parts);
    } else {
        has_root = true;
    }

    // Queue of remaining components (stored in reverse so pop() yields next component)
    let pending: CpVec<string> = CpVec<string>.new();
    defer freeStringVec(alloc, &pending);

    let initial: CpVec<string> = CpVec<string>.new();
    splitIntoOwnedQueue(alloc, path, &initial);
    let idx = initial.len;
    while (idx > 0) {
        idx -= 1;
        pending.push(initial.get(idx).?);
    }
    initial.deinit();

    let num_symlinks: usize = 0;
    let symlink_checks: usize = 0;

    while (comp := pending.pop()) {
        if (std.mem.eql(u8, comp, ".")) {
            unsafe { alloc.free(comp); }
            continue;
        }
        if (std.mem.eql(u8, comp, "..")) {
            unsafe { alloc.free(comp); }
            if (real_parts.len == 0) {
                return CowPath.fail(PathErrorKind.Validation);
            }
            if (popped := real_parts.pop()) {
                unsafe { alloc.free(popped); }
            }
            continue;
        }

        real_parts.push(comp);
        symlink_checks += 1;
        if (symlink_checks > MAX_SYMLINK_CHECKS) {
            return CowPath.fail(PathErrorKind.TooManyComponents);
        }

        const candidate = renderStack(alloc, has_root, real_parts.asSlice());
        defer if (candidate.len > 0) unsafe { alloc.free(candidate); }

        if (candidate.len > 0 and isSymlink(alloc, candidate)) {
            num_symlinks += 1;
            if (num_symlinks > max_symlinks) {
                return CowPath.fail(PathErrorKind.SymlinkLimitExceeded);
            }
            const target = readLink(alloc, candidate) orelse {
                return CowPath.fail(PathErrorKind.Io);
            };
            defer { unsafe { alloc.free(target); } }

            if (isAbsolute(target)) {
                // Reset real_parts to root
                while (p := real_parts.pop()) unsafe { alloc.free(p); }
                has_root = true;
            } else {
                // Pop the symlink component itself
                if (p := real_parts.pop()) unsafe { alloc.free(p); }
            }

            // Prepend target components in front of remaining pending components
            let tparts: CpVec<string> = CpVec<string>.new();
            splitIntoOwnedQueue(alloc, target, &tparts);
            let ti = tparts.len;
            while (ti > 0) {
                ti -= 1;
                pending.push(tparts.get(ti).?);
            }
            tparts.deinit();
        }
    }

    const out = renderStack(alloc, has_root, real_parts.asSlice());
    return CowPath.fromOwned(alloc, out);
}

/// Resolve symlinks in `path` using the process current working directory and `MAX_SYMLINKS`.
pub fn realpath(alloc: std.mem.Allocator, path: []const u8): CowPath {
    if (isAbsolute(path)) {
        return realpathOpts(alloc, path, "/", MAX_SYMLINKS);
    }
    let buf: [4096]u8 = undefined;
    if (std.c.getcwd(&buf, buf.len) == null) return CowPath.fail(PathErrorKind.Io);
    const cwd = unsafe { alloc.dupe(u8, std.mem.sliceTo(&buf, 0)) } catch return CowPath.fail(PathErrorKind.Io);
    defer { unsafe { alloc.free(cwd); } }
    return realpathOpts(alloc, path, cwd, MAX_SYMLINKS);
}
