// Platform-specific detectors: uname, architecture, macOS, Windows, BSDs, AIX, Android, etc.
// 1:1 port of crates.io/os_info@3.15.0 src/{uname,architecture,macos,windows,freebsd,openbsd,netbsd,dragonfly,aix,android,cygwin,emscripten,hurd,illumos,ios,redox,unknown}/

const std = @import("std");
const builtin = @import("builtin");
import { trim, trimEnd } from "cap:ascii";
import { Type } from "./os_type.cp";
import { Version } from "./version.cp";
import { Bitness, getBitness, bitnessFromArch } from "./bitness.cp";
import { Matcher } from "./matcher.cp";
import { Info } from "./info.cp";

/// Field selector matching `os_info::uname::UnameField`.
pub enum UnameField {
    Sysname,
    Release,
    Version,
    Machine,
    Nodename,
    OperatingSystem,

    pub fn cliArgName(): []const u8 {
        return switch (_) {
            .Sysname => "-s",
            .Release => "-r",
            .Version => "-v",
            .Machine => "-m",
            .Nodename => "-n",
            .OperatingSystem => "-o",
        };
    }

    pub fn supportsUnameSyscall(): bool {
        return _ != .OperatingSystem;
    }
}

/// Returns the compile-time target CPU architecture string matching Rust's `std::env::consts::ARCH` / `uname -m`.
pub fn currentArchitectureName(): []const u8 {
    return switch (builtin.cpu.arch) {
        .x86_64 => "x86_64",
        .x86 => "i386",
        .aarch64 => "aarch64",
        .arm => "arm",
        .riscv64 => "riscv64",
        .riscv32 => "riscv32",
        .powerpc64le => "powerpc64le",
        .powerpc64 => "powerpc64",
        .s390x => "s390x",
        .mips64 => "mips64",
        .mips => "mips",
        .wasm32 => "wasm32",
        .wasm64 => "wasm64",
        else => @tagName(builtin.cpu.arch),
    };
}

/// Returns the current host architecture as an optional slice (matching `architecture::get()`).
pub fn getArchitecture(): ([]const u8)? {
    if (builtin.os.tag == .linux ||
        builtin.os.tag == .macos ||
        builtin.os.tag == .freebsd ||
        builtin.os.tag == .openbsd ||
        builtin.os.tag == .netbsd ||
        builtin.os.tag == .dragonfly ||
        builtin.os.tag == .windows)
    {
        return currentArchitectureName();
    }
    return currentArchitectureName();
}

/// Queries a `uname` field using native Linux syscall when available, falling back to compile-time constants.
pub fn unameField(alloc: std.mem.Allocator, field: UnameField): !([]const u8)? {
    if (builtin.os.tag == .linux && field.supportsUnameSyscall()) {
        const uts = std.os.linux.uname();
        const raw: []const u8 = switch (field) {
            .Sysname => std.mem.sliceTo(&uts.sysname, 0),
            .Release => std.mem.sliceTo(&uts.release, 0),
            .Version => std.mem.sliceTo(&uts.version, 0),
            .Machine => std.mem.sliceTo(&uts.machine, 0),
            .Nodename => std.mem.sliceTo(&uts.nodename, 0),
            .OperatingSystem => return null,
        };
        if (raw.len > 0) {
            return try unsafe { alloc.dupe(u8, raw) };
        }
    }
    switch (field) {
        .Machine => return try unsafe { alloc.dupe(u8, currentArchitectureName()) },
        .Sysname => return try unsafe { alloc.dupe(u8, @tagName(builtin.os.tag)) },
        else => return null,
    }
}

// ============================================================================
// macOS (src/macos/mod.rs)
// ============================================================================

/// Parses `sw_vers` command output to extract `ProductVersion`.
pub fn parseMacosSwVers(sw_vers_output: []const u8): ([]const u8)? {
    return Matcher.prefixedVersion("ProductVersion:").find(sw_vers_output);
}

/// Parses macOS `/System/Library/CoreServices/SystemVersion.plist` XML for `ProductVersion`.
pub fn parseMacosSystemVersionPlist(plist_xml: []const u8): ([]const u8)? {
    const key_tag = "<key>ProductVersion</key>";
    const idx = std.mem.indexOf(u8, plist_xml, key_tag) ?? return null;
    const after_key = plist_xml[idx + key_tag.len ..];
    const open_str = "<string>";
    const open_idx = std.mem.indexOf(u8, after_key, open_str) ?? return null;
    const val_start = after_key[open_idx + open_str.len ..];
    const close_idx = std.mem.indexOf(u8, val_start, "</string>") ?? return null;
    const val = trim(val_start[0..close_idx]);
    if (val.len == 0) return null;
    return val;
}

