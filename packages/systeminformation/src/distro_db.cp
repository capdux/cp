// Linux/BSD/OS release codename database, `timedatectl`/`hostnamectl` parsers,
// cloud provider detector, and multi-section `dmidecode` SMBIOS scanner.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
} from "./util.cp";
import { SystemData, BiosData, BaseboardData, ChassisData, parseDmidecodeSystem, parseDmidecodeBios, parseDmidecodeBaseboard, parseDmidecodeChassis } from "./system.cp";

// ============================================================================
// Linux Distribution Release -> Codename Database (Ubuntu, Debian, Fedora, RHEL, Alpine)
// ============================================================================

pub struct DistroReleaseEntry {
    pub distro: []const u8,
    pub release: []const u8,
    pub codename: []const u8,
    pub lts: bool,
}

pub const DISTRO_RELEASES: []const DistroReleaseEntry = &.{
    // Ubuntu
    .{ .distro = "ubuntu", .release = "16.04", .codename = "Xenial Xerus", .lts = true },
    .{ .distro = "ubuntu", .release = "18.04", .codename = "Bionic Beaver", .lts = true },
    .{ .distro = "ubuntu", .release = "20.04", .codename = "Focal Fossa", .lts = true },
    .{ .distro = "ubuntu", .release = "22.04", .codename = "Jammy Jellyfish", .lts = true },
    .{ .distro = "ubuntu", .release = "23.10", .codename = "Mantic Minotaur", .lts = false },
    .{ .distro = "ubuntu", .release = "24.04", .codename = "Noble Numbat", .lts = true },
    .{ .distro = "ubuntu", .release = "24.10", .codename = "Oracular Oriole", .lts = false },
    .{ .distro = "ubuntu", .release = "25.04", .codename = "Plucky Puffin", .lts = false },
    .{ .distro = "ubuntu", .release = "26.04", .codename = "Resolute Raccoon", .lts = true },
    // Debian
    .{ .distro = "debian", .release = "9", .codename = "Stretch", .lts = true },
    .{ .distro = "debian", .release = "10", .codename = "Buster", .lts = true },
    .{ .distro = "debian", .release = "11", .codename = "Bullseye", .lts = true },
    .{ .distro = "debian", .release = "12", .codename = "Bookworm", .lts = true },
    .{ .distro = "debian", .release = "13", .codename = "Trixie", .lts = true },
    .{ .distro = "debian", .release = "14", .codename = "Forky", .lts = false },
    // Rocky / Alma / RHEL
    .{ .distro = "rocky", .release = "8", .codename = "Green Obsidian", .lts = true },
    .{ .distro = "rocky", .release = "9", .codename = "Blue Onyx", .lts = true },
    .{ .distro = "rhel", .release = "8", .codename = "Ootpa", .lts = true },
    .{ .distro = "rhel", .release = "9", .codename = "Plow", .lts = true },
    .{ .distro = "centos", .release = "7", .codename = "Core", .lts = true },
    .{ .distro = "centos", .release = "8", .codename = "Stream 8", .lts = false },
    .{ .distro = "centos", .release = "9", .codename = "Stream 9", .lts = false },
    // Fedora
    .{ .distro = "fedora", .release = "39", .codename = "Thirty Nine", .lts = false },
    .{ .distro = "fedora", .release = "40", .codename = "Forty", .lts = false },
    .{ .distro = "fedora", .release = "41", .codename = "Forty One", .lts = false },
    .{ .distro = "fedora", .release = "42", .codename = "Forty Two", .lts = false },
    // Alpine
    .{ .distro = "alpine", .release = "3.18", .codename = "Alpine 3.18", .lts = false },
    .{ .distro = "alpine", .release = "3.19", .codename = "Alpine 3.19", .lts = false },
    .{ .distro = "alpine", .release = "3.20", .codename = "Alpine 3.20", .lts = false },
    .{ .distro = "alpine", .release = "3.21", .codename = "Alpine 3.21", .lts = false },
};

