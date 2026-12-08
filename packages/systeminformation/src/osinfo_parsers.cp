// Extended OS release parsers, Linux /proc/version & /proc/cmdline decoders,
// Windows build number table, BSD/SunOS parsers, and runtime version extractors.
// Ported from systeminformation/lib/osinfo.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    splitKeyValue,
    stripQuotes,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
} from "./util.cp";
import { OsData, VersionsData, parseVersionString } from "./osinfo.cp";
import { lookupDistroLogo } from "./util_tables.cp";

// ============================================================================
// Windows Build Number -> Marketing Name / Release Table
// ============================================================================

pub struct WindowsBuildEntry {
    pub build: u32,
    pub release: []const u8,
    pub name: []const u8,
}

pub const WINDOWS_BUILDS: []const WindowsBuildEntry = &.{
    .{ .build = 10240, .release = "1507", .name = "Windows 10" },
    .{ .build = 10586, .release = "1511", .name = "Windows 10" },
    .{ .build = 14393, .release = "1607", .name = "Windows 10 / Server 2016" },
    .{ .build = 15063, .release = "1703", .name = "Windows 10" },
    .{ .build = 16299, .release = "1709", .name = "Windows 10" },
    .{ .build = 17134, .release = "1803", .name = "Windows 10" },
    .{ .build = 17763, .release = "1809", .name = "Windows 10 / Server 2019" },
    .{ .build = 18362, .release = "1903", .name = "Windows 10" },
    .{ .build = 18363, .release = "1909", .name = "Windows 10" },
    .{ .build = 19041, .release = "2004", .name = "Windows 10" },
    .{ .build = 19042, .release = "20H2", .name = "Windows 10" },
    .{ .build = 19043, .release = "21H1", .name = "Windows 10" },
    .{ .build = 19044, .release = "21H2", .name = "Windows 10" },
    .{ .build = 19045, .release = "22H2", .name = "Windows 10" },
    .{ .build = 20348, .release = "21H2", .name = "Windows Server 2022" },
    .{ .build = 22000, .release = "21H2", .name = "Windows 11" },
    .{ .build = 22621, .release = "22H2", .name = "Windows 11" },
    .{ .build = 22631, .release = "23H2", .name = "Windows 11" },
    .{ .build = 26100, .release = "24H2", .name = "Windows 11 / Server 2025" },
    .{ .build = 26200, .release = "25H2", .name = "Windows 11" },
};

/// Looks up Windows marketing release tag (e.g. `24H2`) by NT build number.
pub fn lookupWindowsBuild(build_num: u32): WindowsBuildEntry? {
    for (entry of WINDOWS_BUILDS) {
        if (entry.build == build_num) return entry;
    }
    return null;
}

// ============================================================================
// Legacy Linux Release File Parsers
// ============================================================================

/// Parses `/etc/lsb-release` (`DISTRIB_ID`, `DISTRIB_RELEASE`, `DISTRIB_CODENAME`, `DISTRIB_DESCRIPTION`).
pub fn parseLsbRelease(text: []const u8, out: *OsData) {
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0 or line[0] == '#') continue;
        if (kv := splitKeyValue(line, '=')) {
            const val = stripQuotes(kv.value);
            if (eqlIgnoreCase(kv.key, "DISTRIB_ID")) {
                if (out.distro.isEmpty()) out.distro.set(val);
                if (out.logofile.isEmpty()) out.logofile.set(lookupDistroLogo(val));
            } else if (eqlIgnoreCase(kv.key, "DISTRIB_RELEASE")) {
                if (out.release.isEmpty()) out.release.set(val);
            } else if (eqlIgnoreCase(kv.key, "DISTRIB_CODENAME")) {
                if (out.codename.isEmpty()) out.codename.set(val);
            } else if (eqlIgnoreCase(kv.key, "DISTRIB_DESCRIPTION")) {
                out.distro.set(val);
            }
        }
    }
}

/// Parses `/etc/redhat-release` (e.g. `Rocky Linux release 9.4 (Blue Onyx)`).
pub fn parseRedhatRelease(text: []const u8, out: *OsData) {
    const line = trimSpaces(text);
    if (line.len == 0) return;
    if (rel_idx := std.mem.indexOf(u8, line, " release ")) {
        out.distro.set(trimSpaces(line[0..rel_idx]));
        const after = trimSpaces(line[rel_idx + 9 ..]);
        if (lp := std.mem.indexOfScalar(u8, after, '(')) {
            out.release.set(trimSpaces(after[0..lp]));
            if (rp := std.mem.indexOfScalar(u8, after[lp + 1 ..], ')')) {
                out.codename.set(trimSpaces(after[lp + 1 .. lp + 1 + rp]));
            }
        } else {
            out.release.set(after);
        }
    } else {
        out.distro.set(line);
    }
    out.logofile.set(lookupDistroLogo(out.distro.slice()));
}

/// Parses `/etc/debian_version` or `/etc/alpine-release`.
pub fn parseSimpleDistroVersion(distro_name: []const u8, text: []const u8, out: *OsData) {
    const ver = trimSpaces(text);
    out.distro.set(distro_name);
    if (ver.len > 0) out.release.set(ver);
    out.logofile.set(lookupDistroLogo(distro_name));
}

// ============================================================================
// Linux `/proc/version` & `/proc/cmdline` Decoders
// ============================================================================