/// Builds a macOS `Info` from optional version string and architecture.
pub fn macosInfoFromParts(
    alloc: std.mem.Allocator,
    product_version: ([]const u8)?,
    arch: ([]const u8)?,
): !Info {
    const ver = if (pv := product_version) try Version.fromStringOwned(alloc, pv) else Version.unknown();
    const bits = if (a := arch) blk: {
        const b = bitnessFromArch(a);
        break :blk if (b != .Unknown) b else getBitness();
    } else getBitness();
    return Info {
        os_type: .Macos,
        version: ver,
        edition: null,
        codename: null,
        bitness: bits,
        architecture: if (a := arch) try unsafe { alloc.dupe(u8, a) } else null,
    };
}

// ============================================================================
// Windows (src/windows/winapi.rs)
// ============================================================================

pub const WIN_VER_NT_WORKSTATION: u8 = 1;
pub const WIN_VER_SUITE_WH_SERVER: u16 = 0x8000;
pub const WIN_PROC_ARCH_INTEL: u16 = 0;
pub const WIN_PROC_ARCH_ARM: u16 = 5;
pub const WIN_PROC_ARCH_IA64: u16 = 6;
pub const WIN_PROC_ARCH_AMD64: u16 = 9;
pub const WIN_PROC_ARCH_ARM64: u16 = 12;

/// Pure-CP representation of Win32 `OSVERSIONINFOEX`.
pub struct WinOsVersionInfo {
    major: u32,
    minor: u32,
    build_number: u32,
    product_type: u8,
    suite_mask: u16,
    is_server_r2: bool = false,
    processor_arch: u16 = WIN_PROC_ARCH_AMD64,
}

/// Maps Win32 `wProcessorArchitecture` constant to canonical architecture string.
pub fn windowsArchFromCode(code: u16): ([]const u8)? {
    return switch (code) {
        WIN_PROC_ARCH_AMD64 => "x86_64",
        WIN_PROC_ARCH_IA64 => "ia64",
        WIN_PROC_ARCH_ARM => "arm",
        WIN_PROC_ARCH_ARM64 => "aarch64",
        WIN_PROC_ARCH_INTEL => "i386",
        else => null,
    };
}

/// Determines the Windows edition string from `WinOsVersionInfo` (matching `windows/winapi.rs::edition`).
pub fn windowsEditionFromVersion(v: WinOsVersionInfo): ([]const u8)? {
    if (v.major == 10 && v.minor == 0) {
        if (v.product_type == WIN_VER_NT_WORKSTATION) {
            return if (v.build_number >= 22000) "Windows 11" else "Windows 10";
        }
        return "Windows Server 2016";
    }
    if (v.major == 6 && v.minor == 3) {
        return if (v.product_type == WIN_VER_NT_WORKSTATION) "Windows 8.1" else "Windows Server 2012 R2";
    }
    if (v.major == 6 && v.minor == 2) {
        return if (v.product_type == WIN_VER_NT_WORKSTATION) "Windows 8" else "Windows Server 2012";
    }
    if (v.major == 6 && v.minor == 1) {
        return if (v.product_type == WIN_VER_NT_WORKSTATION) "Windows 7" else "Windows Server 2008 R2";
    }
    if (v.major == 6 && v.minor == 0) {
        return if (v.product_type == WIN_VER_NT_WORKSTATION) "Windows Vista" else "Windows Server 2008";
    }
    if (v.major == 5 && v.minor == 1) return "Windows XP";
    if (v.major == 5 && v.minor == 0) return "Windows 2000";
    if (v.major == 5 && v.minor == 2 && !v.is_server_r2) {
        if ((v.suite_mask & WIN_VER_SUITE_WH_SERVER) == WIN_VER_SUITE_WH_SERVER) {
            return "Windows Home Server";
        }
        if (v.product_type == WIN_VER_NT_WORKSTATION && v.processor_arch == WIN_PROC_ARCH_AMD64) {
            return "Windows XP Professional x64 Edition";
        }
        return "Windows Server 2003";
    }
    return null;
}

/// Builds a Windows `Info` from `WinOsVersionInfo` and optional registry product/edition name.
pub fn windowsInfoFromVersion(
    alloc: std.mem.Allocator,
    v: WinOsVersionInfo,
    registry_edition: ([]const u8)?,
): !Info {
    const is_win11 = v.major == 10 && v.build_number >= 22000;
    let ed_owned: ([]const u8)? = null;
    if (reg := registry_edition) {
        if (is_win11) {
            ed_owned = try std.fmt.allocPrint(alloc, "Windows 11 {s}", .{reg});
        } else {
            ed_owned = try unsafe { alloc.dupe(u8, reg) };
        }
    } else if (fallback := windowsEditionFromVersion(v)) {
        ed_owned = try unsafe { alloc.dupe(u8, fallback) };
    }

    const arch_opt = windowsArchFromCode(v.processor_arch);
    return Info {
        os_type: .Windows,
        version: Version.semantic(@as(u64, v.major), @as(u64, v.minor), @as(u64, v.build_number)),
        edition: ed_owned,
        codename: null,
        bitness: getBitness(),
        architecture: if (a := arch_opt) try unsafe { alloc.dupe(u8, a) } else null,
    };
}

