// `Jail`: pseudo-sandboxed testing environment with an isolated temporary
// directory and isolated environment variable overlay.
// Mirrors `figment::Jail`.

const std = @import("std");
import { fsWriteFile, fsReadFileAlloc, fsMakeDirAll, fsExists, fsRemoveTree, fsCreateTempDir } from "./fs_util.cp";
import { FigmentDiagnostic } from "./error.cp";
import { dedotPath } from "./util.cp";
import {
    activateEnvOverlay,
    deactivateEnvOverlay,
    clearEnvOverlay,
    setEnvOverlay,
    removeEnvOverlay,
    Env,
} from "./providers/env.cp";

fn getCwdSlice(buf: *[4096]u8): []const u8 {
    const ptr = std.c.getcwd(buf, buf.len);
    if (ptr == null) return "/";
    const c_ptr: [*:0]const u8 = unsafe { @ptrCast(buf) };
    return std.mem.span(c_ptr);
}

fn changeCwd(path: []const u8): bool {
    if (path.len >= 4096) return false;
    let zbuf: [4096]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const c_ptr: [*:0]const u8 = unsafe { @ptrCast(&zbuf) };
    return std.c.chdir(c_ptr) == 0;
}

/// A sandboxed environment for testing Figment configurations.
///
/// Specifically, `Jail`:
/// - Creates a fresh temporary directory via `cap:fs` (`tempdir`) and switches CWD into it.
/// - Isolates environment variables via `Env`'s overlay (`setEnv`, `clearEnv`, `removeEnv`).
/// - Rejects paths escaping the jail directory (`safeJailedPath`).
/// - Restores the previous CWD, deactivates the env overlay, and removes the temp directory on `deinit()`.
pub struct Jail {
    alloc: std.mem.Allocator,
    canonical_dir: []u8 = "",
    saved_cwd: []u8 = "",
    env_keys: std.ArrayList([]u8) = .empty,
    env_vals: std.ArrayList([]u8) = .empty,
    active: bool = false,

    /// Initializes a new `Jail`, creating a temp directory, switching CWD into it,
    /// and activating the isolated environment overlay.
    static fn init(alloc: std.mem.Allocator): Jail! {
        let cwd_buf: [4096]u8 = undefined;
        const cwd_slice = getCwdSlice(*cwd_buf);
        const saved_cwd = unsafe { alloc.dupe(u8, cwd_slice) }?;
        errdefer { unsafe { alloc.free(saved_cwd); } }

        const dir_path = fsCreateTempDir(alloc)?;
        errdefer { unsafe { alloc.free(dir_path); } }

        // Switch CWD to the temp directory
        * = changeCwd(dir_path);

        activateEnvOverlay();

        return Jail{
            alloc: alloc,
            canonical_dir: dir_path,
            saved_cwd: saved_cwd,
            env_keys: .empty,
            env_vals: .empty,
            active: true,
        };
    }

    /// Returns the canonical path of the jail's temporary directory.
    fn directory(): []const u8 {
        return _.canonical_dir;
    }

    /// Validates that `input_path` stays inside the jail directory and returns a normalized path.
    fn safeJailedPath(input_path: []const u8): ([]u8)?! {
        const clean = dedotPath(_.alloc, input_path)?;
        if (clean.len > 0 && (clean[0] == '/' || clean[0] == '\\')) {
            if (std.mem.startsWith(u8, clean, _.canonical_dir)) {
                return clean;
            }
            unsafe { _.alloc.free(clean); }
            return null;
        }
        // Reject paths starting with `..` that escape the jail root
        if (std.mem.eql(u8, clean, "..") || std.mem.startsWith(u8, clean, "../")) {
            unsafe { _.alloc.free(clean); }
            return null;
        }
        return clean;
    }

    /// Creates a UTF-8 text file with `contents` inside the jail directory.
    fn createFile(rel_path: []const u8, contents: []const u8): bool! {
        const safe_opt = _.safeJailedPath(rel_path)?;
        const safe_path = safe_opt orelse return false;
        defer { unsafe { _.alloc.free(safe_path); } }

        // Ensure parent directory exists if nested
        if (slash := std.mem.lastIndexOfScalar(u8, safe_path, '/')) {
            if (slash > 0) {
                const parent = safe_path[0..slash];
                fsMakeDirAll(parent);
            }
        }
        return fsWriteFile(safe_path, contents);
    }

