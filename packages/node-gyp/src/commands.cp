// packages/node-gyp/src/commands.cp
// Pure-CP port of node-gyp commands: build, clean, install, list, rebuild, remove.

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { Logger, ReleaseInfo, processRelease, sha256Hex } from "./log_util.cp";
import { GypiConfig } from "./config_gypi.cp";

/// Build execution plan produced by `planBuild` (`lib/build.js`).
pub struct BuildPlan {
    pub command: string = "make";
    pub buildType: string = "Release";
    pub targetArch: string = "x64";
    pub jobs: usize = 1;
    pub solutionFile: string = "";
    pub args: std.ArrayListUnmanaged(string) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.args.deinit(alloc);
    }
}

/// Find the `.sln` solution file in a list of build directory entries (`findSolutionFile`).
pub fn findSolutionFile(entries: []const string): string? {
    let i: usize = 0;
    while (i < entries.len) {
        if (std.mem.endsWith(u8, entries[i], ".sln")) {
            return entries[i];
        }
        i += 1;
    }
    return null;
}

/// Determine `make` / `gmake` / `MSBuild.exe` command and argv (`lib/build.js`).
pub fn planBuild(
    alloc: std.mem.Allocator,
    cfg: GypiConfig,
    isWindows: bool,
    isFreeBsdOrSolaris: bool,
    debugOverride: bool,
    jobsOpt: usize,
    msbuildPath: string,
    solutionFile: string,
    extraArgs: []const string,
): BuildPlan! {
    let buildType: string = "Release";
    if (td := cfg.getTargetDefault("default_configuration")) {
        if (td.strVal.len > 0) buildType = td.strVal;
    }
    if (debugOverride) buildType = "Debug";

    let arch: string = "x64";
    if (va := cfg.getVariable("target_arch")) {
        if (va.strVal.len > 0) arch = va.strVal;
    }

    let plan = BuildPlan{
        command: if (isWindows) (if (msbuildPath.len > 0) msbuildPath else "msbuild.exe") else (if (isFreeBsdOrSolaris) "gmake" else "make"),
        buildType: buildType,
        targetArch: arch,
        jobs: if (jobsOpt > 0) jobsOpt else 1,
        solutionFile: solutionFile,
    };
    errdefer plan.deinit(alloc);

    if (isWindows) {
        try plan.args.append(alloc, "/nologo");
        if (solutionFile.len > 0) try plan.args.append(alloc, solutionFile);
        try plan.args.append(alloc, if (std.mem.eql(u8, buildType, "Debug")) "/p:Configuration=Debug" else "/p:Configuration=Release");
        if (std.mem.eql(u8, arch, "ia32") || std.mem.eql(u8, arch, "x86")) {
            try plan.args.append(alloc, "/p:Platform=Win32");
        } else if (std.mem.eql(u8, arch, "arm64")) {
            try plan.args.append(alloc, "/p:Platform=ARM64");
        } else {
            try plan.args.append(alloc, "/p:Platform=x64");
        }
        if (jobsOpt > 1) {
            try plan.args.append(alloc, "/m");
        }
    } else {
        try plan.args.append(alloc, if (std.mem.eql(u8, buildType, "Debug")) "BUILDTYPE=Debug" else "BUILDTYPE=Release");
        try plan.args.append(alloc, "-C");
        try plan.args.append(alloc, "build");
        if (jobsOpt > 1) {
            try plan.args.append(alloc, "-j");
        }
    }

    let i: usize = 0;
    while (i < extraArgs.len) {
        try plan.args.append(alloc, extraArgs[i]);
        i += 1;
    }
    return plan;
}

/// Validate a tar archive entry path during `node-gyp install` (`isValid` in `lib/install.js`).
/// Accepts headers (`.h`), `.gypi` files, and `src/` files while rejecting path traversal.
pub fn isValidTarEntry(entryPath: string): bool {
    if (entryPath.len == 0) return false;
    if (entryPath[0] == '/' || entryPath[0] == '\\') return false;
    if (std.mem.indexOf(u8, entryPath, "..") != null) return false;
    if (std.mem.endsWith(u8, entryPath, ".h")) return true;
    if (std.mem.endsWith(u8, entryPath, ".gypi")) return true;
    if (std.mem.indexOf(u8, entryPath, "/include/") != null) return true;
    return false;
}

