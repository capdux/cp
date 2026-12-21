const std = @import("std");
import { endsWith, eqIgnoreCase, startsWith, strEq, trim } from "cap:ascii";

pub const SDK_REG: []const u8 = "HKLM\\Software\\Microsoft\\Microsoft SDKs\\Windows";
pub const SDK32_REG: []const u8 = "HKLM\\Software\\Wow6432Node\\Microsoft\\Microsoft SDKs\\Windows";
pub const VC_REG: []const u8 = "HKLM\\Software\\Microsoft\\VisualStudio\\SxS\\VC7";
pub const VC32_REG: []const u8 = "HKLM\\Software\\Wow6432Node\\Microsoft\\VisualStudio\\SxS\\VC7";
pub const MSBUILD_REG: []const u8 = "HKLM\\Software\\Microsoft\\MSBuild\\ToolsVersions";

pub struct VsVersion {
    pub full: []const u8,
    pub major: u32,
    pub minor: u32,
}

pub struct VsModernSpec {
    pub major: u32,
    pub year: u32,
    pub msbuild_rel: []const u8,
    pub toolset: []const u8,
}

pub struct VsOlderSpec {
    pub version: VsVersion,
    pub year: u32,
    pub toolset: []const u8,
}

pub struct WinSdkParsed {
    pub version: []const u8,
    pub full_version: []u8,
}

pub struct VsSdkInfo {
    pub version: []const u8,
    pub full_version: []const u8,
    pub include_paths: []const []const u8 = &.{},
    pub lib_paths: []const []const u8 = &.{},
}

pub struct VsInstallation {
    pub path: []const u8,
    pub version: VsVersion,
    pub year: u32,
    pub toolset: []const u8,
    pub msbuild: []const u8,
    pub cl: []const u8,
    pub include_paths: []const []const u8 = &.{},
    pub lib_paths: []const []const u8 = &.{},
    pub sdks: []const VsSdkInfo = &.{},
}

pub fn modernMSBuildPath(arch: []const u8): []const u8 {
    if (strEq(arch, "x64")) return "MSBuild\\Current\\Bin\\amd64\\MSBuild.exe";
    if (strEq(arch, "arm64")) return "MSBuild\\Current\\Bin\\arm64\\MSBuild.exe";
    return "MSBuild\\Current\\Bin\\MSBuild.exe";
}

pub fn lookupModernVsSpec(major: u32, arch: []const u8): VsModernSpec? {
    return switch (major) {
        15 => VsModernSpec{ major: 15, year: 2017, msbuild_rel: "MSBuild\\15.0\\Bin\\MSBuild.exe", toolset: "v141" },
        16 => VsModernSpec{ major: 16, year: 2019, msbuild_rel: "MSBuild\\Current\\Bin\\MSBuild.exe", toolset: "v142" },
        17 => VsModernSpec{ major: 17, year: 2022, msbuild_rel: modernMSBuildPath(arch), toolset: "v143" },
        18 => VsModernSpec{ major: 18, year: 2026, msbuild_rel: modernMSBuildPath(arch), toolset: "v145" },
        else => null,
    };
}

pub const VS_VERSIONS_OLDER: [2]VsOlderSpec = .{
    VsOlderSpec{
        version: VsVersion{ full: "12.0", major: 12, minor: 0 },
        year: 2013,
        toolset: "v120",
    },
    VsOlderSpec{
        version: VsVersion{ full: "14.0", major: 14, minor: 0 },
        year: 2015,
        toolset: "v140",
    },
};

fn startsWithIgnoreCase(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return eqIgnoreCase(s[0..prefix.len], prefix);
}

fn endsWithIgnoreCase(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return eqIgnoreCase(s[s.len - suffix.len ..], suffix);
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    for (c of s) {
        if (c < '0' || c > '9') return false;
    }
    return true;
}

// Matches /^Microsoft\.VisualStudio\.VC\.MSBuild\.(?:v\d+\.)?Base$/i
pub fn isPackageMSBuild(pkg: []const u8): bool {
    const pre = "Microsoft.VisualStudio.VC.MSBuild.";
    const suf = "Base";
    if (!startsWithIgnoreCase(pkg, pre) || !endsWithIgnoreCase(pkg, suf)) return false;
    if (pkg.len == pre.len + suf.len) return true;
    const mid = pkg[pre.len .. pkg.len - suf.len];
    if (mid.len < 3) return false;
    if ((mid[0] != 'v' && mid[0] != 'V') || mid[mid.len - 1] != '.') return false;
    return isAllDigits(mid[1 .. mid.len - 1]);
}

// Matches /^Microsoft\.VisualStudio\.Component\.VC\.Tools\.(x86\.x64|ARM64)$/i
pub fn isPackageVCTools(pkg: []const u8): bool {
    const pre = "Microsoft.VisualStudio.Component.VC.Tools.";
    if (!startsWithIgnoreCase(pkg, pre)) return false;
    const rest = pkg[pre.len..];
    return eqIgnoreCase(rest, "x86.x64") || eqIgnoreCase(rest, "ARM64");
}

// Matches /^Microsoft\.VisualStudio\.WDExpress$/i
pub fn isPackageExpress(pkg: []const u8): bool {
    return eqIgnoreCase(pkg, "Microsoft.VisualStudio.WDExpress");
}

