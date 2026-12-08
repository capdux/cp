// Operating system info, UUIDs, runtime versions, shell, and system time.
// Ported from systeminformation/lib/osinfo.js.
const std = @import("std");
const builtin = @import("builtin");
import {
    SmallStr,
    MedStr,
    currentPlatform,
    platformName,
    currentArchName,
    readFileTrimmedBuf,
    readFileIntoBuf,
    readUptimeSeconds,
    currentTimeMillis,
    pathExists,
    getValue,
    splitKeyValue,
    stripQuotes,
    trimSpaces,
    normalizeDmiValue,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU32,
    isWsl,
    isContainer,
} from "./util.cp";
import {
    lookupDistroLogo,
    lookupMacosCodename,
    lookupWindowsCodepage,
} from "./util_tables.cp";

// ============================================================================
// Public Data Structures
// ============================================================================

pub struct OsData {
    pub platform: SmallStr = SmallStr.empty(),
    pub distro: SmallStr = SmallStr.empty(),
    pub release: SmallStr = SmallStr.empty(),
    pub codename: SmallStr = SmallStr.empty(),
    pub kernel: SmallStr = SmallStr.empty(),
    pub arch: SmallStr = SmallStr.empty(),
    pub hostname: SmallStr = SmallStr.empty(),
    pub fqdn: SmallStr = SmallStr.empty(),
    pub codepage: SmallStr = SmallStr.empty(),
    pub logofile: SmallStr = SmallStr.empty(),
    pub serial: SmallStr = SmallStr.empty(),
    pub build: SmallStr = SmallStr.empty(),
    pub servicepack: SmallStr = SmallStr.empty(),
    pub uefi: bool = false,
    pub hypervisor: bool = false,
    pub remote_session: bool = false,
    pub wsl: bool = false,
    pub container: bool = false,
}

pub struct UuidData {
    pub os: SmallStr = SmallStr.empty(),
    pub hardware: SmallStr = SmallStr.empty(),
    pub macs: MedStr = MedStr.empty(),
}

pub struct VersionsData {
    pub kernel: SmallStr = SmallStr.empty(),
    pub openssl: SmallStr = SmallStr.empty(),
    pub system_openssh: SmallStr = SmallStr.empty(),
    pub system_openssl_lib: SmallStr = SmallStr.empty(),
    pub node: SmallStr = SmallStr.empty(),
    pub v8: SmallStr = SmallStr.empty(),
    pub npm: SmallStr = SmallStr.empty(),
    pub yarn: SmallStr = SmallStr.empty(),
    pub pm2: SmallStr = SmallStr.empty(),
    pub gulp: SmallStr = SmallStr.empty(),
    pub grunt: SmallStr = SmallStr.empty(),
    pub git: SmallStr = SmallStr.empty(),
    pub tsc: SmallStr = SmallStr.empty(),
    pub mysql: SmallStr = SmallStr.empty(),
    pub redis: SmallStr = SmallStr.empty(),
    pub mongodb: SmallStr = SmallStr.empty(),
    pub apache: SmallStr = SmallStr.empty(),
    pub nginx: SmallStr = SmallStr.empty(),
    pub php: SmallStr = SmallStr.empty(),
    pub docker: SmallStr = SmallStr.empty(),
    pub postfix: SmallStr = SmallStr.empty(),
    pub postgresql: SmallStr = SmallStr.empty(),
    pub perl: SmallStr = SmallStr.empty(),
    pub python: SmallStr = SmallStr.empty(),
    pub python3: SmallStr = SmallStr.empty(),
    pub pip: SmallStr = SmallStr.empty(),
    pub pip3: SmallStr = SmallStr.empty(),
    pub java: SmallStr = SmallStr.empty(),
    pub gcc: SmallStr = SmallStr.empty(),
    pub virtualbox: SmallStr = SmallStr.empty(),
    pub bash: SmallStr = SmallStr.empty(),
    pub zsh: SmallStr = SmallStr.empty(),
    pub fish: SmallStr = SmallStr.empty(),
    pub powershell: SmallStr = SmallStr.empty(),
    pub dotnet: SmallStr = SmallStr.empty(),
    pub zig: SmallStr = SmallStr.empty(),
    pub cp: SmallStr = SmallStr.empty(),
}

pub struct TimeData {
    pub current: i64 = 0,
    pub uptime: f64 = 0.0,
    pub timezone: SmallStr = SmallStr.empty(),
    pub timezone_name: SmallStr = SmallStr.empty(),
}

// ============================================================================
// Linux `uname(2)` helper
// ============================================================================

pub struct UnameInfo {
    pub sysname: SmallStr = SmallStr.empty(),
    pub nodename: SmallStr = SmallStr.empty(),
    pub release: SmallStr = SmallStr.empty(),
    pub version: SmallStr = SmallStr.empty(),
    pub machine: SmallStr = SmallStr.empty(),
}

fn cstrSlice(arr: []const u8): []const u8 {
    let i: usize = 0;
    while (i < arr.len and arr[i] != 0) : (i += 1) {}
    return arr[0..i];
}

