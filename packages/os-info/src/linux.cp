// Linux distribution detection via release files (/etc/os-release, etc.) and lsb_release parsing
// 1:1 port of crates.io/os_info@3.15.0 src/linux/{mod,file_release,lsb_release}.rs

const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { Type, typeFromOsReleaseId, typeFromLsbDistributor } from "./os_type.cp";
import { Version } from "./version.cp";
import { Bitness, getBitness } from "./bitness.cp";
import { Matcher } from "./matcher.cp";
import { Info } from "./info.cp";

/// Parsed fields from `lsb_release -a` output.
pub struct LsbRelease {
    distribution: ([]const u8)?,
    version: ([]const u8)?,
    codename: ([]const u8)?,
}

/// Parses `lsb_release -a` text output into `LsbRelease` fields.
pub fn parseLsbRelease(output: []const u8): LsbRelease {
    const dist = Matcher.prefixedWord("Distributor ID:").find(output);
    let codename = Matcher.prefixedWord("Codename:").find(output);
    if (cn := codename) {
        if (std.mem.eql(u8, cn, "n/a")) {
            codename = null;
        }
    }
    const ver = Matcher.prefixedVersion("Release:").find(output);
    return LsbRelease {
        distribution: dist,
        version: ver,
        codename: codename,
    };
}

/// Converts a parsed `LsbRelease` into an owned `Info` struct (or `null` if distribution is unknown).
pub fn infoFromLsbRelease(alloc: std.mem.Allocator, rel: LsbRelease, is_rpi: bool): !Info? {
    const dist_str = rel.distribution ?? return null;
    const os_type = typeFromLsbDistributor(dist_str, is_rpi) ?? return null;

    let ver = Version.unknown();
    if (v := rel.version) {
        if (std.mem.eql(u8, v, "rolling")) {
            ver = Version.rolling(null);
        } else {
            ver = try Version.fromStringOwned(alloc, v);
        }
    }

    let cn_owned: ([]const u8)? = null;
    if (cn := rel.codename) {
        if (cn.len > 0) {
            cn_owned = try unsafe { alloc.dupe(u8, cn) };
        }
    }

    return Info {
        os_type: os_type,
        version: ver,
        edition: null,
        codename: cn_owned,
        bitness: .Unknown,
        architecture: null,
    };
}

/// Parses `/etc/os-release` content into an owned `Info`, or `null` if `ID=` is unrecognized.
pub fn parseOsRelease(alloc: std.mem.Allocator, content: []const u8, is_rpi: bool): !Info? {
    const id = Matcher.keyValue("ID").find(content) ?? return null;
    const os_type = typeFromOsReleaseId(id, is_rpi) ?? return null;

    let ver = Version.unknown();
    if (vid := Matcher.keyValue("VERSION_ID").find(content)) {
        ver = try Version.fromStringOwned(alloc, vid);
    }

    let codename: ([]const u8)? = null;
    if (vc := Matcher.keyValue("VERSION_CODENAME").find(content)) {
        if (vc.len > 0) {
            codename = try unsafe { alloc.dupe(u8, vc) };
        }
    }

    return Info {
        os_type: os_type,
        version: ver,
        edition: null,
        codename: codename,
        bitness: .Unknown,
        architecture: null,
    };
}

/// Parses `/etc/mariner-release` content into an owned `Info`.
pub fn parseMarinerRelease(alloc: std.mem.Allocator, content: []const u8): !Info {
    let ver = Version.unknown();
    if (v := Matcher.prefixedVersion("CBL-Mariner").find(content)) {
        ver = try Version.fromStringOwned(alloc, v);
    }
    return Info {
        os_type: .Mariner,
        version: ver,
        edition: null,
        codename: null,
        bitness: .Unknown,
        architecture: null,
    };
}

/// Parses `/etc/centos-release` content into an owned `Info`.
pub fn parseCentosRelease(alloc: std.mem.Allocator, content: []const u8): !Info {
    let ver = Version.unknown();
    if (v := Matcher.prefixedVersion("release").find(content)) {
        ver = try Version.fromStringOwned(alloc, v);
    }
    return Info {
        os_type: .CentOS,
        version: ver,
        edition: null,
        codename: null,
        bitness: .Unknown,
        architecture: null,
    };
}

/// Parses `/etc/fedora-release` content into an owned `Info`.
pub fn parseFedoraRelease(alloc: std.mem.Allocator, content: []const u8): !Info {
    let ver = Version.unknown();
    if (v := Matcher.prefixedVersion("release").find(content)) {
        ver = try Version.fromStringOwned(alloc, v);
    }
    return Info {
        os_type: .Fedora,
        version: ver,
        edition: null,
        codename: null,
        bitness: .Unknown,
        architecture: null,
    };
}

/// Parses `/etc/alpine-release` content into an owned `Info`.
pub fn parseAlpineRelease(alloc: std.mem.Allocator, content: []const u8): !Info {
    let ver = Version.unknown();
    if (v := Matcher.allTrimmed().find(content)) {
        ver = try Version.fromStringOwned(alloc, v);
    }
    return Info {
        os_type: .Alpine,
        version: ver,
        edition: null,
        codename: null,
        bitness: .Unknown,
        architecture: null,
    };
}

/// Parses `/etc/redhat-release` content into an owned `Info`.
pub fn parseRedhatRelease(alloc: std.mem.Allocator, content: []const u8): !Info {
    let ver = Version.unknown();
    if (v := Matcher.prefixedVersion("release").find(content)) {
        ver = try Version.fromStringOwned(alloc, v);
    }
    return Info {
        os_type: .RedHatEnterprise,
        version: ver,
        edition: null,
        codename: null,
        bitness: .Unknown,
        architecture: null,
    };
}