pub struct KernelVersionInfo {
    pub release: SmallStr = SmallStr.empty(),
    pub compiler: MedStr = MedStr.empty(),
    pub smp: bool = false,
    pub preempt: bool = false,
}

/// Parses Linux `/proc/version` (`Linux version 6.8.0-45-generic (...) (gcc ...) #45-Ubuntu SMP PREEMPT_DYNAMIC ...`).
pub fn parseProcVersion(text: []const u8): KernelVersionInfo {
    let info = KernelVersionInfo{};
    const line = trimSpaces(text);
    if (startsWithIgnoreCase(line, "Linux version ")) {
        const after = line[14..];
        if (sp := std.mem.indexOfScalar(u8, after, ' ')) {
            info.release.set(after[0..sp]);
        } else {
            info.release.set(after);
        }
    }
    if (gcc_idx := std.mem.indexOf(u8, line, "(gcc")) {
        if (rp := std.mem.indexOfScalar(u8, line[gcc_idx..], ')')) {
            info.compiler.set(line[gcc_idx + 1 .. gcc_idx + rp]);
        }
    } else if (clang_idx := std.mem.indexOf(u8, line, "(clang")) {
        if (rp := std.mem.indexOfScalar(u8, line[clang_idx..], ')')) {
            info.compiler.set(line[clang_idx + 1 .. clang_idx + rp]);
        }
    }
    info.smp = containsIgnoreCase(line, "SMP");
    info.preempt = containsIgnoreCase(line, "PREEMPT");
    return info;
}

/// Extracts a boot parameter value (e.g. `root=...` or `initrd=...`) from `/proc/cmdline`.
pub fn getKernelBootParam(cmdline: []const u8, key: []const u8): []const u8 {
    let it = std.mem.tokenizeAny(u8, cmdline, " \t\r\n");
    while (tok := it.next()) {
        if (eq := std.mem.indexOfScalar(u8, tok, '=')) {
            if (eqlIgnoreCase(tok[0..eq], key)) {
                return tok[eq + 1 ..];
            }
        }
    }
    return "";
}

// ============================================================================
// Runtime Version String Parsers (matches `si.versions()`)
// ============================================================================

/// Applies a parsed command `--version` output to the matching field in `VersionsData`.
pub fn applyToolVersion(v: *VersionsData, tool: []const u8, raw_output: []const u8) {
    let buf: [64]u8 = undefined;
    const ver = parseVersionString(raw_output, &buf);
    if (ver.len == 0) return;

    if (eqlIgnoreCase(tool, "node")) v.node.set(ver)
    else if (eqlIgnoreCase(tool, "npm")) v.npm.set(ver)
    else if (eqlIgnoreCase(tool, "yarn")) v.yarn.set(ver)
    else if (eqlIgnoreCase(tool, "git")) v.git.set(ver)
    else if (eqlIgnoreCase(tool, "gcc")) v.gcc.set(ver)
    else if (eqlIgnoreCase(tool, "python")) v.python.set(ver)
    else if (eqlIgnoreCase(tool, "python3")) v.python3.set(ver)
    else if (eqlIgnoreCase(tool, "pip")) v.pip.set(ver)
    else if (eqlIgnoreCase(tool, "pip3")) v.pip3.set(ver)
    else if (eqlIgnoreCase(tool, "java")) v.java.set(ver)
    else if (eqlIgnoreCase(tool, "docker")) v.docker.set(ver)
    else if (eqlIgnoreCase(tool, "nginx")) v.nginx.set(ver)
    else if (eqlIgnoreCase(tool, "apache")) v.apache.set(ver)
    else if (eqlIgnoreCase(tool, "mysql")) v.mysql.set(ver)
    else if (eqlIgnoreCase(tool, "postgresql") or eqlIgnoreCase(tool, "psql")) v.postgresql.set(ver)
    else if (eqlIgnoreCase(tool, "redis")) v.redis.set(ver)
    else if (eqlIgnoreCase(tool, "mongodb") or eqlIgnoreCase(tool, "mongod")) v.mongodb.set(ver)
    else if (eqlIgnoreCase(tool, "php")) v.php.set(ver)
    else if (eqlIgnoreCase(tool, "perl")) v.perl.set(ver)
    else if (eqlIgnoreCase(tool, "bash")) v.bash.set(ver)
    else if (eqlIgnoreCase(tool, "zsh")) v.zsh.set(ver)
    else if (eqlIgnoreCase(tool, "fish")) v.fish.set(ver)
    else if (eqlIgnoreCase(tool, "openssl")) v.openssl.set(ver)
    else if (eqlIgnoreCase(tool, "openssh") or eqlIgnoreCase(tool, "ssh")) v.system_openssh.set(ver)
    else if (eqlIgnoreCase(tool, "dotnet")) v.dotnet.set(ver)
    else if (eqlIgnoreCase(tool, "powershell") or eqlIgnoreCase(tool, "pwsh")) v.powershell.set(ver)
    else if (eqlIgnoreCase(tool, "virtualbox") or eqlIgnoreCase(tool, "vboxmanage")) v.virtualbox.set(ver)
    else if (eqlIgnoreCase(tool, "tsc")) v.tsc.set(ver)
    else if (eqlIgnoreCase(tool, "pm2")) v.pm2.set(ver)
    else if (eqlIgnoreCase(tool, "zig")) v.zig.set(ver)
    else if (eqlIgnoreCase(tool, "cp") or eqlIgnoreCase(tool, "cpc")) v.cp.set(ver);
}
