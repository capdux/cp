// Source: crates.io/os_info@3.15.0 (https://github.com/stanislav-tkach/os_info, MIT) | Upstream LOC: 2149 -> CP LOC: 1786 (83.1%)
// Pure CP 1:1 port of crates.io/os_info for detecting OS type, version, edition, codename, bitness, and architecture.

const std = @import("std");
const builtin = @import("builtin");

export {
    Type,
    typeFromOsReleaseId,
    typeFromLsbDistributor,
} from "./os_type.cp";

export {
    VersionKind,
    SemVerTriple,
    Version,
    parseVersion,
} from "./version.cp";

export {
    Bitness,
    parseGetconfLongBit,
    parseSysctlArchBitness,
    parseIsainfoBitness,
    parsePrtconfBitness,
    bitnessFromArch,
    getBitness,
} from "./bitness.cp";

export {
    MatcherKind,
    Matcher,
    findByKey,
    findPrefixedWord,
    isValidVersion,
} from "./matcher.cp";

export {
    Info,
} from "./info.cp";

export {
    LsbRelease,
    parseLsbRelease,
    infoFromLsbRelease,
    parseOsRelease,
    parseMarinerRelease,
    parseCentosRelease,
    parseFedoraRelease,
    parseAlpineRelease,
    parseRedhatRelease,
    readFileSmall,
    fileExists,
    ReleaseFileKind,
    ReleaseEntry,
    DISTRIBUTIONS,
    OsReleaseExtra,
    parseOsReleaseExtra,
    retrieveFileRelease,
    linuxCurrentPlatform,
} from "./linux.cp";

export {
    UnameField,
    currentArchitectureName,
    getArchitecture,
    unameField,
    parseMacosSwVers,
    parseMacosSystemVersionPlist,
    macosInfoFromParts,
    WIN_VER_NT_WORKSTATION,
    WIN_VER_SUITE_WH_SERVER,
    WIN_PROC_ARCH_INTEL,
    WIN_PROC_ARCH_ARM,
    WIN_PROC_ARCH_IA64,
    WIN_PROC_ARCH_AMD64,
    WIN_PROC_ARCH_ARM64,
    WinOsVersionInfo,
    windowsArchFromCode,
    windowsEditionFromVersion,
    windowsInfoFromVersion,
    freebsdTypeFromProbe,
    simplePlatformInfo,
    aixInfoFromOslevel,
    androidInfoFromRelease,
    cygwinInfoFromRelease,
    dragonflyInfoFromRelease,
    emscriptenInfo,
    hurdInfoFromRelease,
    illumosInfoFromVersion,
    iosInfoFromVersion,
    netbsdInfoFromRelease,
    openbsdInfoFromRelease,
    redoxInfoFromVersion,
    unknownPlatformInfo,
} from "./platforms.cp";

import { Info } from "./info.cp";
import { getBitness } from "./bitness.cp";
import { linuxCurrentPlatform, readFileSmall } from "./linux.cp";
import {
    getArchitecture,
    unameField,
    parseMacosSystemVersionPlist,
    macosInfoFromParts,
    simplePlatformInfo,
    emscriptenInfo,
    unknownPlatformInfo,
} from "./platforms.cp";

/// Returns information about the current host operating system (equivalent to `os_info::get()`).
/// Caller owns heap strings inside `Info` and should call `info.deinit(alloc)`.
pub fn get(alloc: std.mem.Allocator): !Info {
    const arch = getArchitecture();
    switch (builtin.os.tag) {
        .linux => return linuxCurrentPlatform(alloc, arch),
        .macos => {
            const plist_opt = try readFileSmall(alloc, "/System/Library/CoreServices/SystemVersion.plist", 65536);
            if (plist := plist_opt) {
                defer { unsafe { alloc.free(plist); } }
                const ver = parseMacosSystemVersionPlist(plist);
                return macosInfoFromParts(alloc, ver, arch);
            }
            return macosInfoFromParts(alloc, null, arch);
        },
        .windows => {
            return simplePlatformInfo(alloc, .Windows, null, arch, getBitness());
        },
        .freebsd => {
            const rel = try unameField(alloc, .Release);
            defer if (r := rel) unsafe { alloc.free(r); }
            return simplePlatformInfo(alloc, .FreeBSD, rel, arch, getBitness());
        },
        .openbsd => {
            const rel = try unameField(alloc, .Release);
            defer if (r := rel) unsafe { alloc.free(r); }
            return simplePlatformInfo(alloc, .OpenBSD, rel, arch, getBitness());
        },
        .netbsd => {
            const rel = try unameField(alloc, .Release);
            defer if (r := rel) unsafe { alloc.free(r); }
            return simplePlatformInfo(alloc, .NetBSD, rel, arch, getBitness());
        },
        .dragonfly => {
            const rel = try unameField(alloc, .Release);
            defer if (r := rel) unsafe { alloc.free(r); }
            return simplePlatformInfo(alloc, .DragonFly, rel, arch, getBitness());
        },
        .illumos => return simplePlatformInfo(alloc, .Illumos, null, arch, getBitness()),
        .hurd => return simplePlatformInfo(alloc, .Hurd, null, arch, getBitness()),
        .ios => return simplePlatformInfo(alloc, .Ios, null, arch, getBitness()),
        .emscripten => return emscriptenInfo(),
        else => return unknownPlatformInfo(),
    }
}
