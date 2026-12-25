// cap_cp/src/fastfs.cp
// High-speed POSIX filesystem utilities for cap_cp:
// - Atomic symlink swap (`tmp_link` + `rename`, zero-downtime live pointer switch)
// - Clean package snapshot copy (automatically skips `.git`, `cap_modules`, `node_modules`, `.cap`, `temp`, `SESSION*.md`)
// - Directory traversal helpers (Strict-RAII, zero raw manual heap)

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, mkdir, readFileSync, writeFileSync, isDirectory } from "cap:fs";

pub err FastFsError {
    OutOfMemory,
    IoFailed,
    PathTooLong,
}

@c {
    fn symlink(target: [*c]const u8, linkpath: [*c]const u8): c_int;
    fn rename(oldpath: [*c]const u8, newpath: [*c]const u8): c_int;
    fn unlink(pathname: [*c]const u8): c_int;
    fn readlink(pathname: [*c]const u8, buf: [*c]u8, bufsiz: usize): isize;
}

/// Reads an entire file into a Strict-RAII `OwnedBytes` buffer.
pub fn readFileOwned(alloc: std.mem.Allocator, path: []const u8): OwnedBytes!FastFsError {
    if (!exists(path)) return FastFsError.IoFailed;
    const raw = readFileSync(path);
    let out = OwnedBytes.init(alloc);
    out.appendSlice(raw) catch return FastFsError.OutOfMemory;
    return out;
}

fn toCStr(alloc: std.mem.Allocator, s: []const u8): OwnedBytes!FastFsError {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(s) catch return FastFsError.OutOfMemory;
    out.appendByte(0) catch return FastFsError.OutOfMemory;
    return out;
}

pub fn joinPath2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): OwnedBytes!FastFsError {
    let out = OwnedBytes.init(alloc);
    if (a.len > 0) {
        out.appendSlice(a) catch return FastFsError.OutOfMemory;
        if (a[a.len - 1] != '/') {
            out.appendByte('/') catch return FastFsError.OutOfMemory;
        }
    }
    if (b.len > 0 && b[0] == '/') {
        out.appendSlice(b[1..]) catch return FastFsError.OutOfMemory;
    } else {
        out.appendSlice(b) catch return FastFsError.OutOfMemory;
    }
    return out;
}

pub fn joinPath3(alloc: std.mem.Allocator, a: []const u8, b: []const u8, c: []const u8): OwnedBytes!FastFsError {
    const ab = joinPath2(alloc, a, b)?;
    return joinPath2(alloc, ab.asSlice(), c);
}

/// Ensures directory and all parent directories exist.
pub fn ensureDir(alloc: std.mem.Allocator, path: []const u8): void!FastFsError {
    if (path.len == 0) return;
    let cur = OwnedBytes.init(alloc);
    let i: usize = 0;
    if (path[0] == '/') {
        cur.appendByte('/') catch return FastFsError.OutOfMemory;
        i = 1;
    }
    while (i < path.len) {
        let j = i;
        while (j < path.len && path[j] != '/') : (j += 1) {}
        if (j > i) {
            if (cur.asSlice().len > 0 && cur.asSlice()[cur.asSlice().len - 1] != '/') {
                cur.appendByte('/') catch return FastFsError.OutOfMemory;
            }
            cur.appendSlice(path[i..j]) catch return FastFsError.OutOfMemory;
            if (!exists(cur.asSlice())) {
                mkdir(cur.asSlice());
            }
        }
        i = j + 1;
    }
}

pub fn ensureParentDir(alloc: std.mem.Allocator, file_path: []const u8): void!FastFsError {
    let last_slash: usize? = null;
    let i: usize = 0;
    while (i < file_path.len) : (i += 1) {
        if (file_path[i] == '/') last_slash = i;
    }
    if (last_slash != null && last_slash.? > 0) {
        ensureDir(alloc, file_path[0..last_slash.?])?;
    }
}

/// Atomically creates or replaces a symlink `link_path -> target_path` using temp symlink + POSIX `rename`.
/// Guarantees zero-downtime live pointer switch for `~/.cap/local/current/<pkg>` and `cap_modules/<pkg>`.
pub fn atomicSymlinkSwap(alloc: std.mem.Allocator, target_path: []const u8, link_path: []const u8): void!FastFsError {
    ensureParentDir(alloc, link_path)?;

    let tmp_path = OwnedBytes.init(alloc);
    tmp_path.appendSlice(link_path) catch return FastFsError.OutOfMemory;
    tmp_path.appendSlice(".cap_tmp_link") catch return FastFsError.OutOfMemory;

    const c_target = toCStr(alloc, target_path)?;
    const c_tmp = toCStr(alloc, tmp_path.asSlice())?;
    const c_link = toCStr(alloc, link_path)?;

    unsafe {
        * = unlink(@ptrCast(c_tmp.asSlice().ptr));
        const rc_sym = symlink(@ptrCast(c_target.asSlice().ptr), @ptrCast(c_tmp.asSlice().ptr));
        if (rc_sym != 0) return FastFsError.IoFailed;
        const rc_ren = rename(@ptrCast(c_tmp.asSlice().ptr), @ptrCast(c_link.asSlice().ptr));
        if (rc_ren != 0) {
            * = unlink(@ptrCast(c_tmp.asSlice().ptr));
            return FastFsError.IoFailed;
        }
    }
}