/// Looks up a Linux distribution release codename and LTS status.
pub fn lookupDistroRelease(distro: []const u8, release: []const u8): DistroReleaseEntry? {
    for (entry of DISTRO_RELEASES) {
        if (containsIgnoreCase(distro, entry.distro) and startsWithIgnoreCase(release, entry.release)) {
            return entry;
        }
    }
    return null;
}

// ============================================================================
// `timedatectl` & `hostnamectl` Parsers
// ============================================================================

pub struct TimedatectlInfo {
    pub timezone: SmallStr = SmallStr.empty(),
    pub ntp_synchronized: bool = false,
    pub ntp_service_active: bool = false,
    pub rtc_in_local_tz: bool = false,
}

/// Parses Linux `timedatectl` output into `TimedatectlInfo`.
pub fn parseTimedatectl(text: []const u8): TimedatectlInfo {
    let info = TimedatectlInfo{};
    const tz = getValue(text, "Time zone", ':', true, false);
    if (tz.len > 0) {
        const sp = std.mem.indexOfScalar(u8, tz, ' ') orelse tz.len;
        info.timezone.set(tz[0..sp]);
    }
    const sync = getValue(text, "System clock synchronized", ':', true, false);
    info.ntp_synchronized = eqlIgnoreCase(sync, "yes");
    const ntp = getValue(text, "NTP service", ':', true, false);
    info.ntp_service_active = eqlIgnoreCase(ntp, "active");
    const rtc = getValue(text, "RTC in local TZ", ':', true, false);
    info.rtc_in_local_tz = eqlIgnoreCase(rtc, "yes");
    return info;
}

pub struct HostnamectlInfo {
    pub static_hostname: SmallStr = SmallStr.empty(),
    pub chassis: SmallStr = SmallStr.empty(),
    pub machine_id: SmallStr = SmallStr.empty(),
    pub boot_id: SmallStr = SmallStr.empty(),
    pub virtualization: SmallStr = SmallStr.empty(),
    pub operating_system: MedStr = MedStr.empty(),
    pub kernel: SmallStr = SmallStr.empty(),
    pub architecture: SmallStr = SmallStr.empty(),
}

/// Parses Linux `hostnamectl` output into `HostnamectlInfo`.
pub fn parseHostnamectl(text: []const u8): HostnamectlInfo {
    let info = HostnamectlInfo{};
    info.static_hostname.set(getValue(text, "Static hostname", ':', true, false));
    info.chassis.set(getValue(text, "Chassis", ':', true, false));
    info.machine_id.set(getValue(text, "Machine ID", ':', true, false));
    info.boot_id.set(getValue(text, "Boot ID", ':', true, false));
    info.virtualization.set(getValue(text, "Virtualization", ':', true, false));
    info.operating_system.set(getValue(text, "Operating System", ':', true, false));
    info.kernel.set(getValue(text, "Kernel", ':', true, false));
    info.architecture.set(getValue(text, "Architecture", ':', true, false));
    return info;
}

// ============================================================================
// Multi-Section `dmidecode` SMBIOS Scanner
// ============================================================================

pub struct SmbiosBundle {
    pub bios: BiosData = BiosData{},
    pub system: SystemData = SystemData{},
    pub baseboard: BaseboardData = BaseboardData{},
    pub chassis: ChassisData = ChassisData{},
}

/// Parses a full `dmidecode` dump containing multiple DMI handle blocks (Types 0, 1, 2, 3).
pub fn parseFullDmidecode(text: []const u8): SmbiosBundle {
    let bundle = SmbiosBundle{};
    let it = std.mem.splitSequence(u8, text, "Handle 0x");
    * = it.next();
    while (block := it.next()) {
        if (containsIgnoreCase(block, "DMI type 0,")) {
            bundle.bios = parseDmidecodeBios(block);
        } else if (containsIgnoreCase(block, "DMI type 1,")) {
            bundle.system = parseDmidecodeSystem(block);
        } else if (containsIgnoreCase(block, "DMI type 2,")) {
            bundle.baseboard = parseDmidecodeBaseboard(block);
        } else if (containsIgnoreCase(block, "DMI type 3,")) {
            bundle.chassis = parseDmidecodeChassis(block);
        }
    }
    return bundle;
}
