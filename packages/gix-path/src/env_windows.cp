// packages/gix-path/src/env_windows.cp — Windows / MSYS2 / Scoop Git layout discovery helpers (mirrors gix_path::env::windows/*)

const std = @import("std");
import { exists, isDirectory } from "cap:fs";
import { CpVec } from "cap:col";
import { fileName, parentDir, isWindowsAbsolute, eqlIgnoreAsciiCase } from "./util.cp";
import { toUnixSeparators } from "./convert.cp";

/// MSYS2 environment prefixes recognized when locating Git for Windows auxiliary executables.
pub const MSYS_USR_VARIANTS: [6]string = [
    "clangarm64",
    "ucrt64",
    "mingw64",
    "mingw32",
    "clang64",
    "clang32",
];

/// Binary search fragments relative to a Git for Windows root, preferring shims (`bin`) before `usr/bin`.
pub const BIN_DIR_FRAGMENTS: [2]string = [
    "bin",
    "usr/bin",
];

/// Discovered Windows executable associated with Git (`gix_path::env::windows::auxiliary::WindowsExecutable`).
pub struct WindowsExecutable {
    pub program: string = "";
    pub is_shim: bool = false;
    alloc: std.mem.Allocator = std.heap.page_allocator;
    owned: bool = false;

    pub fn deinit(*_) {
        if (_.owned and _.program.len > 0) {
            unsafe { _.alloc.free(_.program); }
            _.program = "";
            _.owned = false;
        }
    }
}

/// Return `true` if `name` matches one of the recognized MSYS2 environment prefixes.
pub fn isMsysUsrVariant(name: []const u8): bool {
    for (i of 0..MSYS_USR_VARIANTS.len) {
        if (eqlIgnoreAsciiCase(name, MSYS_USR_VARIANTS[i])) return true;
    }
    return false;
}

/// Derive a Git for Windows installation root from a `git --exec-path` directory
/// of the form `<git-root>/<msys-variant>/libexec/git-core`.
pub fn gitForWindowsRootFromCoreDir(core_dir: []const u8): ([]const u8)? {
    if (!isWindowsAbsolute(core_dir)) return null;
    const gc = fileName(core_dir) orelse return null;
    if (!eqlIgnoreAsciiCase(gc, "git-core")) return null;
    const libexec_dir = parentDir(core_dir) orelse return null;
    const le = fileName(libexec_dir) orelse return null;
    if (!eqlIgnoreAsciiCase(le, "libexec")) return null;
    const prefix = parentDir(libexec_dir) orelse return null;
    const variant = fileName(prefix) orelse return null;
    if (!isMsysUsrVariant(variant)) return null;
    return parentDir(prefix);
}

/// Resolve a plain Scoop `.shim` file (`path = "<abs>/git.exe"`) without launching Git.
/// Rejects shims containing `args = ...`, extra lines, embedded quotes, or non-`git.exe` targets.
/// Mirrors `gix_path::env::windows::scoop::target_from_shim`.
pub fn targetFromScoopShim(source: []const u8): ([]const u8)? {
    let s = source;
    // Strip optional UTF-8 BOM (EF BB BF)
    if (s.len >= 3 and s[0] == 0xEF and s[1] == 0xBB and s[2] == 0xBF) {
        s = s[3..];
    }

    let first_line: ([]const u8)? = null;
    let start: usize = 0;
    for (i of 0..s.len + 1) {
        if (i == s.len or s[i] == '\n') {
            let line = s[start..i];
            start = i + 1;
            line = std.mem.trim(u8, line, " \t\r");
            if (line.len == 0) continue;
            if (first_line != null) {
                // Extra lines (e.g. `args = ...`) disqualify plain forwarding shims
                return null;
            }
            first_line = line;
        }
    }

    const line = first_line orelse return null;
    const prefix = "path = \"";
    if (!std.mem.startsWith(u8, line, prefix)) return null;
    if (line.len <= prefix.len or line[line.len - 1] != '"') return null;

    const value = line[prefix.len .. line.len - 1];
    for (i of 0..value.len) {
        if (value[i] == '"') return null;
    }
    if (!isWindowsAbsolute(value)) return null;
    const fname = fileName(value) orelse return null;
    if (!eqlIgnoreAsciiCase(fname, "git.exe")) return null;
    return value;
}