/// Reads the target of a symlink (returns null if `link_path` is not a symlink).
pub fn readSymlinkTarget(alloc: std.mem.Allocator, link_path: []const u8): OwnedBytes?!FastFsError {
    const c_link = toCStr(alloc, link_path)?;
    let buf: [2048]u8 = [0; 2048];
    const n: isize = unsafe { readlink(@ptrCast(c_link.asSlice().ptr), &buf[0], buf.len) };
    if (n < 0) return null;
    let out = OwnedBytes.init(alloc);
    out.appendSlice(buf[0..@intCast(n)]) catch return FastFsError.OutOfMemory;
    return out;
}

/// Removes a file or symlink (no-op if absent).
pub fn removeFileOrLink(alloc: std.mem.Allocator, path: []const u8): void!FastFsError {
    const c_p = toCStr(alloc, path)?;
    unsafe {
        * = unlink(@ptrCast(c_p.asSlice().ptr));
    }
}

/// Returns true if a directory entry name should be excluded from clean local package snapshots.
pub fn isIgnoredPackageEntry(name: []const u8): bool {
    if (std.mem.eql(u8, name, ".git")) return true;
    if (std.mem.eql(u8, name, ".cap")) return true;
    if (std.mem.eql(u8, name, "cap_modules")) return true;
    if (std.mem.eql(u8, name, "node_modules")) return true;
    if (std.mem.eql(u8, name, "bin")) return true;
    if (std.mem.eql(u8, name, "temp")) return true;
    if (std.mem.eql(u8, name, "target")) return true;
    if (std.mem.eql(u8, name, "zig-out")) return true;
    if (std.mem.eql(u8, name, ".zig-cache")) return true;
    if (std.mem.eql(u8, name, "SESSION.md")) return true;
    if (std.mem.eql(u8, name, "SESSION_H.md")) return true;
    if (std.mem.eql(u8, name, ".env")) return true;
    if (std.mem.eql(u8, name, ".env.local")) return true;
    return false;
}

/// Lists all entry names inside `dir_path` (excluding `.` and `..`) via POSIX `opendir`/`readdir`.
pub fn listDirEntries(alloc: std.mem.Allocator, dir_path: []const u8): ManagedVec<OwnedBytes>!FastFsError {
    let out = ManagedVec<OwnedBytes>.init(alloc);
    const c_dir = toCStr(alloc, dir_path)?;
    const dp_opt = unsafe { std.c.opendir(@ptrCast(c_dir.asSlice().ptr)) };
    if (dp_opt == null) return out;
    const dp = dp_opt.?;
    defer {
        unsafe { * = std.c.closedir(dp); }
    }

    while (true) {
        const ent_opt = unsafe { std.c.readdir(dp) };
        if (ent_opt == null) break;
        const ent = ent_opt.?;
        const name_slice = std.mem.sliceTo(&ent.name, 0);
        if (std.mem.eql(u8, name_slice, ".") || std.mem.eql(u8, name_slice, "..")) continue;
        let nm = OwnedBytes.init(alloc);
        nm.appendSlice(name_slice) catch return FastFsError.OutOfMemory;
        out.push(move nm) catch return FastFsError.OutOfMemory;
    }
    return out;
}

/// Copies a clean package tree from `src_dir` to `dst_dir` (filtering ignored dev/VCS/cache files).
pub fn copyCleanPackageTree(alloc: std.mem.Allocator, src_dir: []const u8, dst_dir: []const u8): usize!FastFsError {
    ensureDir(alloc, dst_dir)?;
    let copied_files: usize = 0;

    let entries = listDirEntries(alloc, src_dir)?;
    defer {
        let k: usize = 0;
        while (k < entries.items.len) : (k += 1) {
            entries.items[k].~init();
        }
    }
    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        const name = entries.items[i].asSlice();
        if (isIgnoredPackageEntry(name)) continue;

        const src_child = joinPath2(alloc, src_dir, name)?;
        const dst_child = joinPath2(alloc, dst_dir, name)?;

        if (isDirectory(src_child.asSlice())) {
            copied_files += copyCleanPackageTree(alloc, src_child.asSlice(), dst_child.asSlice())?;
        } else {
            const data = readFileOwned(alloc, src_child.asSlice())?;
            writeFileSync(dst_child.asSlice(), data.asSlice());
            copied_files += 1;
        }
    }
    return copied_files;
}

