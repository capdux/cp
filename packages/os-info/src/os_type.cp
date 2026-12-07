// Operating system type enumeration and display/mapping helpers
// 1:1 port of crates.io/os_info@3.15.0 src/os_type.rs

const std = @import("std");

/// A list of all 62 supported operating system types matching `os_info::Type`.
pub enum Type {
    /// IBM AIX
    AIX,
    /// AlmaLinux
    AlmaLinux,
    /// Alpaquita Linux
    Alpaquita,
    /// Alpine Linux
    Alpine,
    /// ALT Linux
    ALTLinux,
    /// Amazon Linux AMI
    Amazon,
    /// Android
    Android,
    /// AOSC OS
    AOSC,
    /// Arch Linux
    Arch,
    /// Artix Linux
    Artix,
    /// Bazzite
    Bazzite,
    /// Bluefin
    Bluefin,
    /// CachyOS
    CachyOS,
    /// CentOS
    CentOS,
    /// Cygwin
    Cygwin,
    /// Debian
    Debian,
    /// DragonFly BSD
    DragonFly,
    /// Elementary OS
    Elementary,
    /// Emscripten
    Emscripten,
    /// EndeavourOS
    EndeavourOS,
    /// Fedora
    Fedora,
    /// FreeBSD
    FreeBSD,
    /// Garuda Linux
    Garuda,
    /// Gentoo Linux
    Gentoo,
    /// HardenedBSD
    HardenedBSD,
    /// GNU Hurd
    Hurd,
    /// illumos
    Illumos,
    /// instantOS
    InstantOS,
    /// iOS
    Ios,
    /// Kali Linux
    Kali,
    /// KDE neon
    KDENeon,
    /// Generic Linux
    Linux,
    /// Mabox Linux
    Mabox,
    /// macOS / OS X
    Macos,
    /// Manjaro
    Manjaro,
    /// CBL-Mariner
    Mariner,
    /// MidnightBSD
    MidnightBSD,
    /// Linux Mint
    Mint,
    /// NetBSD
    NetBSD,
    /// NixOS
    NixOS,
    /// Nobara Linux
    Nobara,
    /// OpenBSD
    OpenBSD,
    /// OpenCloudOS
    OpenCloudOS,
    /// openEuler / EulerOS
    openEuler,
    /// openSUSE
    openSUSE,
    /// Oracle Linux
    OracleLinux,
    /// PikaOS
    PikaOS,
    /// Pop!_OS
    Pop,
    /// Raspberry Pi OS (Raspbian)
    Raspbian,
    /// Red Hat Linux
    Redhat,
    /// Red Hat Enterprise Linux
    RedHatEnterprise,
    /// Redox OS
    Redox,
    /// Rocky Linux
    RockyLinux,
    /// Solus
    Solus,
    /// SUSE Linux Enterprise Server
    SUSE,
    /// Ubuntu
    Ubuntu,
    /// Ultramarine Linux
    Ultramarine,
    /// UOS (UnionTech OS)
    Uos,
    /// Void Linux
    Void,
    /// Zorin OS
    Zorin,
    /// Unknown operating system
    Unknown,
    /// Microsoft Windows
    Windows,

    /// Default OS type (`Type.Unknown`).
    pub static fn defaultType(): Type {
        return Type.Unknown;
    }

    /// Human-readable display string matching `impl Display for os_info::Type`.
    pub fn displayName(): []const u8 {
        return switch (_) {
            .AIX => "AIX",
            .AlmaLinux => "AlmaLinux",
            .Alpaquita => "Alpaquita Linux",
            .Alpine => "Alpine Linux",
            .ALTLinux => "ALT Linux",
            .Amazon => "Amazon Linux AMI",
            .Android => "Android",
            .AOSC => "AOSC OS",
            .Arch => "Arch Linux",
            .Artix => "Artix Linux",
            .Bazzite => "Bazzite",
            .Bluefin => "Bluefin",
            .CachyOS => "CachyOS Linux",
            .CentOS => "CentOS",
            .Cygwin => "Cygwin",
            .Debian => "Debian",
            .DragonFly => "DragonFly BSD",
            .Elementary => "Elementary OS",
            .Emscripten => "Emscripten",
            .EndeavourOS => "EndeavourOS",
            .Fedora => "Fedora",
            .FreeBSD => "FreeBSD",
            .Garuda => "Garuda Linux",
            .Gentoo => "Gentoo Linux",
            .HardenedBSD => "HardenedBSD",
            .Hurd => "Hurd",
            .Illumos => "illumos",
            .InstantOS => "instantOS",
            .Ios => "iOS",
            .Kali => "Kali Linux",
            .KDENeon => "KDE neon",
            .Linux => "Linux",
            .Mabox => "Mabox",
            .Macos => "Mac OS",
            .Manjaro => "Manjaro",
            .Mariner => "Mariner",
            .MidnightBSD => "Midnight BSD",
            .Mint => "Linux Mint",
            .NetBSD => "NetBSD",
            .NixOS => "NixOS",
            .Nobara => "Nobara Linux",
            .OpenBSD => "OpenBSD",
            .OpenCloudOS => "OpenCloudOS",
            .openEuler => "EulerOS",
            .openSUSE => "openSUSE",
            .OracleLinux => "Oracle Linux",
            .PikaOS => "PikaOS",
            .Pop => "Pop!_OS",
            .Raspbian => "Raspberry Pi OS",
            .Redhat => "Red Hat Linux",
            .RedHatEnterprise => "Red Hat Enterprise Linux",
            .Redox => "Redox",
            .RockyLinux => "Rocky Linux",
            .Solus => "Solus",
            .SUSE => "SUSE Linux Enterprise Server",
            .Ubuntu => "Ubuntu",
            .Ultramarine => "Ultramarine Linux",
            .Uos => "UOS",
            .Void => "Void Linux",
            .Zorin => "Zorin OS",
            .Unknown => "Unknown",
            .Windows => "Windows",
        };
    }

