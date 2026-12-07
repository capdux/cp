// Tests for os-info (crates.io/os_info@3.15.0)
const std = @import("std");
import {
    Type,
    Version,
    Bitness,
    Matcher,
    Info,
    parseVersion,
    parseOsRelease,
    parseOsReleaseExtra,
    parseAlpineRelease,
    parseCentosRelease,
    parseFedoraRelease,
    parseMarinerRelease,
    parseRedhatRelease,
    parseLsbRelease,
    infoFromLsbRelease,
    parseMacosSwVers,
    parseMacosSystemVersionPlist,
    WinOsVersionInfo,
    WIN_VER_NT_WORKSTATION,
    WIN_PROC_ARCH_AMD64,
    windowsInfoFromVersion,
    freebsdTypeFromProbe,
    cygwinInfoFromRelease,
    parseGetconfLongBit,
    parseSysctlArchBitness,
    parsePrtconfBitness,
    get,
} from "os-info";

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Live host detection
    const host = try get(alloc);
    defer host.deinit(alloc);
    if (host.osType() == .Unknown) return error.HostOsUnknown;
    if (host.getBitness() == .Unknown) return error.HostBitnessUnknown;
    const host_str = try host.formatTo(alloc);
    defer alloc.free(host_str);
    if (host_str.len == 0) return error.EmptyHostDisplay;

    // 2. Version parsing, comparison, formatting
    const sv1 = parseVersion("1.2.3").?;
    if (sv1.major != 1 || sv1.minor != 2 || sv1.patch != 3) return error.SemVerParseFailed;
    const sv2 = parseVersion("22.04.").?;
    if (sv2.major != 22 || sv2.minor != 4 || sv2.patch != 0) return error.SemVerTrailingDotFailed;
    if (parseVersion("not-a-ver") != null) return error.ExpectedNullVersion;

    const v1 = Version.fromString("1.2.3");
    const v2 = Version.fromString("1.2.4");
    if (v1.compare(v2) != -1) return error.VersionCompareFailed;
    const v_roll = Version.rolling("2026-12-01");
    const v_roll_s = try v_roll.formatTo(alloc);
    defer alloc.free(v_roll_s);
    if (!std.mem.eql(u8, v_roll_s, "Rolling Release (2026-12-01)")) return error.RollingFormatFailed;

    // 3. Matcher
    const kv = Matcher.keyValue("VERSION_ID").find("NAME=\"Ubuntu\"\nVERSION_ID=\"24.04\"\n").?;
    if (!std.mem.eql(u8, kv, "24.04")) return error.MatcherKvFailed;
    const pw = Matcher.prefixedVersion("release").find("CentOS Linux release 7.9.2009 (Core)").?;
    if (!std.mem.eql(u8, pw, "7.9.2009")) return error.MatcherPrefixedFailed;

    // 4. Linux /etc/os-release parsing
    const ubuntu_osr =
        \\NAME="Ubuntu"
        \\ID=ubuntu
        \\VERSION_ID="24.04"
        \\VERSION_CODENAME=noble
        \\PRETTY_NAME="Ubuntu 24.04 LTS"
    ;
    const u_info = (try parseOsRelease(alloc, ubuntu_osr, false)).?;
    defer u_info.deinit(alloc);
    if (u_info.osType() != .Ubuntu) return error.UbuntuTypeFailed;
    if (!u_info.getVersion().eql(Version.semantic(24, 4, 0))) return error.UbuntuVerFailed;
    if (!std.mem.eql(u8, u_info.getCodename().?, "noble")) return error.UbuntuCodenameFailed;

    const extra = parseOsReleaseExtra(ubuntu_osr);
    if (!std.mem.eql(u8, extra.pretty_name.?, "Ubuntu 24.04 LTS")) return error.ExtraPrettyNameFailed;

    // Older distro release files
    const alp = try parseAlpineRelease(alloc, "3.20.1\n");
    defer alp.deinit(alloc);
    if (alp.osType() != .Alpine || !alp.getVersion().eql(Version.semantic(3, 20, 1))) return error.AlpineFailed;

    const cen = try parseCentosRelease(alloc, "CentOS Stream release 9\n");
    defer cen.deinit(alloc);
    if (cen.osType() != .CentOS || !cen.getVersion().eql(Version.semantic(9, 0, 0))) return error.CentosFailed;

    const fed = try parseFedoraRelease(alloc, "Fedora release 41 (Forty One)\n");
    defer fed.deinit(alloc);
    if (fed.osType() != .Fedora) return error.FedoraFailed;

    const mar = try parseMarinerRelease(alloc, "CBL-Mariner 2.0.20230630\n");
    defer mar.deinit(alloc);
    if (mar.osType() != .Mariner) return error.MarinerFailed;

    const rhel = try parseRedhatRelease(alloc, "Red Hat Enterprise Linux release 9.4 (Plow)\n");
    defer rhel.deinit(alloc);
    if (rhel.osType() != .RedHatEnterprise) return error.RhelFailed;

    // 5. lsb_release parsing
    const lsb_txt =
        \\Distributor ID: Debian
        \\Description:    Debian GNU/Linux 12 (bookworm)
        \\Release:        12
        \\Codename:       bookworm
    ;
    const lsb = parseLsbRelease(lsb_txt);
    const deb_info = (try infoFromLsbRelease(alloc, lsb, false)).?;
    defer deb_info.deinit(alloc);
    if (deb_info.osType() != .Debian || !std.mem.eql(u8, deb_info.getCodename().?, "bookworm")) {
        return error.LsbDebianFailed;
    }

    // 6. macOS sw_vers & SystemVersion.plist
    const sw = parseMacosSwVers("ProductName:\tmacOS\nProductVersion:\t15.2.1\nBuildVersion:\t24C101\n").?;
    if (!std.mem.eql(u8, sw, "15.2.1")) return error.MacosSwVersFailed;
    const plist = "<dict><key>ProductVersion</key><string>14.7</string></dict>";
    const pv = parseMacosSystemVersionPlist(plist).?;
    if (!std.mem.eql(u8, pv, "14.7")) return error.MacosPlistFailed;

    // 7. Windows edition & version
    const win11 = WinOsVersionInfo {
        major: 10,
        minor: 0,
        build_number: 22631,
        product_type: WIN_VER_NT_WORKSTATION,
        suite_mask: 0,
        processor_arch: WIN_PROC_ARCH_AMD64,
    };
    const w_info = try windowsInfoFromVersion(alloc, win11, "Professional");
    defer w_info.deinit(alloc);
    if (w_info.osType() != .Windows) return error.WinTypeFailed;
    if (!std.mem.eql(u8, w_info.getEdition().?, "Windows 11 Professional")) return error.WinEditionFailed;
    if (!std.mem.eql(u8, w_info.getArchitecture().?, "x86_64")) return error.WinArchFailed;

    // 8. FreeBSD / HardenedBSD / Cygwin / Bitness parsers
    if (freebsdTypeFromProbe("FreeBSD", "0\n") != .HardenedBSD) return error.HardenedBsdFailed;
    if (freebsdTypeFromProbe("MidnightBSD", null) != .MidnightBSD) return error.MidnightBsdFailed;
    const cyg = try cygwinInfoFromRelease(alloc, "3.5.4-1.x86_64 (0.341/5/3)");
    defer cyg.deinit(alloc);
    if (cyg.osType() != .Cygwin) return error.CygwinFailed;

    if (parseGetconfLongBit("64\n") != .X64) return error.GetconfFailed;
    if (parseSysctlArchBitness("aarch64\n") != .X64) return error.SysctlArchFailed;
    if (parsePrtconfBitness("CPU Type: 64-bit\n") != .X64) return error.PrtconfFailed;

    // 9. Info display
    const formatted = try u_info.withBitness(.X64).formatTo(alloc);
    defer alloc.free(formatted);
    if (!std.mem.eql(u8, formatted, "Ubuntu 24.4.0 (noble) [64-bit]")) return error.InfoDisplayFailed;
}
