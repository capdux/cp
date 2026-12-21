// packages/gix-path/src/env_windows_discovery.cp — Windows Git installation candidate discovery (mirrors gix_path::env::windows/mod.rs + registry.rs)

const std = @import("std");
import { CpVec } from "cap:col";
import { isWindowsAbsolute, eqlIgnoreAsciiCase } from "./util.cp";
import { toUnixSeparators } from "./convert.cp";

pub const WINDOWS_EXE_NAME: string = "git.exe";
/// Lower-case `nul` is required on Windows 11 ARM64 and accepted by Git for Windows.
pub const WINDOWS_NULL_DEVICE: string = "nul";

/// Snapshot of Windows environment variables used for deterministic, testable Git discovery.
pub struct WindowsEnvSnapshot {
    pub program_w6432: ([]const u8)? = null;
    pub program_files_x86: ([]const u8)? = null;
    pub program_files: ([]const u8)? = null;
    pub local_app_data: ([]const u8)? = null;
    pub user_profile: ([]const u8)? = null;
    pub program_data: ([]const u8)? = null;
    pub scoop: ([]const u8)? = null;
    pub scoop_global: ([]const u8)? = null;
    pub git_install_root: ([]const u8)? = null;
    pub chocolatey_tools_location: ([]const u8)? = null;
    pub conda_prefix: ([]const u8)? = null;
    pub exepath: ([]const u8)? = null;

    pub fn get(key: string): ([]const u8)? {
        if (eqlIgnoreAsciiCase(key, "ProgramW6432")) return _.program_w6432;
        if (eqlIgnoreAsciiCase(key, "ProgramFiles(x86)")) return _.program_files_x86;
        if (eqlIgnoreAsciiCase(key, "ProgramFiles")) return _.program_files;
        if (eqlIgnoreAsciiCase(key, "LocalAppData")) return _.local_app_data;
        if (eqlIgnoreAsciiCase(key, "USERPROFILE")) return _.user_profile;
        if (eqlIgnoreAsciiCase(key, "ProgramData")) return _.program_data;
        if (eqlIgnoreAsciiCase(key, "SCOOP")) return _.scoop;
        if (eqlIgnoreAsciiCase(key, "SCOOP_GLOBAL")) return _.scoop_global;
        if (eqlIgnoreAsciiCase(key, "GIT_INSTALL_ROOT")) return _.git_install_root;
        if (eqlIgnoreAsciiCase(key, "ChocolateyToolsLocation")) return _.chocolatey_tools_location;
        if (eqlIgnoreAsciiCase(key, "CONDA_PREFIX")) return _.conda_prefix;
        if (eqlIgnoreAsciiCase(key, "EXEPATH")) return _.exepath;
        return null;
    }
}

/// Owned list of candidate paths returned by Windows discovery functions.
pub struct CandidatePaths {
    pub items: CpVec<string> = CpVec<string>.new();
    alloc: std.mem.Allocator = std.heap.page_allocator;

    pub static fn init(alloc: std.mem.Allocator): CandidatePaths {
        return CandidatePaths { items: .{}, alloc: alloc };
    }

    pub fn pushUnique(*_, path: string) {
        for (i of 0.._.items.len) {
            if (existing := _.items.get(i)) {
                if (eqlIgnoreAsciiCase(existing, path)) {
                    unsafe { _.alloc.free(path); }
                    return;
                }
            }
        }
        _.items.push(path);
    }

    pub fn len(): usize { return _.items.len; }

    pub fn deinit(*_) {
        for (i of 0.._.items.len) {
            if (p := _.items.get(i)) unsafe { _.alloc.free(p); }
        }
        _.items.deinit();
    }
}

fn joinWin(alloc: std.mem.Allocator, base: []const u8, suffix: []const u8): string {
    if (base.len == 0) return unsafe { alloc.dupe(u8, suffix) } catch "";
    const last = base[base.len - 1];
    if (last == '\\' or last == '/') {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ base, suffix }) catch "";
    }
    return std.fmt.allocPrint(alloc, "{s}\\{s}", .{ base, suffix }) catch "";
}