    /// Returns true if this OS type is a Linux distribution or generic Linux.
    pub fn isLinuxFamily(): bool {
        return switch (_) {
            .AlmaLinux,
            .Alpaquita,
            .Alpine,
            .ALTLinux,
            .Amazon,
            .AOSC,
            .Arch,
            .Artix,
            .Bazzite,
            .Bluefin,
            .CachyOS,
            .CentOS,
            .Debian,
            .Elementary,
            .EndeavourOS,
            .Fedora,
            .Garuda,
            .Gentoo,
            .InstantOS,
            .Kali,
            .KDENeon,
            .Linux,
            .Mabox,
            .Manjaro,
            .Mariner,
            .Mint,
            .NixOS,
            .Nobara,
            .OpenCloudOS,
            .openEuler,
            .openSUSE,
            .OracleLinux,
            .PikaOS,
            .Pop,
            .Raspbian,
            .Redhat,
            .RedHatEnterprise,
            .RockyLinux,
            .Solus,
            .SUSE,
            .Ubuntu,
            .Ultramarine,
            .Uos,
            .Void,
            .Zorin => true,
            else => false,
        };
    }

    /// Returns true if this OS type is a BSD variant.
    pub fn isBsdFamily(): bool {
        return switch (_) {
            .DragonFly, .FreeBSD, .HardenedBSD, .MidnightBSD, .NetBSD, .OpenBSD => true,
            else => false,
        };
    }
}

/// Maps an `/etc/os-release` `ID=` value to a `Type`.
/// If `is_rpi` is true and `id == "debian"`, returns `Type.Raspbian`.
pub fn typeFromOsReleaseId(id: []const u8, is_rpi: bool): Type? {
    if (std.mem.eql(u8, id, "almalinux")) return .AlmaLinux;
    if (std.mem.eql(u8, id, "alpaquita")) return .Alpaquita;
    if (std.mem.eql(u8, id, "alpine")) return .Alpine;
    if (std.mem.eql(u8, id, "altlinux")) return .ALTLinux;
    if (std.mem.eql(u8, id, "amzn")) return .Amazon;
    if (std.mem.eql(u8, id, "aosc")) return .AOSC;
    if (std.mem.eql(u8, id, "arch") || std.mem.eql(u8, id, "archarm")) return .Arch;
    if (std.mem.eql(u8, id, "artix")) return .Artix;
    if (std.mem.eql(u8, id, "bazzite")) return .Bazzite;
    if (std.mem.eql(u8, id, "bluefin")) return .Bluefin;
    if (std.mem.eql(u8, id, "cachyos")) return .CachyOS;
    if (std.mem.eql(u8, id, "centos")) return .CentOS;
    if (std.mem.eql(u8, id, "debian")) return if (is_rpi) .Raspbian else .Debian;
    if (std.mem.eql(u8, id, "elementary")) return .Elementary;
    if (std.mem.eql(u8, id, "fedora")) return .Fedora;
    if (std.mem.eql(u8, id, "instantos")) return .InstantOS;
    if (std.mem.eql(u8, id, "kali")) return .Kali;
    if (std.mem.eql(u8, id, "neon")) return .KDENeon;
    if (std.mem.eql(u8, id, "manjaro-arm")) return .Manjaro;
    if (std.mem.eql(u8, id, "linuxmint")) return .Mint;
    if (std.mem.eql(u8, id, "mariner")) return .Mariner;
    if (std.mem.eql(u8, id, "nixos")) return .NixOS;
    if (std.mem.eql(u8, id, "nobara")) return .Nobara;
    if (std.mem.eql(u8, id, "Uos")) return .Uos;
    if (std.mem.eql(u8, id, "opencloudos")) return .OpenCloudOS;
    if (std.mem.eql(u8, id, "openEuler")) return .openEuler;
    if (std.mem.eql(u8, id, "ol")) return .OracleLinux;
    if (std.mem.eql(u8, id, "opensuse") ||
        std.mem.eql(u8, id, "opensuse-leap") ||
        std.mem.eql(u8, id, "opensuse-microos") ||
        std.mem.eql(u8, id, "opensuse-tumbleweed"))
    {
        return .openSUSE;
    }
    if (std.mem.eql(u8, id, "pika")) return .PikaOS;
    if (std.mem.eql(u8, id, "rhel")) return .RedHatEnterprise;
    if (std.mem.eql(u8, id, "rocky")) return .RockyLinux;
    if (std.mem.eql(u8, id, "sled") || std.mem.eql(u8, id, "sles") || std.mem.eql(u8, id, "sles_sap")) {
        return .SUSE;
    }
    if (std.mem.eql(u8, id, "ubuntu")) return .Ubuntu;
    if (std.mem.eql(u8, id, "ultramarine")) return .Ultramarine;
    if (std.mem.eql(u8, id, "void")) return .Void;
    if (std.mem.eql(u8, id, "zorin")) return .Zorin;
    return null;
}