/// Validate an MSYS2 pacman `desc` file confirms `%NAME%\ngit`.
pub fn validateMsysPacmanDesc(desc_content: []const u8): bool {
    let expect_name = false;
    let start: usize = 0;
    for (i of 0..desc_content.len + 1) {
        if (i == desc_content.len or desc_content[i] == '\n') {
            let line = desc_content[start..i];
            start = i + 1;
            if (line.len > 0 and line[line.len - 1] == '\r') line = line[0 .. line.len - 1];
            if (expect_name) {
                return std.mem.eql(u8, line, "git");
            }
            if (std.mem.eql(u8, line, "%NAME%")) {
                expect_name = true;
            }
        }
    }
    return false;
}

/// Validate an MSYS2 pacman `files` manifest lists both `usr/bin/git.exe` and `usr/lib/git-core/git.exe`.
pub fn validateMsysPacmanFiles(files_content: []const u8): bool {
    let has_bin = false;
    let has_core = false;
    let start: usize = 0;
    for (i of 0..files_content.len + 1) {
        if (i == files_content.len or files_content[i] == '\n') {
            let line = files_content[start..i];
            start = i + 1;
            if (line.len > 0 and line[line.len - 1] == '\r') line = line[0 .. line.len - 1];
            if (std.mem.eql(u8, line, "usr/bin/git.exe")) has_bin = true;
            if (std.mem.eql(u8, line, "usr/lib/git-core/git.exe")) has_core = true;
        }
    }
    return has_bin and has_core;
}

/// Build candidate paths `<git_root>/bin/<stem>.exe` and `<git_root>/usr/bin/<stem>.exe`
/// and return the first existing file, or a fallback `<stem>.exe`.
pub fn findGitAssociatedWindowsExecutable(
    alloc: std.mem.Allocator,
    git_root: ([]const u8)?,
    stem: string,
) : WindowsExecutable {
    if (root := git_root) {
        let norm = toUnixSeparators(alloc, root);
        defer norm.deinit();
        for (i of 0..BIN_DIR_FRAGMENTS.len) {
            const frag = BIN_DIR_FRAGMENTS[i];
            const cand = std.fmt.allocPrint(alloc, "{s}/{s}/{s}.exe", .{ norm.bytes, frag, stem }) catch continue;
            if (exists(cand) and !isDirectory(cand)) {
                return WindowsExecutable {
                    program: cand,
                    is_shim: std.mem.eql(u8, frag, "bin"),
                    alloc: alloc,
                    owned: true,
                };
            }
            unsafe { alloc.free(cand); }
        }
    }
    const fb = std.fmt.allocPrint(alloc, "{s}.exe", .{ stem }) catch "";
    return WindowsExecutable {
        program: fb,
        is_shim: false,
        alloc: alloc,
        owned: fb.len > 0,
    };
}

/// Compute the modern Git for Windows system config path `<git_root>/etc/gitconfig`
/// from an installation root.
pub fn windowsInstallationConfigPath(alloc: std.mem.Allocator, git_root: string): string {
    let norm = toUnixSeparators(alloc, git_root);
    defer norm.deinit();
    if (norm.bytes.len > 0 and norm.bytes[norm.bytes.len - 1] == '/') {
        return std.fmt.allocPrint(alloc, "{s}etc/gitconfig", .{ norm.bytes }) catch "";
    }
    return std.fmt.allocPrint(alloc, "{s}/etc/gitconfig", .{ norm.bytes }) catch "";
}

/// Infer Git for Windows installation root from an executable path in `<root>/cmd/git.exe`
/// or `<root>/bin/git.exe` or `<root>/<variant>/bin/git.exe`.
pub fn windowsRootFromGitExe(exe_path: []const u8): ([]const u8)? {
    const fname = fileName(exe_path) orelse return null;
    if (!eqlIgnoreAsciiCase(fname, "git.exe")) return null;
    const parent = parentDir(exe_path) orelse return null;
    const pname = fileName(parent) orelse return null;
    if (eqlIgnoreAsciiCase(pname, "cmd")) {
        return parentDir(parent);
    }
    if (eqlIgnoreAsciiCase(pname, "bin")) {
        const gp = parentDir(parent) orelse return null;
        const gpname = fileName(gp) orelse return null;
        if (isMsysUsrVariant(gpname)) {
            return parentDir(gp);
        }
        return gp;
    }
    return null;
}