/// Calls Linux `uname(2)` and returns populated `UnameInfo`.
pub fn readUname(): UnameInfo {
    let out = UnameInfo{};
    if (comptime builtin.os.tag == .linux) {
        let uts: std.os.linux.utsname = std.mem.zeroes(std.os.linux.utsname);
        const rc = std.os.linux.uname(&uts);
        const signed: isize = @bitCast(rc);
        if (signed >= 0) {
            out.sysname.set(cstrSlice(&uts.sysname));
            out.nodename.set(cstrSlice(&uts.nodename));
            out.release.set(cstrSlice(&uts.release));
            out.version.set(cstrSlice(&uts.version));
            out.machine.set(cstrSlice(&uts.machine));
        }
    }
    return out;
}

// ============================================================================
// `/etc/os-release` & `/etc/lsb-release` Parser
// ============================================================================

/// Parses Linux `/etc/os-release` (and `/usr/lib/os-release`) into `OsData`.
pub fn parseOsRelease(text: []const u8, out: *OsData) {
    let id_val = SmallStr.empty();
    let name_val = SmallStr.empty();
    let pretty_val = SmallStr.empty();
    let ver_id = SmallStr.empty();
    let ver_codename = SmallStr.empty();
    let build_id = SmallStr.empty();

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0 or line[0] == '#') continue;
        if (kv := splitKeyValue(line, '=')) {
            const val = stripQuotes(kv.value);
            if (eqlIgnoreCase(kv.key, "ID")) {
                id_val.set(val);
            } else if (eqlIgnoreCase(kv.key, "NAME")) {
                name_val.set(val);
            } else if (eqlIgnoreCase(kv.key, "PRETTY_NAME")) {
                pretty_val.set(val);
            } else if (eqlIgnoreCase(kv.key, "VERSION_ID")) {
                ver_id.set(val);
            } else if (eqlIgnoreCase(kv.key, "VERSION_CODENAME") or eqlIgnoreCase(kv.key, "UBUNTU_CODENAME")) {
                if (ver_codename.isEmpty()) ver_codename.set(val);
            } else if (eqlIgnoreCase(kv.key, "BUILD_ID")) {
                build_id.set(val);
            }
        }
    }

    if (!name_val.isEmpty()) {
        out.distro.set(name_val.slice());
    } else if (!pretty_val.isEmpty()) {
        out.distro.set(pretty_val.slice());
    }
    if (!ver_id.isEmpty()) out.release.set(ver_id.slice());
    if (!ver_codename.isEmpty()) out.codename.set(ver_codename.slice());
    if (!build_id.isEmpty()) out.build.set(build_id.slice());

    if (!id_val.isEmpty()) {
        out.logofile.set(lookupDistroLogo(id_val.slice()));
    } else if (!out.distro.isEmpty()) {
        out.logofile.set(lookupDistroLogo(out.distro.slice()));
    }
}

/// Parses macOS `sw_vers` output into `OsData`.
pub fn parseMacosSwVers(text: []const u8): OsData {
    let data = OsData{};
    data.platform.set("darwin");
    data.logofile.set("darwin");
    const prod = getValue(text, "ProductName", ':', true, false);
    const ver = getValue(text, "ProductVersion", ':', true, false);
    const build = getValue(text, "BuildVersion", ':', true, false);

    data.distro.set(if (prod.len > 0) prod else "macOS");
    if (ver.len > 0) {
        data.release.set(ver);
        const cname = lookupMacosCodename(ver);
        if (cname.len > 0) data.codename.set(cname);
    }
    if (build.len > 0) data.build.set(build);
    return data;
}

/// Parses Windows `Win32_OperatingSystem` key-value text into `OsData`.
pub fn parseWindowsOsInfo(text: []const u8): OsData {
    let data = OsData{};
    data.platform.set("win32");
    data.logofile.set("windows");

    const caption = getValue(text, "Caption", ':', true, false);
    const ver = getValue(text, "Version", ':', true, false);
    const build = getValue(text, "BuildNumber", ':', true, false);
    const serial = getValue(text, "SerialNumber", ':', true, false);
    const sp_maj = getValue(text, "ServicePackMajorVersion", ':', true, false);
    const sp_min = getValue(text, "ServicePackMinorVersion", ':', true, false);
    const csname = getValue(text, "CSName", ':', true, false);
    const cp_str = getValue(text, "CodeSet", ':', true, false);

    if (caption.len > 0) data.distro.set(caption);
    if (ver.len > 0) {
        data.release.set(ver);
        data.kernel.set(ver);
    }
    if (build.len > 0) data.build.set(build);
    if (serial.len > 0) data.serial.set(serial);
    if (csname.len > 0) {
        data.hostname.set(csname);
        data.fqdn.set(csname);
    }
    if (cp_str.len > 0) {
        const cp_num = toU32(cp_str, 65001);
        data.codepage.set(lookupWindowsCodepage(@intCast(@min(cp_num, 65535))));
    }
    if (sp_maj.len > 0 and !eqlIgnoreCase(sp_maj, "0")) {
        data.servicepack.set(sp_maj);
        if (sp_min.len > 0 and !eqlIgnoreCase(sp_min, "0")) {
            data.servicepack.append(".");
            data.servicepack.append(sp_min);
        }
    }
    return data;
}

