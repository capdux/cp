// packages/node-gyp/src/find_visualstudio.cp
// Pure-CP port of node-gyp `lib/find-visualstudio.js` VisualStudioFinder.

const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { Logger, SemverTriple, parseSemver } from "./log_util.cp";

/// Supported Visual Studio major release years.
pub enum VsYear {
    Vs2017 = 2017,
    Vs2019 = 2019,
    Vs2022 = 2022,
    Vs2026 = 2026,
    Unknown = 0,
}

/// Discovered Visual Studio / Build Tools installation record.
pub struct VsInstallation {
    pub version: string = "";
    pub versionMajor: u32 = 0;
    pub versionYear: u32 = 0;
    pub path: string = "";
    pub msBuild: string = "";
    pub toolset: string = "";
    pub sdk: string = "";
    pub hasVcTools: bool = true;
    pub hasMsBuild: bool = true;
    pub hasWindowsSdk: bool = true;
}

/// Map Visual Studio major version number to marketing year (`getVersionYear`).
pub fn majorToVsYear(major: u32): u32 {
    return switch (major) {
        15 => 2017,
        16 => 2019,
        17 => 2022,
        18 => 2026,
        else => 0,
    };
}

/// Map Visual Studio year to default C++ platform toolset (`v141`/`v142`/`v143`/`v145`).
pub fn yearToToolset(year: u32): string {
    return switch (year) {
        2017 => "v141",
        2019 => "v142",
        2022 => "v143",
        2026 => "v145",
        else => "",
    };
}

/// Parse user `--msvs_version` option (accepts year like "2022" or major like "17").
pub fn parseMsvsVersionOpt(raw: string): u32? {
    const s = trim(raw);
    if (s.len == 0) return null;
    const n = std.fmt.parseInt(u32, s, 10) catch return null;
    if (n == 2017 || n == 2019 || n == 2022 || n == 2026) return n;
    const mapped = majorToVsYear(n);
    if (mapped != 0) return mapped;
    return null;
}

/// Parse a Windows 10/11 SDK version string (`10.0.19041.0`) and return its build number.
pub fn parseWindowsSdkBuild(sdk: string): u32? {
    let it = std.mem.splitScalar(u8, trim(sdk), '.');
    const p1 = it.next() orelse return null;
    const p2 = it.next() orelse return null;
    const p3 = it.next() orelse return null;
    const maj = std.fmt.parseInt(u32, p1, 10) catch return null;
    const min = std.fmt.parseInt(u32, p2, 10) catch return null;
    if (maj != 10 || min != 0) return null;
    return std.fmt.parseInt(u32, p3, 10) catch return null;
}

/// Check if a Windows SDK version is valid (>= 10.0.14393.0).
pub fn isValidWindowsSdk(sdk: string): bool {
    if (build := parseWindowsSdkBuild(sdk)) {
        return build >= 14393;
    }
    return false;
}

/// Select the highest compatible Windows SDK from a list of installed SDK versions.
pub fn pickBestWindowsSdk(sdks: []const string): string? {
    let best: string? = null;
    let bestBuild: u32 = 0;
    let i: usize = 0;
    while (i < sdks.len) {
        if (b := parseWindowsSdkBuild(sdks[i])) {
            if (b >= 14393 && b > bestBuild) {
                bestBuild = b;
                best = sdks[i];
            }
        }
        i += 1;
    }
    return best;
}

/// Build the expected MSBuild.exe path for a Visual Studio installation root & year.
pub fn buildMsBuildPath(alloc: std.mem.Allocator, vsPath: string, versionYear: u32, isArm64Host: bool): []u8! {
    if (versionYear == 2017) {
        return std.fmt.allocPrint(alloc, "{s}\\MSBuild\\15.0\\Bin\\MSBuild.exe", .{ vsPath });
    }
    if (isArm64Host && versionYear >= 2022) {
        return std.fmt.allocPrint(alloc, "{s}\\MSBuild\\Current\\Bin\\arm64\\MSBuild.exe", .{ vsPath });
    }
    return std.fmt.allocPrint(alloc, "{s}\\MSBuild\\Current\\Bin\\MSBuild.exe", .{ vsPath });
}

/// Validation failure details for a single VS installation candidate.
pub struct VsRejectReason {
    pub path: string = "";
    pub versionYear: u32 = 0;
    pub reason: string = "";
}

/// Pure-CP port of `VisualStudioFinder` (`lib/find-visualstudio.js`).
pub struct VisualStudioFinder {
    pub nodeSemver: SemverTriple;
    pub requestedYear: u32?;
    pub vcInstallDir: string;
    pub rejectReasons: std.ArrayListUnmanaged(VsRejectReason);