/// Single entry from `SHASUMS256.txt`.
pub struct ShasumEntry {
    pub hash: string = "";
    pub filename: string = "";
}

/// Parse Node.js `SHASUMS256.txt` lines (`downloadShasums` in `lib/install.js`).
pub fn parseShasums256(alloc: std.mem.Allocator, content: string): std.ArrayListUnmanaged(ShasumEntry)! {
    let entries: std.ArrayListUnmanaged(ShasumEntry) = .empty;
    errdefer entries.deinit(alloc);

    let lines = std.mem.splitScalar(u8, content, '\n');
    while (raw := lines.next()) {
        const line = trim(raw);
        if (line.len < 66) continue;
        const hash = line[0..64];
        const rest = trim(line[64..]);
        if (rest.len == 0) continue;
        try entries.append(alloc, ShasumEntry{
            hash: hash,
            filename: rest,
        });
    }
    return entries;
}

/// Lookup expected SHA-256 hash for a filename in parsed `SHASUMS256.txt`.
pub fn lookupShasum(entries: []const ShasumEntry, filename: string): string? {
    let i: usize = 0;
    while (i < entries.len) {
        if (std.mem.eql(u8, entries[i].filename, filename)) {
            return entries[i].hash;
        }
        i += 1;
    }
    return null;
}

/// Verify downloaded bytes against expected hex SHA-256 checksum.
pub fn verifyShasum(data: []const u8, expectedHex: string): bool {
    if (expectedHex.len != 64) return false;
    const actual = sha256Hex(data);
    return eqIgnoreCase(&actual, expectedHex);
}

/// Install plan for downloading and extracting Node.js development headers (`lib/install.js`).
pub struct InstallPlan {
    pub release: ReleaseInfo = ReleaseInfo{},
    pub devDir: string = "",
    pub ensure: bool = false,
    pub isWindows: bool = false,
    pub needsDownload: bool = true,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.release.deinit(alloc);
    }
}

/// Compute installation plan for a target Node.js release version.
pub fn planInstall(
    alloc: std.mem.Allocator,
    targetVersion: string,
    distUrl: string,
    devDir: string,
    ensure: bool,
    alreadyInstalled: bool,
    isWindows: bool,
): InstallPlan! {
    const rel = try processRelease(alloc, targetVersion, distUrl, "", "node");
    return InstallPlan{
        release: rel,
        devDir: devDir,
        ensure: ensure,
        isWindows: isWindows,
        needsDownload: !(ensure && alreadyInstalled),
    };
}

/// Filter installed version directories for `node-gyp list` (`lib/list.js`).
pub fn filterInstalledVersions(alloc: std.mem.Allocator, dirEntries: []const string): std.ArrayListUnmanaged(string)! {
    let out: std.ArrayListUnmanaged(string) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < dirEntries.len) {
        const name = dirEntries[i];
        if (name.len > 0 && name[0] != '.' && name[0] >= '0' && name[0] <= '9') {
            try out.append(alloc, name);
        }
        i += 1;
    }
    return out;
}

/// Normalize version argument for `node-gyp remove` (`lib/remove.js`), stripping leading `v`.
pub fn normalizeRemoveVersion(raw: string): string {
    const s = trim(raw);
    if (s.len > 0 && (s[0] == 'v' || s[0] == 'V')) {
        return s[1..];
    }
    return s;
}

/// Clean target directory path (`lib/clean.js`).
pub fn cleanTargetDir(): string {
    return "build";
}

/// Sequence of sub-commands executed by `node-gyp rebuild` (`lib/rebuild.js`).
pub fn rebuildSequence(alloc: std.mem.Allocator): std.ArrayListUnmanaged(string)! {
    let seq: std.ArrayListUnmanaged(string) = .empty;
    errdefer seq.deinit(alloc);
    try seq.append(alloc, "clean");
    try seq.append(alloc, "configure");
    try seq.append(alloc, "build");
    return seq;
}

/// Emit dry-run command log for clean/list/remove actions.
pub fn logCommandAction(alloc: std.mem.Allocator, logger: *Logger, cmd: string, detail: string): void! {
    try logger.info(alloc, cmd, detail);
}