fn getAbsoluteEnv(env: WindowsEnvSnapshot, key: string): ([]const u8)? {
    const v = env.get(key) orelse return null;
    if (!isWindowsAbsolute(v)) return null;
    return v;
}

/// Standard Program Files & LocalAppData candidate bin directories in priority order:
/// User LocalAppData -> ProgramW6432 (clangarm64, ucrt64, mingw64) -> ProgramFiles(x86) -> ProgramFiles.
/// Mirrors `gix_path::env::windows::locations_under_program_files`.
pub fn locationsUnderProgramFiles(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths {
    let out = CandidatePaths.init(alloc);

    const suffixes_user: [4]string = [
        "Programs\\Git\\clangarm64\\bin",
        "Programs\\Git\\ucrt64\\bin",
        "Programs\\Git\\mingw64\\bin",
        "Programs\\Git\\mingw32\\bin",
    ];
    const suffixes_64: [3]string = [
        "Git\\clangarm64\\bin",
        "Git\\ucrt64\\bin",
        "Git\\mingw64\\bin",
    ];
    const suffixes_32: [1]string = [
        "Git\\mingw32\\bin",
    ];

    if (base := getAbsoluteEnv(env, "LocalAppData")) {
        for (i of 0..suffixes_user.len) {
            const p = joinWin(alloc, base, suffixes_user[i]);
            if (p.len > 0) out.pushUnique(p);
        }
    }
    if (base := getAbsoluteEnv(env, "ProgramW6432")) {
        for (i of 0..suffixes_64.len) {
            const p = joinWin(alloc, base, suffixes_64[i]);
            if (p.len > 0) out.pushUnique(p);
        }
    }
    if (base := getAbsoluteEnv(env, "ProgramFiles(x86)")) {
        for (i of 0..suffixes_32.len) {
            const p = joinWin(alloc, base, suffixes_32[i]);
            if (p.len > 0) out.pushUnique(p);
        }
    }
    if (base := getAbsoluteEnv(env, "ProgramFiles")) {
        for (i of 0..suffixes_64.len) {
            const p = joinWin(alloc, base, suffixes_64[i]);
            if (p.len > 0) out.pushUnique(p);
        }
    }
    return out;
}

/// Resolve Scoop user and global roots (`SCOOP` / `USERPROFILE\scoop` and `SCOOP_GLOBAL` / `ProgramData\scoop`).
pub fn scoopRoots(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths {
    let out = CandidatePaths.init(alloc);
    if (s := getAbsoluteEnv(env, "SCOOP")) {
        const dup = unsafe { alloc.dupe(u8, s) } catch "";
        if (dup.len > 0) out.pushUnique(dup);
    } else if (up := getAbsoluteEnv(env, "USERPROFILE")) {
        const p = joinWin(alloc, up, "scoop");
        if (p.len > 0) out.pushUnique(p);
    }

    if (sg := getAbsoluteEnv(env, "SCOOP_GLOBAL")) {
        const dup = unsafe { alloc.dupe(u8, sg) } catch "";
        if (dup.len > 0) out.pushUnique(dup);
    } else if (pd := getAbsoluteEnv(env, "ProgramData")) {
        const p = joinWin(alloc, pd, "scoop");
        if (p.len > 0) out.pushUnique(p);
    }
    return out;
}

/// Return `true` if a Scoop version directory name should be ignored during fallback scanning
/// (`current` or `_*.old` staging directories).
pub fn isScoopIgnoredVersionDir(name: []const u8): bool {
    if (eqlIgnoreAsciiCase(name, "current")) return true;
    if (name.len > 0 and name[0] == '_') {
        // Case-insensitive search for ".old"
        if (name.len >= 4) {
            for (i of 0..(name.len - 3)) {
                if (eqlIgnoreAsciiCase(name[i .. i + 4], ".old")) return true;
            }
        }
    }
    return false;
}

/// Candidate bin directories under Windows package managers in upstream priority order:
/// `GIT_INSTALL_ROOT\cmd`, WinGet Links, Chocolatey, Scoop current, Conda/Mamba, MSYS2 `GIT_INSTALL_ROOT\usr\bin`.
pub fn locationsUnderPackageManagers(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths {
    let out = CandidatePaths.init(alloc);

    if (gir := getAbsoluteEnv(env, "GIT_INSTALL_ROOT")) {
        const p = joinWin(alloc, gir, "cmd");
        if (p.len > 0) out.pushUnique(p);
    }
    if (lad := getAbsoluteEnv(env, "LocalAppData")) {
        const p = joinWin(alloc, lad, "Microsoft\\WinGet\\Links");
        if (p.len > 0) out.pushUnique(p);
    }
    if (pf := getAbsoluteEnv(env, "ProgramFiles")) {
        const p = joinWin(alloc, pf, "WinGet\\Links");
        if (p.len > 0) out.pushUnique(p);
    }
    if (choco := getAbsoluteEnv(env, "ChocolateyToolsLocation")) {
        const p = joinWin(alloc, choco, "git\\cmd");
        if (p.len > 0) out.pushUnique(p);
    }

    let sroots = scoopRoots(alloc, env);
    defer sroots.deinit();
    for (i of 0..sroots.items.len) {
        if (sr := sroots.items.get(i)) {
            const p = joinWin(alloc, sr, "apps\\git\\current\\cmd");
            if (p.len > 0) out.pushUnique(p);
        }
    }

    if (conda := getAbsoluteEnv(env, "CONDA_PREFIX")) {
        const p = joinWin(alloc, conda, "Library\\bin");
        if (p.len > 0) out.pushUnique(p);
    }
    if (gir := getAbsoluteEnv(env, "GIT_INSTALL_ROOT")) {
        const p = joinWin(alloc, gir, "usr\\bin");
        if (p.len > 0) out.pushUnique(p);
    }
    return out;
}

/// Registry Uninstall entry used to identify MSYS2 installations (`gix_path::env::windows::registry::msys2_bin`).
pub struct RegistryUninstallEntry {
    pub display_name: ([]const u8)? = null;
    pub publisher: ([]const u8)? = null;
    pub install_location: ([]const u8)? = null;
}

/// Validate an MSYS2 uninstall registry entry and return `<InstallLocation>\usr\bin` if valid.
pub fn msys2BinFromRegistry(alloc: std.mem.Allocator, entry: RegistryUninstallEntry): ([]const u8)? {
    const dn = entry.display_name orelse return null;
    const pub_name = entry.publisher orelse return null;
    const loc = entry.install_location orelse return null;
    if (!std.mem.eql(u8, dn, "MSYS2") or !std.mem.eql(u8, pub_name, "The MSYS2 Developers")) {
        return null;
    }
    if (!isWindowsAbsolute(loc)) return null;
    const joined = joinWin(alloc, loc, "usr\\bin");
    return if (joined.len > 0) joined else null;
}

/// Combine Program Files and Package Manager candidate locations into a single deduplicated search list.
pub fn alternativeLocations(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): CandidatePaths {
    let out = CandidatePaths.init(alloc);

    let pf = locationsUnderProgramFiles(alloc, env);
    for (i of 0..pf.items.len) {
        if (p := pf.items.get(i)) out.pushUnique(p);
    }
    pf.items.deinit();

    let pm = locationsUnderPackageManagers(alloc, env);
    for (i of 0..pm.items.len) {
        if (p := pm.items.get(i)) out.pushUnique(p);
    }
    pm.items.deinit();

    return out;
}

/// Given a Git for Windows `EXEPATH` environment variable (e.g. `C:\Program Files\Git`),
/// compute the system config path `<EXEPATH>/etc/gitconfig` with Unix separators.
pub fn windowsConfigFromExepath(alloc: std.mem.Allocator, env: WindowsEnvSnapshot): ([]const u8)? {
    const exepath = getAbsoluteEnv(env, "EXEPATH") orelse return null;
    let unix = toUnixSeparators(alloc, exepath);
    defer unix.deinit();
    if (unix.bytes.len > 0 and unix.bytes[unix.bytes.len - 1] == '/') {
        return std.fmt.allocPrint(alloc, "{s}etc/gitconfig", .{ unix.bytes }) catch null;
    }
    return std.fmt.allocPrint(alloc, "{s}/etc/gitconfig", .{ unix.bytes }) catch null;
}