/// Lists immediate subdirectory names of `dir_path`.
pub fn listSubdirs(alloc: std.mem.Allocator, dir_path: []const u8): ManagedVec<OwnedBytes>!FastFsError {
    let out = ManagedVec<OwnedBytes>.init(alloc);
    let entries = listDirEntries(alloc, dir_path)?;
    defer {
        let k: usize = 0;
        while (k < entries.items.len) : (k += 1) {
            entries.items[k].~init();
        }
    }
    let i: usize = 0;
    while (i < entries.items.len) : (i += 1) {
        const name = entries.items[i].asSlice();
        const child = joinPath2(alloc, dir_path, name)?;
        if (isDirectory(child.asSlice())) {
            let sub_nm = OwnedBytes.init(alloc);
            sub_nm.appendSlice(name) catch return FastFsError.OutOfMemory;
            out.push(move sub_nm) catch return FastFsError.OutOfMemory;
        }
    }
    return out;
}

/// Ensures a line (e.g. `.cap/`) is present in `<project_root>/.gitignore`.
pub fn ensureGitignoreLine(alloc: std.mem.Allocator, project_root: []const u8, line: []const u8): void!FastFsError {
    const gi_path = joinPath2(alloc, project_root, ".gitignore")?;
    let buf = OwnedBytes.init(alloc);
    if (exists(gi_path.asSlice())) {
        const existing_owned = readFileOwned(alloc, gi_path.asSlice())?;
        const existing = existing_owned.asSlice();
        let start: usize = 0;
        while (start <= existing.len) {
            let end = start;
            while (end < existing.len && existing[end] != '\n') : (end += 1) {}
            const cur_line = std.mem.trim(u8, existing[start..end], " \r\t");
            if (std.mem.eql(u8, cur_line, line)) return;
            if (end >= existing.len) break;
            start = end + 1;
        }
        buf.appendSlice(existing) catch return FastFsError.OutOfMemory;
        if (existing.len > 0 && existing[existing.len - 1] != '\n') {
            buf.appendByte('\n') catch return FastFsError.OutOfMemory;
        }
    }
    buf.appendSlice("# Auto-added by cap_cp (local private overrides & cache)\n") catch return FastFsError.OutOfMemory;
    buf.appendSlice(line) catch return FastFsError.OutOfMemory;
    buf.appendByte('\n') catch return FastFsError.OutOfMemory;
    writeFileSync(gi_path.asSlice(), buf.asSlice());
}

pub fn sanitizePkgName(alloc: std.mem.Allocator, pkg_name: []const u8): OwnedBytes!FastFsError {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < pkg_name.len) : (i += 1) {
        const c = pkg_name[i];
        if (c == '/') {
            out.appendSlice("__") catch return FastFsError.OutOfMemory;
        } else {
            out.appendByte(c) catch return FastFsError.OutOfMemory;
        }
    }
    return out;
}

fn envSlice(name_z: [*:0]const u8): ([]const u8)? {
    const ptr = unsafe { std.c.getenv(name_z) };
    if (ptr == null) return null;
    return std.mem.span(ptr.?);
}

/// Resolves user `~/.cap` home (`CAP_HOME` > `$HOME/.cap` > `/tmp/.cap`). Zero hardcoded dev paths.
pub fn resolveCapHome(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (v := envSlice("CAP_HOME")) {
        if (v.len > 0) {
            out.appendSlice(v) catch {};
            return out;
        }
    }
    if (h := envSlice("HOME")) {
        if (h.len > 0) {
            out.appendSlice(h) catch {};
            out.appendSlice("/.cap") catch {};
            return out;
        }
    }
    out.appendSlice("/tmp/.cap") catch {};
    return out;
}

/// Resolves `cpc` compiler executable (`$CAP_HOME/bin/cpc` if present, otherwise `cpc` on PATH).
pub fn resolveCpcBin(alloc: std.mem.Allocator): OwnedBytes {
    const home = resolveCapHome(alloc);
    const cand = joinPath2(alloc, home.asSlice(), "bin/cpc") catch {
        let fb = OwnedBytes.init(alloc);
        fb.appendSlice("cpc") catch {};
        return fb;
    };
    if (exists(cand.asSlice())) return cand;
    let out = OwnedBytes.init(alloc);
    out.appendSlice("cpc") catch {};
    return out;
}

/// Resolves CP root for stdlib/registry lookup (`CAP_ROOT` > local repo `.`/`..` > `$CAP_HOME`).
pub fn resolveCapRoot(alloc: std.mem.Allocator): OwnedBytes {
    if (v := envSlice("CAP_ROOT")) {
        if (v.len > 0) {
            let out = OwnedBytes.init(alloc);
            out.appendSlice(v) catch {};
            return out;
        }
    }
    if (exists("lib/fs.cp") || exists("packages/registry.json")) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice(".") catch {};
        return out;
    }
    if (exists("../lib/fs.cp") || exists("../packages/registry.json")) {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("..") catch {};
        return out;
    }
    return resolveCapHome(alloc);
}

/// Resolves optional developer local ecosystem packages dir (`CAP_ECOSYSTEM_DIR` env only; empty for end users).
pub fn resolveEcosystemDir(alloc: std.mem.Allocator): OwnedBytes {
    let out = OwnedBytes.init(alloc);
    if (v := envSlice("CAP_ECOSYSTEM_DIR")) {
        if (v.len > 0) {
            out.appendSlice(v) catch {};
        }
    }
    return out;
}