/// Maps an `lsb_release -a` `Distributor ID:` string to a `Type`.
pub fn typeFromLsbDistributor(dist: []const u8, is_rpi: bool): Type? {
    if (std.mem.eql(u8, dist, "Alpaquita")) return .Alpaquita;
    if (std.mem.eql(u8, dist, "ALT Linux")) return .ALTLinux;
    if (std.mem.eql(u8, dist, "Amazon") || std.mem.eql(u8, dist, "AmazonAMI")) return .Amazon;
    if (std.mem.eql(u8, dist, "AOSC")) return .AOSC;
    if (std.mem.eql(u8, dist, "Arch")) return .Arch;
    if (std.mem.eql(u8, dist, "Artix")) return .Artix;
    if (std.mem.eql(u8, dist, "Bluefin")) return .Bluefin;
    if (std.mem.eql(u8, dist, "cachyos")) return .CachyOS;
    if (std.mem.eql(u8, dist, "CentOS")) return .CentOS;
    if (std.mem.eql(u8, dist, "Debian")) return if (is_rpi) .Raspbian else .Debian;
    if (std.mem.eql(u8, dist, "Elementary")) return .Elementary;
    if (std.mem.eql(u8, dist, "EndeavourOS")) return .EndeavourOS;
    if (std.mem.eql(u8, dist, "Fedora") || std.mem.eql(u8, dist, "Fedora Linux")) return .Fedora;
    if (std.mem.eql(u8, dist, "Garuda")) return .Garuda;
    if (std.mem.eql(u8, dist, "Gentoo")) return .Gentoo;
    if (std.mem.eql(u8, dist, "Kali")) return .Kali;
    if (std.mem.eql(u8, dist, "Linuxmint")) return .Mint;
    if (std.mem.eql(u8, dist, "MaboxLinux")) return .Mabox;
    if (std.mem.eql(u8, dist, "ManjaroLinux") || std.mem.eql(u8, dist, "Manjaro-ARM")) return .Manjaro;
    if (std.mem.eql(u8, dist, "Mariner")) return .Mariner;
    if (std.mem.eql(u8, dist, "NixOS")) return .NixOS;
    if (std.mem.eql(u8, dist, "NobaraLinux")) return .Nobara;
    if (std.mem.eql(u8, dist, "Uos")) return .Uos;
    if (std.mem.eql(u8, dist, "OpenCloudOS")) return .OpenCloudOS;
    if (std.mem.eql(u8, dist, "openEuler")) return .openEuler;
    if (std.mem.eql(u8, dist, "openSUSE")) return .openSUSE;
    if (std.mem.eql(u8, dist, "OracleServer")) return .OracleLinux;
    if (std.mem.eql(u8, dist, "Pika")) return .PikaOS;
    if (std.mem.eql(u8, dist, "Pop")) return .Pop;
    if (std.mem.eql(u8, dist, "Raspbian")) return .Raspbian;
    if (std.mem.eql(u8, dist, "RedHatEnterprise") || std.mem.eql(u8, dist, "RedHatEnterpriseServer")) {
        return .RedHatEnterprise;
    }
    if (std.mem.eql(u8, dist, "Solus")) return .Solus;
    if (std.mem.eql(u8, dist, "SUSE")) return .SUSE;
    if (std.mem.eql(u8, dist, "Ubuntu")) return .Ubuntu;
    if (std.mem.eql(u8, dist, "UltramarineLinux")) return .Ultramarine;
    if (std.mem.eql(u8, dist, "VoidLinux")) return .Void;
    if (std.mem.eql(u8, dist, "Zorin")) return .Zorin;
    return null;
}