// ============================================================================
// Live OS / UUID / Versions / Shell / Time Collectors
// ============================================================================

/// Collects live operating system information for the current host.
pub fn osInfo(): OsData {
    let data = OsData{};
    const plat = currentPlatform();
    data.platform.set(platformName(plat));
    data.arch.set(currentArchName());
    data.codepage.set("UTF-8");

    if (comptime builtin.os.tag == .linux) {
        const u = readUname();
        if (!u.release.isEmpty()) data.kernel.set(u.release.slice());
        if (!u.nodename.isEmpty()) {
            data.hostname.set(u.nodename.slice());
            data.fqdn.set(u.nodename.slice());
        }

        let buf: [4096]u8 = undefined;
        if (os_rel := readFileIntoBuf("/etc/os-release", &buf)) {
            parseOsRelease(os_rel, &data);
        } else if (usr_rel := readFileIntoBuf("/usr/lib/os-release", &buf)) {
            parseOsRelease(usr_rel, &data);
        }

        if (data.hostname.isEmpty()) {
            let hbuf: [256]u8 = undefined;
            if (h := readFileTrimmedBuf("/etc/hostname", &hbuf)) {
                data.hostname.set(h);
                data.fqdn.set(h);
            }
        }

        let mid_buf: [128]u8 = undefined;
        if (mid := readFileTrimmedBuf("/etc/machine-id", &mid_buf)) {
            data.serial.set(mid);
        } else if (mid2 := readFileTrimmedBuf("/var/lib/dbus/machine-id", &mid_buf)) {
            data.serial.set(mid2);
        }

        data.uefi = pathExists("/sys/firmware/efi");
        data.wsl = isWsl();
        data.container = isContainer();
    }

    if (data.logofile.isEmpty()) {
        data.logofile.set(lookupDistroLogo(data.platform.slice()));
    }
    return data;
}

/// Collects OS and hardware UUIDs.
pub fn uuid(): UuidData {
    let data = UuidData{};
    if (comptime builtin.os.tag == .linux) {
        let buf: [128]u8 = undefined;
        if (mid := readFileTrimmedBuf("/etc/machine-id", &buf)) {
            data.os.set(mid);
        } else if (mid2 := readFileTrimmedBuf("/var/lib/dbus/machine-id", &buf)) {
            data.os.set(mid2);
        }

        let dmi_buf: [128]u8 = undefined;
        if (hw := readFileTrimmedBuf("/sys/class/dmi/id/product_uuid", &dmi_buf)) {
            const norm = normalizeDmiValue(hw);
            if (norm.len > 0) data.hardware.set(norm);
        }
    }
    return data;
}

/// Collects available kernel and runtime version metadata.
pub fn versions(): VersionsData {
    let data = VersionsData{};
    if (comptime builtin.os.tag == .linux) {
        const u = readUname();
        if (!u.release.isEmpty()) data.kernel.set(u.release.slice());
    }
    return data;
}

/// Parses a version token (e.g. `1.2.3`) from command `--version` output.
pub fn parseVersionString(text: []const u8, out: []u8): []const u8 {
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        if (text[i] >= '0' and text[i] <= '9') {
            let j = i;
            let dots: usize = 0;
            while (j < text.len and ((text[j] >= '0' and text[j] <= '9') or text[j] == '.')) {
                if (text[j] == '.') dots += 1;
                j += 1;
            }
            if (dots >= 1) {
                const seg = std.mem.trimEnd(u8, text[i..j], ".");
                const n = @min(seg.len, out.len);
                @memcpy(out[0..n], seg[0..n]);
                return out[0..n];
            }
            i = j;
        }
    }
    return "";
}

/// Returns the default user shell path (reads `/etc/shells` fallback on Linux).
pub fn shell(): SmallStr {
    let out = SmallStr.empty();
    if (comptime builtin.os.tag == .windows) {
        out.set("cmd.exe");
        return out;
    }
    if (comptime builtin.os.tag == .linux) {
        if (pathExists("/bin/bash")) {
            out.set("/bin/bash");
        } else if (pathExists("/usr/bin/bash")) {
            out.set("/usr/bin/bash");
        } else if (pathExists("/bin/sh")) {
            out.set("/bin/sh");
        }
    }
    return out;
}

/// Returns current wall-clock timestamp (ms), uptime (seconds), and timezone info.
pub fn time(): TimeData {
    let data = TimeData{};
    data.current = currentTimeMillis();
    data.uptime = readUptimeSeconds();
    data.timezone.set("UTC");
    data.timezone_name.set("UTC");

    if (comptime builtin.os.tag == .linux) {
        let tz_buf: [128]u8 = undefined;
        if (tz := readFileTrimmedBuf("/etc/timezone", &tz_buf)) {
            if (tz.len > 0) {
                data.timezone_name.set(tz);
            }
        }
    }
    return data;
}