/// Reads up to `max_bytes` from a POSIX file path using `std.c.open`/`read`/`close`.
/// Returns `null` if the file does not exist or cannot be read.
pub fn readFileSmall(alloc: std.mem.Allocator, path: []const u8, max_bytes: usize): !([]u8)? {
    if (builtin.os.tag == .windows) return null;
    if (path.len == 0 || path.len >= 512) return null;

    let zbuf: [513]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;

    const fd = std.c.open(zbuf[0..path.len :0].ptr, std.c.O { .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return null;
    defer * = std.c.close(fd);

    let out = OwnedBytes.init(alloc);
    let chunk: [1024]u8 = undefined;

    while (out.items.len < max_bytes) {
        const remaining = max_bytes - out.items.len;
        const to_read = if (remaining < chunk.len) remaining else chunk.len;
        const n = std.c.read(fd, &chunk, to_read);
        if (n <= 0) break;
        const got: usize = @intCast(n);
        try out.appendSlice(chunk[0..got]);
    }
    return try out.toOwnedSlice();
}

/// Checks whether a file exists on POSIX systems.
pub fn fileExists(path: []const u8): bool {
    if (builtin.os.tag == .windows) return false;
    if (path.len == 0 || path.len >= 512) return false;
    let zbuf: [513]u8 = undefined;
    @memcpy(zbuf[0..path.len], path);
    zbuf[path.len] = 0;
    const fd = std.c.open(zbuf[0..path.len :0].ptr, std.c.O { .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) return false;
    * = std.c.close(fd);
    return true;
}

/// Release file table entry matching `DISTRIBUTIONS` in upstream `file_release.rs`.
pub enum ReleaseFileKind {
    OsRelease,
    MarinerRelease,
    CentosRelease,
    FedoraRelease,
    AlpineRelease,
    RedhatRelease,
}

pub struct ReleaseEntry {
    rel_path: []const u8,
    kind: ReleaseFileKind,
}

pub const DISTRIBUTIONS: [6]ReleaseEntry = [
    ReleaseEntry { rel_path: "etc/os-release", kind: .OsRelease },
    ReleaseEntry { rel_path: "etc/mariner-release", kind: .MarinerRelease },
    ReleaseEntry { rel_path: "etc/centos-release", kind: .CentosRelease },
    ReleaseEntry { rel_path: "etc/fedora-release", kind: .FedoraRelease },
    ReleaseEntry { rel_path: "etc/alpine-release", kind: .AlpineRelease },
    ReleaseEntry { rel_path: "etc/redhat-release", kind: .RedhatRelease },
];

/// Probes Linux release files under `root` (e.g. `"/"`), returning the first recognized distro `Info`.
pub fn retrieveFileRelease(alloc: std.mem.Allocator, root: []const u8): !Info? {
    const is_rpi = fileExists("/etc/rpi-issue");
    for (entry of DISTRIBUTIONS) {
        const sep = if (root.len > 0 && root[root.len - 1] == '/') "" else "/";
        const full_path = try std.fmt.allocPrint(alloc, "{s}{s}{s}", .{ root, sep, entry.rel_path });
        defer { unsafe { alloc.free(full_path); } }

        const content_opt = try readFileSmall(alloc, full_path, 65536);
        if (content_opt == null) continue;
        const content = content_opt.?;
        defer { unsafe { alloc.free(content); } }

        switch (entry.kind) {
            .OsRelease => {
                if (info := try parseOsRelease(alloc, content, is_rpi)) {
                    return info;
                }
            },
            .MarinerRelease => return try parseMarinerRelease(alloc, content),
            .CentosRelease => return try parseCentosRelease(alloc, content),
            .FedoraRelease => return try parseFedoraRelease(alloc, content),
            .AlpineRelease => return try parseAlpineRelease(alloc, content),
            .RedhatRelease => return try parseRedhatRelease(alloc, content),
        }
    }
    return null;
}

/// Extended fields parsed from `/etc/os-release` beyond the core `Info` fields.
pub struct OsReleaseExtra {
    id: ([]const u8)?,
    id_like: ([]const u8)?,
    pretty_name: ([]const u8)?,
    version_id: ([]const u8)?,
    version_codename: ([]const u8)?,
    variant: ([]const u8)?,
    variant_id: ([]const u8)?,
    home_url: ([]const u8)?,
}

/// Extracts extended metadata fields from `/etc/os-release` text (borrowed slices).
pub fn parseOsReleaseExtra(content: []const u8): OsReleaseExtra {
    return OsReleaseExtra {
        id: Matcher.keyValue("ID").find(content),
        id_like: Matcher.keyValue("ID_LIKE").find(content),
        pretty_name: Matcher.keyValue("PRETTY_NAME").find(content),
        version_id: Matcher.keyValue("VERSION_ID").find(content),
        version_codename: Matcher.keyValue("VERSION_CODENAME").find(content),
        variant: Matcher.keyValue("VARIANT").find(content),
        variant_id: Matcher.keyValue("VARIANT_ID").find(content),
        home_url: Matcher.keyValue("HOME_URL").find(content),
    };
}

/// Detects the current Linux platform (release file -> fallback generic `Type.Linux`),
/// populating `bitness` and `architecture`.
pub fn linuxCurrentPlatform(alloc: std.mem.Allocator, arch: ([]const u8)?): !Info {
    let info = (try retrieveFileRelease(alloc, "/")) ?? Info.withType(.Linux);
    info.bitness = getBitness();
    if (a := arch) {
        info.architecture = try unsafe { alloc.dupe(u8, a) };
    }
    return info;
}