pub fn checkRequiredPackages(packages: []const []const u8): bool {
    let found_msbuild = false;
    let found_vctools = false;
    let found_express = false;
    for (pkg of packages) {
        if (!found_msbuild && isPackageMSBuild(pkg)) {
            found_msbuild = true;
        } else if (!found_vctools && isPackageVCTools(pkg)) {
            found_vctools = true;
        } else if (!found_express && isPackageExpress(pkg)) {
            found_express = true;
        }
        if (found_msbuild && (found_vctools || found_express)) return true;
    }
    return false;
}

// Matches /^Microsoft\.VisualStudio\.Component\.Windows(81|10|11)SDK(?:\.(\d+)(?:\.Desktop.*)?)?$/
pub fn parseWinSdkPackage(allocator: std.mem.Allocator, pkg: []const u8): !WinSdkParsed? {
    const pre = "Microsoft.VisualStudio.Component.Windows";
    if (!startsWith(pkg, pre)) return null;
    const rest = pkg[pre.len..];

    let sdk_gen: []const u8 = "";
    let after_sdk: []const u8 = "";
    if (startsWith(rest, "81SDK")) {
        sdk_gen = "81";
        after_sdk = rest[5..];
    } else if (startsWith(rest, "10SDK")) {
        sdk_gen = "10";
        after_sdk = rest[5..];
    } else if (startsWith(rest, "11SDK")) {
        sdk_gen = "11";
        after_sdk = rest[5..];
    } else {
        return null;
    }

    if (strEq(sdk_gen, "81")) {
        if (after_sdk.len > 0 && after_sdk[0] != '.') return null;
        return WinSdkParsed{
            version: "8.1",
            full_version: try unsafe { allocator.dupe(u8, "8.1") },
        };
    }

    if (after_sdk.len < 2 || after_sdk[0] != '.') return null;
    const after_dot = after_sdk[1..];
    let digit_end: usize = 0;
    while (digit_end < after_dot.len && after_dot[digit_end] >= '0' && after_dot[digit_end] <= '9') {
        digit_end += 1;
    }
    if (digit_end == 0) return null;
    const tail = after_dot[digit_end..];
    if (tail.len > 0 && !startsWith(tail, ".Desktop")) return null;

    const build_num = std.fmt.parseInt(u32, after_dot[0..digit_end], 10) catch return null;
    return WinSdkParsed{
        version: "10.0",
        full_version: try std.fmt.allocPrint(allocator, "10.0.{d}.0", .{build_num}),
    };
}

// Sorts newest to oldest: returns -1 if a > b, 1 if a < b, 0 if equal.
pub fn versionStringCompare(a: []const u8, b: []const u8): i32 {
    let pos_a: usize = 0;
    let pos_b: usize = 0;
    while (pos_a <= a.len && pos_b <= b.len) {
        let end_a = pos_a;
        while (end_a < a.len && a[end_a] != '.') end_a += 1;
        let end_b = pos_b;
        while (end_b < b.len && b[end_b] != '.') end_b += 1;

        const n_a = std.fmt.parseInt(u64, a[pos_a..end_a], 10) catch 0;
        const n_b = std.fmt.parseInt(u64, b[pos_b..end_b], 10) catch 0;
        if (n_a > n_b) return -1;
        if (n_a < n_b) return 1;

        const done_a = end_a >= a.len;
        const done_b = end_b >= b.len;
        if (done_a && done_b) return 0;
        if (done_a) return 1;
        if (done_b) return -1;

        pos_a = end_a + 1;
        pos_b = end_b + 1;
    }
    return 0;
}

pub fn parseVsVersionString(ver: []const u8): VsVersion? {
    const dot1 = std.mem.indexOfScalar(u8, ver, '.') orelse return null;
    const after1 = ver[dot1 + 1 ..];
    const dot2 = std.mem.indexOfScalar(u8, after1, '.') orelse return null;
    const major = std.fmt.parseInt(u32, ver[0..dot1], 10) catch return null;
    const minor = std.fmt.parseInt(u32, after1[0..dot2], 10) catch return null;
    return VsVersion{ full: ver, major: major, minor: minor };
}

pub fn parseRegQueryOutput(output: []const u8, value_name: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos < output.len) {
        let end = pos;
        while (end < output.len && output[end] != '\n') end += 1;
        let line = output[pos..end];
        if (line.len > 0 && line[line.len - 1] == '\r') line = line[0 .. line.len - 1];
        const trimmed = trim(line);
        if (startsWithIgnoreCase(trimmed, value_name)) {
            const after_name = trim(trimmed[value_name.len..]);
            if (startsWithIgnoreCase(after_name, "REG_")) {
                let sp: usize = 0;
                while (sp < after_name.len && after_name[sp] != ' ' && after_name[sp] != '\t') sp += 1;
                const val = trim(after_name[sp..]);
                if (val.len > 0) return val;
            }
        }
        if (end >= output.len) break;
        pos = end + 1;
    }
    return null;
}

pub fn sortVsInstallations(items: []VsInstallation) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && versionStringCompare(items[j - 1].version.full, key.version.full) > 0) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

pub fn sortSdks(items: []VsSdkInfo) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j = i;
        while (j > 0 && versionStringCompare(items[j - 1].full_version, key.full_version) > 0) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

pub fn findVS(allocator: std.mem.Allocator): ![]VsInstallation {
    return try unsafe { allocator.alloc(VsInstallation, 0) };
}