// ============================================================================
// BSDs, AIX, Android, Cygwin, Emscripten, Hurd, illumos, iOS, Redox, Unknown
// ============================================================================

/// Resolves FreeBSD vs MidnightBSD vs HardenedBSD from `sysname` and `hardening.version` stderr.
pub fn freebsdTypeFromProbe(sysname: ([]const u8)?, hardening_stderr: ([]const u8)?): Type {
    const s = sysname ?? return .Unknown;
    if (std.mem.eql(u8, s, "MidnightBSD")) return .MidnightBSD;
    if (std.mem.eql(u8, s, "FreeBSD")) {
        if (h := hardening_stderr) {
            if (std.mem.eql(u8, h, "0\n") || std.mem.eql(u8, trimEnd(h), "0")) {
                return .HardenedBSD;
            }
        }
        return .FreeBSD;
    }
    return .Unknown;
}

/// Builds a generic POSIX/BSD platform `Info` from OS type, optional release string, and architecture.
pub fn simplePlatformInfo(
    alloc: std.mem.Allocator,
    os_type: Type,
    release_str: ([]const u8)?,
    arch: ([]const u8)?,
    bitness: Bitness,
): !Info {
    const ver = if (r := release_str) try Version.fromStringOwned(alloc, r) else Version.unknown();
    return Info {
        os_type: os_type,
        version: ver,
        edition: null,
        codename: null,
        bitness: bitness,
        architecture: if (a := arch) try unsafe { alloc.dupe(u8, a) } else null,
    };
}

/// Builds an AIX `Info` from `oslevel` output string.
pub fn aixInfoFromOslevel(alloc: std.mem.Allocator, oslevel_stdout: ([]const u8)?): !Info {
    const ver = if (s := oslevel_stdout) try Version.fromStringOwned(alloc, trim(s)) else Version.unknown();
    return Info {
        os_type: .AIX,
        version: ver,
        edition: null,
        codename: null,
        bitness: getBitness(),
        architecture: null,
    };
}

/// Builds an Android `Info` from `ro.build.version.release` property value.
pub fn androidInfoFromRelease(alloc: std.mem.Allocator, release: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .Android, release, currentArchitectureName(), getBitness());
}

/// Builds a Cygwin `Info` from `uname -r` release string (stripping trailing `(...)` metadata).
pub fn cygwinInfoFromRelease(alloc: std.mem.Allocator, release: ([]const u8)?): !Info {
    let cleaned: ([]const u8)? = release;
    if (r := release) {
        if (paren := std.mem.indexOfScalar(u8, r, '(')) {
            cleaned = trim(r[0..paren]);
        }
    }
    return simplePlatformInfo(alloc, .Cygwin, cleaned, currentArchitectureName(), getBitness());
}

/// Builds a DragonFly BSD `Info` from `uname -r`.
pub fn dragonflyInfoFromRelease(alloc: std.mem.Allocator, release: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .DragonFly, release, currentArchitectureName(), getBitness());
}

/// Builds an Emscripten `Info`.
pub fn emscriptenInfo(): Info {
    return Info.withType(.Emscripten);
}

/// Builds a GNU Hurd `Info` from `uname -r`.
pub fn hurdInfoFromRelease(alloc: std.mem.Allocator, release: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .Hurd, release, currentArchitectureName(), getBitness());
}

/// Builds an illumos `Info` from `uname -v`.
pub fn illumosInfoFromVersion(alloc: std.mem.Allocator, ver_str: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .Illumos, ver_str, currentArchitectureName(), getBitness());
}

/// Builds an iOS `Info` from optional version string.
pub fn iosInfoFromVersion(alloc: std.mem.Allocator, ver_str: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .Ios, ver_str, currentArchitectureName(), getBitness());
}

/// Builds a NetBSD `Info` from `uname -r`.
pub fn netbsdInfoFromRelease(alloc: std.mem.Allocator, release: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .NetBSD, release, currentArchitectureName(), getBitness());
}

/// Builds an OpenBSD `Info` from `uname -r`.
pub fn openbsdInfoFromRelease(alloc: std.mem.Allocator, release: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .OpenBSD, release, currentArchitectureName(), getBitness());
}

/// Builds a Redox OS `Info` from `/etc/os-release` or release version string.
pub fn redoxInfoFromVersion(alloc: std.mem.Allocator, ver_str: ([]const u8)?): !Info {
    return simplePlatformInfo(alloc, .Redox, ver_str, currentArchitectureName(), getBitness());
}

/// Builds an `Unknown` platform `Info`.
pub fn unknownPlatformInfo(): Info {
    return Info.unknown();
}