    pub static fn init(nodeVersion: string, msvsVersionOpt: string, vcInstallDir: string): VisualStudioFinder {
        return VisualStudioFinder{
            nodeSemver: parseSemver(nodeVersion),
            requestedYear: parseMsvsVersionOpt(msvsVersionOpt),
            vcInstallDir: trim(vcInstallDir),
            rejectReasons: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.rejectReasons.deinit(alloc);
    }

    /// Minimum supported Visual Studio year based on Node.js version.
    pub fn minSupportedYear(): u32 {
        if (_.nodeSemver.valid && _.nodeSemver.major >= 22) return 2019;
        return 2017;
    }

    /// Validate a candidate Visual Studio installation.
    pub fn validateInstallation(*_, alloc: std.mem.Allocator, logger: *Logger, inst: VsInstallation): bool {
        const year = if (inst.versionYear != 0) inst.versionYear else majorToVsYear(inst.versionMajor);
        if (year == 0 || year < _.minSupportedYear()) {
            _.rejectReasons.append(alloc, VsRejectReason{
                path: inst.path,
                versionYear: year,
                reason: "Visual Studio version is unsupported for this Node.js version",
            }) catch {};
            return false;
        }
        if (req := _.requestedYear) {
            if (year != req) {
                _.rejectReasons.append(alloc, VsRejectReason{
                    path: inst.path,
                    versionYear: year,
                    reason: "does not match requested --msvs_version",
                }) catch {};
                return false;
            }
        }
        if (!inst.hasVcTools) {
            _.rejectReasons.append(alloc, VsRejectReason{
                path: inst.path,
                versionYear: year,
                reason: "missing 'Desktop development with C++' workload / VC tools",
            }) catch {};
            return false;
        }
        if (!inst.hasMsBuild || inst.msBuild.len == 0) {
            _.rejectReasons.append(alloc, VsRejectReason{
                path: inst.path,
                versionYear: year,
                reason: "missing MSBuild.exe",
            }) catch {};
            return false;
        }
        if (!inst.hasWindowsSdk || !isValidWindowsSdk(inst.sdk)) {
            _.rejectReasons.append(alloc, VsRejectReason{
                path: inst.path,
                versionYear: year,
                reason: "missing compatible Windows 10/11 SDK (>= 10.0.14393.0)",
            }) catch {};
            return false;
        }
        logger.verbose(alloc, "find VS", "validated Visual Studio installation") catch {};
        return true;
    }

    /// Select the best valid Visual Studio installation (preferring VCINSTALLDIR, then newest year).
    pub fn findVisualStudio(*_, alloc: std.mem.Allocator, logger: *Logger, candidates: []const VsInstallation): VsInstallation? {
        _.rejectReasons.clearRetainingCapacity();

        // Priority 1: active Developer Command Prompt (VCINSTALLDIR)
        if (_.vcInstallDir.len > 0) {
            let i: usize = 0;
            while (i < candidates.len) {
                const c = candidates[i];
                if (c.path.len > 0 && std.mem.startsWith(u8, _.vcInstallDir, c.path)) {
                    if (_.validateInstallation(alloc, logger, c)) {
                        let chosen = c;
                        if (chosen.versionYear == 0) chosen.versionYear = majorToVsYear(chosen.versionMajor);
                        if (chosen.toolset.len == 0) chosen.toolset = yearToToolset(chosen.versionYear);
                        return chosen;
                    }
                }
                i += 1;
            }
        }

        // Priority 2: newest valid installation among all candidates
        let best: VsInstallation? = null;
        let bestYear: u32 = 0;
        let i: usize = 0;
        while (i < candidates.len) {
            const c = candidates[i];
            if (_.validateInstallation(alloc, logger, c)) {
                const y = if (c.versionYear != 0) c.versionYear else majorToVsYear(c.versionMajor);
                if (y >= bestYear) {
                    bestYear = y;
                    let chosen = c;
                    chosen.versionYear = y;
                    if (chosen.toolset.len == 0) chosen.toolset = yearToToolset(y);
                    best = chosen;
                }
            }
            i += 1;
        }
        return best;
    }

    /// Format troubleshooting summary when no valid Visual Studio installation is found.
    pub fn formatFailureSummary(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "Could not find any Visual Studio installation to use.\n");
        let i: usize = 0;
        while (i < _.rejectReasons.items.len) {
            const r = _.rejectReasons.items[i];
            try out.appendSlice(alloc, "  - ");
            try out.appendSlice(alloc, r.path);
            try out.appendSlice(alloc, ": ");
            try out.appendSlice(alloc, r.reason);
            try out.append(alloc, '\n');
            i += 1;
        }
        try out.appendSlice(alloc, "Install the \"Desktop development with C++\" workload with Windows SDK.");
        return out.toOwnedSlice(alloc);
    }
}