    /// Creates a binary file with `bytes` inside the jail directory.
    fn createBinary(rel_path: []const u8, bytes: []const u8): bool! {
        return _.createFile(rel_path, bytes);
    }

    /// Creates a subdirectory inside the jail and returns its normalized path.
    fn createDir(rel_path: []const u8): ([]u8)?! {
        const safe_opt = _.safeJailedPath(rel_path)?;
        const safe_path = safe_opt orelse return null;
        fsMakeDirAll(safe_path);
        return safe_path;
    }

    /// Changes the current working directory to `rel_path` (must remain inside jail).
    fn changeDir(rel_path: []const u8): bool! {
        const safe_opt = _.safeJailedPath(rel_path)?;
        const safe_path = safe_opt orelse return false;
        defer { unsafe { _.alloc.free(safe_path); } }
        if (!changeCwd(safe_path)) return false;
        return true;
    }

    /// Reads a file inside the jail (caller owns returned slice).
    fn readFile(rel_path: []const u8): ([]u8)?! {
        const safe_opt = _.safeJailedPath(rel_path)?;
        const safe_path = safe_opt orelse return null;
        defer { unsafe { _.alloc.free(safe_path); } }
        return fsReadFileAlloc(_.alloc, safe_path);
    }

    /// Returns `true` if a file exists inside the jail.
    fn fileExists(rel_path: []const u8): bool! {
        const safe_opt = _.safeJailedPath(rel_path)?;
        const safe_path = safe_opt orelse return false;
        defer { unsafe { _.alloc.free(safe_path); } }
        return fsExists(safe_path);
    }

    /// Clears all environment variables in the jail's isolated environment overlay.
    fn clearEnv(*_) {
        clearEnvOverlay();
    }

    /// Sets an environment variable `k = v` in the jail's isolated environment overlay.
    fn setEnv(*_, k: []const u8, v: []const u8): ! {
        const k_dup = unsafe { _.alloc.dupe(u8, k) }?;
        errdefer { unsafe { _.alloc.free(k_dup); } }
        const v_dup = unsafe { _.alloc.dupe(u8, v) }?;
        errdefer { unsafe { _.alloc.free(v_dup); } }
        _.env_keys.append(_.alloc, k_dup)?;
        _.env_vals.append(_.alloc, v_dup)?;
        setEnvOverlay(k_dup, v_dup);
    }

    /// Sets an integer environment variable `k = n` in the jail's isolated environment overlay.
    fn setEnvInt(*_, k: []const u8, n: i64): ! {
        const k_dup = unsafe { _.alloc.dupe(u8, k) }?;
        errdefer { unsafe { _.alloc.free(k_dup); } }
        const v_dup = std.fmt.allocPrint(_.alloc, "{d}", .{ n })?;
        errdefer { unsafe { _.alloc.free(v_dup); } }
        _.env_keys.append(_.alloc, k_dup)?;
        _.env_vals.append(_.alloc, v_dup)?;
        setEnvOverlay(k_dup, v_dup);
    }

    /// Removes an environment variable from the jail's isolated environment overlay.
    fn removeEnv(*_, k: []const u8) {
        removeEnvOverlay(k);
    }

    /// Case-insensitively retrieves an environment variable from the jail overlay.
    fn getEnv(k: []const u8): ([]u8)?! {
        return Env.getVar(_.alloc, k);
    }

    /// Cleans up the jail: deactivates env overlay, restores CWD, deletes temp dir, frees memory.
    fn deinit(*_) {
        if (!_.active) return;
        _.active = false;

        deactivateEnvOverlay();

        if (_.saved_cwd.len > 0) {
            * = changeCwd(_.saved_cwd);
            unsafe { _.alloc.free(_.saved_cwd); }
            _.saved_cwd = "";
        }

        for (k of _.env_keys.items) unsafe { _.alloc.free(k); }
        _.env_keys.deinit(_.alloc);
        for (v of _.env_vals.items) unsafe { _.alloc.free(v); }
        _.env_vals.deinit(_.alloc);

        if (_.canonical_dir.len > 0) {
            fsRemoveTree(_.alloc, _.canonical_dir);
            unsafe { _.alloc.free(_.canonical_dir); }
            _.canonical_dir = "";
        }
    }
}
