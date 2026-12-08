// Lookup tables for OS codenames, Windows codepages, DMI chassis types,
// hypervisor signatures, PCI/USB vendors, Apple hardware models, and legacy RPi revisions.
const std = @import("std");
import { eqlIgnoreCase, containsIgnoreCase, startsWithIgnoreCase, toU16 } from "./util.cp";

pub struct IdNameEntry {
    pub id: u16,
    pub name: []const u8,
}

pub struct StrPair {
    pub key: []const u8,
    pub value: []const u8,
}

pub struct LegacyRpiEntry {
    pub code: []const u8,
    pub model: []const u8,
    pub revision: []const u8,
    pub memory_mb: u32,
    pub manufacturer: []const u8,
}

// ============================================================================
// DMI / SMBIOS Chassis Type Lookup (SMBIOS Spec 3.x Table 17)
// ============================================================================

pub const CHASSIS_TYPES: []const IdNameEntry = &.{
    .{ .id = 0x01, .name = "Other" },
    .{ .id = 0x02, .name = "Unknown" },
    .{ .id = 0x03, .name = "Desktop" },
    .{ .id = 0x04, .name = "Low Profile Desktop" },
    .{ .id = 0x05, .name = "Pizza Box" },
    .{ .id = 0x06, .name = "Mini Tower" },
    .{ .id = 0x07, .name = "Tower" },
    .{ .id = 0x08, .name = "Portable" },
    .{ .id = 0x09, .name = "Laptop" },
    .{ .id = 0x0a, .name = "Notebook" },
    .{ .id = 0x0b, .name = "Hand Held" },
    .{ .id = 0x0c, .name = "Docking Station" },
    .{ .id = 0x0d, .name = "All in One" },
    .{ .id = 0x0e, .name = "Sub Notebook" },
    .{ .id = 0x0f, .name = "Space-saving" },
    .{ .id = 0x10, .name = "Lunch Box" },
    .{ .id = 0x11, .name = "Main Server Chassis" },
    .{ .id = 0x12, .name = "Expansion Chassis" },
    .{ .id = 0x13, .name = "SubChassis" },
    .{ .id = 0x14, .name = "Bus Expansion Chassis" },
    .{ .id = 0x15, .name = "Peripheral Chassis" },
    .{ .id = 0x16, .name = "RAID Chassis" },
    .{ .id = 0x17, .name = "Rack Mount Chassis" },
    .{ .id = 0x18, .name = "Sealed-case PC" },
    .{ .id = 0x19, .name = "Multi-system chassis" },
    .{ .id = 0x1a, .name = "Compact PCI" },
    .{ .id = 0x1b, .name = "Advanced TCA" },
    .{ .id = 0x1c, .name = "Blade" },
    .{ .id = 0x1d, .name = "Blade Enclosure" },
    .{ .id = 0x1e, .name = "Tablet" },
    .{ .id = 0x1f, .name = "Convertible" },
    .{ .id = 0x20, .name = "Detachable" },
    .{ .id = 0x21, .name = "IoT Gateway" },
    .{ .id = 0x22, .name = "Embedded PC" },
    .{ .id = 0x23, .name = "Mini PC" },
    .{ .id = 0x24, .name = "Stick PC" },
};

pub fn lookupChassisType(code: u16): []const u8 {
    for (entry of CHASSIS_TYPES) {
        if (entry.id == code) return entry.name;
    }
    return "";
}

// ============================================================================
// macOS Release -> Codename Lookup
// ============================================================================

pub const MACOS_CODENAMES: []const StrPair = &.{
    .{ .key = "10.0", .value = "Cheetah" },
    .{ .key = "10.1", .value = "Puma" },
    .{ .key = "10.2", .value = "Jaguar" },
    .{ .key = "10.3", .value = "Panther" },
    .{ .key = "10.4", .value = "Tiger" },
    .{ .key = "10.5", .value = "Leopard" },
    .{ .key = "10.6", .value = "Snow Leopard" },
    .{ .key = "10.7", .value = "Lion" },
    .{ .key = "10.8", .value = "Mountain Lion" },
    .{ .key = "10.9", .value = "Mavericks" },
    .{ .key = "10.10", .value = "Yosemite" },
    .{ .key = "10.11", .value = "El Capitan" },
    .{ .key = "10.12", .value = "Sierra" },
    .{ .key = "10.13", .value = "High Sierra" },
    .{ .key = "10.14", .value = "Mojave" },
    .{ .key = "10.15", .value = "Catalina" },
    .{ .key = "11", .value = "Big Sur" },
    .{ .key = "12", .value = "Monterey" },
    .{ .key = "13", .value = "Ventura" },
    .{ .key = "14", .value = "Sonoma" },
    .{ .key = "15", .value = "Sequoia" },
    .{ .key = "26", .value = "Tahoe" },
};

pub fn lookupMacosCodename(release: []const u8): []const u8 {
    for (pair of MACOS_CODENAMES) {
        if (startsWithIgnoreCase(release, pair.key)) {
            if (release.len == pair.key.len or release[pair.key.len] == '.') {
                return pair.value;
            }
        }
    }
    return "";
}

// ============================================================================
// Linux Distro -> Logofile Normalization
// ============================================================================

pub const DISTRO_LOGOS: []const StrPair = &.{
    .{ .key = "ubuntu", .value = "ubuntu" },
    .{ .key = "debian", .value = "debian" },
    .{ .key = "fedora", .value = "fedora" },
    .{ .key = "centos", .value = "centos" },
    .{ .key = "rhel", .value = "redhat" },
    .{ .key = "redhat", .value = "redhat" },
    .{ .key = "rocky", .value = "rocky" },
    .{ .key = "almalinux", .value = "almalinux" },
    .{ .key = "arch", .value = "arch" },
    .{ .key = "manjaro", .value = "manjaro" },
    .{ .key = "endeavouros", .value = "endeavouros" },
    .{ .key = "alpine", .value = "alpine" },
    .{ .key = "opensuse", .value = "opensuse" },
    .{ .key = "sles", .value = "suse" },
    .{ .key = "suse", .value = "suse" },
    .{ .key = "gentoo", .value = "gentoo" },
    .{ .key = "nixos", .value = "nixos" },
    .{ .key = "mint", .value = "linuxmint" },
    .{ .key = "linuxmint", .value = "linuxmint" },
    .{ .key = "pop", .value = "popos" },
    .{ .key = "kali", .value = "kali" },
    .{ .key = "raspbian", .value = "raspbian" },
    .{ .key = "amzn", .value = "amazon" },
    .{ .key = "oracle", .value = "oracle" },
    .{ .key = "void", .value = "void" },
    .{ .key = "slackware", .value = "slackware" },
    .{ .key = "elementary", .value = "elementary" },
    .{ .key = "zorin", .value = "zorin" },
    .{ .key = "garuda", .value = "garuda" },
    .{ .key = "cachyos", .value = "cachyos" },
    .{ .key = "bazzite", .value = "bazzite" },
    .{ .key = "clear-linux-os", .value = "clearlinux" },
    .{ .key = "mariner", .value = "mariner" },
    .{ .key = "azurelinux", .value = "azurelinux" },
    .{ .key = "freebsd", .value = "freebsd" },
    .{ .key = "openbsd", .value = "openbsd" },
    .{ .key = "netbsd", .value = "netbsd" },
    .{ .key = "darwin", .value = "darwin" },
    .{ .key = "windows", .value = "windows" },
};

pub fn lookupDistroLogo(distro_id: []const u8): []const u8 {
    for (pair of DISTRO_LOGOS) {
        if (containsIgnoreCase(distro_id, pair.key)) return pair.value;
    }
    return "linux";
}

// ============================================================================
// Windows Codepage & Build -> Marketing Version Mapping
// ============================================================================

pub const WINDOWS_CODEPAGES: []const IdNameEntry = &.{
    .{ .id = 437, .name = "IBM437" },
    .{ .id = 850, .name = "IBM850" },
    .{ .id = 852, .name = "IBM852" },
    .{ .id = 855, .name = "IBM855" },
    .{ .id = 857, .name = "IBM857" },
    .{ .id = 860, .name = "IBM860" },
    .{ .id = 861, .name = "IBM861" },
    .{ .id = 862, .name = "DOS-862" },
    .{ .id = 863, .name = "IBM863" },
    .{ .id = 865, .name = "IBM865" },
    .{ .id = 866, .name = "cp866" },
    .{ .id = 869, .name = "IBM869" },
    .{ .id = 874, .name = "windows-874" },
    .{ .id = 932, .name = "shift_jis" },
    .{ .id = 936, .name = "gb2312" },
    .{ .id = 949, .name = "ks_c_5601-1987" },
    .{ .id = 950, .name = "big5" },
    .{ .id = 1200, .name = "utf-16" },
    .{ .id = 1201, .name = "utf-16be" },
    .{ .id = 1250, .name = "windows-1250" },
    .{ .id = 1251, .name = "windows-1251" },
    .{ .id = 1252, .name = "windows-1252" },
    .{ .id = 1253, .name = "windows-1253" },
    .{ .id = 1254, .name = "windows-1254" },
    .{ .id = 1255, .name = "windows-1255" },
    .{ .id = 1256, .name = "windows-1256" },
    .{ .id = 1257, .name = "windows-1257" },
    .{ .id = 1258, .name = "windows-1258" },
    .{ .id = 20866, .name = "koi8-r" },
    .{ .id = 28591, .name = "iso-8859-1" },
    .{ .id = 28592, .name = "iso-8859-2" },
    .{ .id = 65000, .name = "utf-7" },
    .{ .id = 65001, .name = "utf-8" },
};

pub fn lookupWindowsCodepage(cp: u16): []const u8 {
    for (entry of WINDOWS_CODEPAGES) {
        if (entry.id == cp) return entry.name;
    }
    return "utf-8";
}

// ============================================================================
// PCI Vendor IDs (Common System, GPU, Network, Storage, Audio, USB)
// ============================================================================

pub const PCI_VENDORS: []const IdNameEntry = &.{
    .{ .id = 0x1000, .name = "Broadcom / LSI" },
    .{ .id = 0x1002, .name = "AMD/ATI" },
    .{ .id = 0x1013, .name = "Cirrus Logic" },
    .{ .id = 0x1014, .name = "IBM" },
    .{ .id = 0x1022, .name = "AMD" },
    .{ .id = 0x1028, .name = "Dell" },
    .{ .id = 0x102b, .name = "Matrox" },
    .{ .id = 0x103c, .name = "Hewlett-Packard" },
    .{ .id = 0x1043, .name = "ASUSTeK Computer Inc." },
    .{ .id = 0x104c, .name = "Texas Instruments" },
    .{ .id = 0x1050, .name = "Winbond" },
    .{ .id = 0x106b, .name = "Apple Inc." },
    .{ .id = 0x10de, .name = "NVIDIA Corporation" },
    .{ .id = 0x10ec, .name = "Realtek Semiconductor Co., Ltd." },
    .{ .id = 0x1102, .name = "Creative Labs" },
    .{ .id = 0x1106, .name = "VIA Technologies" },
    .{ .id = 0x11ab, .name = "Marvell Technology Group Ltd." },
    .{ .id = 0x11c1, .name = "LSI Corporation" },
    .{ .id = 0x1217, .name = "O2 Micro" },
    .{ .id = 0x1234, .name = "QEMU / Bochs" },
    .{ .id = 0x126f, .name = "Silicon Motion, Inc." },
    .{ .id = 0x1344, .name = "Micron Technology Inc." },
    .{ .id = 0x1414, .name = "Microsoft Corporation" },
    .{ .id = 0x144d, .name = "Samsung Electronics Co Ltd" },
    .{ .id = 0x1458, .name = "Gigabyte Technology Co., Ltd." },
    .{ .id = 0x1462, .name = "Micro-Star International Co., Ltd. [MSI]" },
    .{ .id = 0x14c3, .name = "MEDIATEK Corp." },
    .{ .id = 0x14e4, .name = "Broadcom Inc." },
    .{ .id = 0x15ad, .name = "VMware" },
    .{ .id = 0x15b3, .name = "Mellanox Technologies" },
    .{ .id = 0x15b7, .name = "Sandisk Corp / Western Digital" },
    .{ .id = 0x168c, .name = "Qualcomm Atheros" },
    .{ .id = 0x17aa, .name = "Lenovo" },
    .{ .id = 0x17cb, .name = "Qualcomm" },
    .{ .id = 0x1849, .name = "ASRock Incorporation" },
    .{ .id = 0x1912, .name = "Renesas Technology Corp." },
    .{ .id = 0x1969, .name = "Qualcomm Atheros" },
    .{ .id = 0x1987, .name = "Phison Electronics Corporation" },
    .{ .id = 0x1a03, .name = "ASPEED Technology, Inc." },
    .{ .id = 0x1af4, .name = "Red Hat, Inc. (VirtIO)" },
    .{ .id = 0x1b21, .name = "ASMedia Technology Inc." },
    .{ .id = 0x1b36, .name = "Red Hat, Inc. (QEMU)" },
    .{ .id = 0x1c5c, .name = "SK hynix" },
    .{ .id = 0x1d0f, .name = "Amazon.com, Inc." },
    .{ .id = 0x1e0f, .name = "KIOXIA Corporation" },
    .{ .id = 0x1e49, .name = "Yangtze Memory Technologies Co., Ltd" },
    .{ .id = 0x2646, .name = "Kingston Technology Company, Inc." },
    .{ .id = 0x8086, .name = "Intel Corporation" },
    .{ .id = 0x80ee, .name = "InnoTek Systemberatung GmbH (VirtualBox)" },
    .{ .id = 0x9005, .name = "Adaptec" },
    .{ .id = 0xc0a9, .name = "Micron/Crucial Technology" },
};

pub fn lookupPciVendor(vendor_id: u16): []const u8 {
    for (entry of PCI_VENDORS) {
        if (entry.id == vendor_id) return entry.name;
    }
    return "";
}

// ============================================================================
// USB Vendor IDs & Device Class Names
// ============================================================================

pub const USB_VENDORS: []const IdNameEntry = &.{
    .{ .id = 0x0403, .name = "Future Technology Devices International, Ltd (FTDI)" },
    .{ .id = 0x045e, .name = "Microsoft Corp." },
    .{ .id = 0x046d, .name = "Logitech, Inc." },
    .{ .id = 0x0483, .name = "STMicroelectronics" },
    .{ .id = 0x04b4, .name = "Cypress Semiconductor Corp." },
    .{ .id = 0x04ca, .name = "Lite-On Technology Corp." },
    .{ .id = 0x04d8, .name = "Microchip Technology, Inc." },
    .{ .id = 0x04e8, .name = "Samsung Electronics Co., Ltd" },
    .{ .id = 0x04f2, .name = "Chicony Electronics Co., Ltd" },
    .{ .id = 0x054c, .name = "Sony Corp." },
    .{ .id = 0x05ac, .name = "Apple, Inc." },
    .{ .id = 0x0627, .name = "Adomax Technology Co., Ltd (QEMU)" },
    .{ .id = 0x0781, .name = "SanDisk Corp." },
    .{ .id = 0x0930, .name = "Toshiba Corp." },
    .{ .id = 0x0951, .name = "Kingston Technology" },
    .{ .id = 0x0a5c, .name = "Broadcom Corp." },
    .{ .id = 0x0b05, .name = "ASUSTek Computer, Inc." },
    .{ .id = 0x0bda, .name = "Realtek Semiconductor Corp." },
    .{ .id = 0x0cf3, .name = "Qualcomm Atheros Communications" },
    .{ .id = 0x0e8d, .name = "MediaTek Inc." },
    .{ .id = 0x1050, .name = "Yubico.com" },
    .{ .id = 0x10c4, .name = "Silicon Labs" },
    .{ .id = 0x12d1, .name = "Huawei Technologies Co., Ltd." },
    .{ .id = 0x13d3, .name = "IMC Networks" },
    .{ .id = 0x1532, .name = "Razer USA, Ltd" },
    .{ .id = 0x17ef, .name = "Lenovo" },
    .{ .id = 0x18d1, .name = "Google Inc." },
    .{ .id = 0x1a86, .name = "QinHeng Electronics (CH340)" },
    .{ .id = 0x1b1c, .name = "Corsair" },
    .{ .id = 0x1d6b, .name = "Linux Foundation" },
    .{ .id = 0x2109, .name = "VIA Labs, Inc." },
    .{ .id = 0x2341, .name = "Arduino SA" },
    .{ .id = 0x2e8a, .name = "Raspberry Pi" },
    .{ .id = 0x8087, .name = "Intel Corp." },
};

pub fn lookupUsbVendor(vendor_id: u16): []const u8 {
    for (entry of USB_VENDORS) {
        if (entry.id == vendor_id) return entry.name;
    }
    return "";
}

pub fn lookupUsbClassName(class_code: u8): []const u8 {
    return switch (class_code) {
        0x00 => "Interface",
        0x01 => "Audio",
        0x02 => "Communications",
        0x03 => "HID",
        0x05 => "Physical",
        0x06 => "Image",
        0x07 => "Printer",
        0x08 => "Mass Storage",
        0x09 => "Hub",
        0x0a => "CDC-Data",
        0x0b => "Smart Card",
        0x0d => "Content Security",
        0x0e => "Video",
        0x0f => "Personal Healthcare",
        0x10 => "Audio/Video",
        0x11 => "Billboard",
        0xdc => "Diagnostic",
        0xe0 => "Wireless",
        0xef => "Miscellaneous",
        0xfe => "Application Specific",
        0xff => "Vendor Specific",
        else => "Other",
    };
}

// ============================================================================
// Virtual Machine / Hypervisor Signatures (mirrors system.js VM detection)
// ============================================================================

pub const VM_SIGNATURES: []const StrPair = &.{
    .{ .key = "vmware", .value = "VMware" },
    .{ .key = "virtualbox", .value = "VirtualBox" },
    .{ .key = "innotek", .value = "VirtualBox" },
    .{ .key = "qemu", .value = "QEMU/KVM" },
    .{ .key = "kvm", .value = "KVM" },
    .{ .key = "bochs", .value = "Bochs" },
    .{ .key = "xen", .value = "Xen" },
    .{ .key = "hyper-v", .value = "Hyper-V" },
    .{ .key = "microsoft corporation", .value = "Hyper-V" },
    .{ .key = "parallels", .value = "Parallels" },
    .{ .key = "bhyve", .value = "bhyve" },
    .{ .key = "openstack", .value = "OpenStack" },
    .{ .key = "amazon ec2", .value = "AWS EC2" },
    .{ .key = "google compute engine", .value = "Google Compute Engine" },
    .{ .key = "alibaba cloud", .value = "Alibaba Cloud" },
    .{ .key = "digitalocean", .value = "DigitalOcean" },
    .{ .key = "hetzner", .value = "Hetzner Cloud" },
    .{ .key = "ovirt", .value = "oVirt" },
    .{ .key = "proxmox", .value = "Proxmox" },
    .{ .key = "nutanix", .value = "Nutanix" },
    .{ .key = "vultr", .value = "Vultr" },
    .{ .key = "oracle cloud", .value = "Oracle Cloud" },
};

pub fn detectVirtualHost(text: []const u8): []const u8 {
    for (pair of VM_SIGNATURES) {
        if (containsIgnoreCase(text, pair.key)) return pair.value;
    }
    return "";
}

// ============================================================================
// Legacy Raspberry Pi 4-hex-digit revision table
// ============================================================================

pub const LEGACY_RPI_REVISIONS: []const LegacyRpiEntry = &.{
    .{ .code = "0002", .model = "Raspberry Pi Model B", .revision = "1.0", .memory_mb = 256, .manufacturer = "Egoman" },
    .{ .code = "0003", .model = "Raspberry Pi Model B", .revision = "1.0", .memory_mb = 256, .manufacturer = "Egoman" },
    .{ .code = "0004", .model = "Raspberry Pi Model B", .revision = "2.0", .memory_mb = 256, .manufacturer = "Sony UK" },
    .{ .code = "0005", .model = "Raspberry Pi Model B", .revision = "2.0", .memory_mb = 256, .manufacturer = "Qisda" },
    .{ .code = "0006", .model = "Raspberry Pi Model B", .revision = "2.0", .memory_mb = 256, .manufacturer = "Egoman" },
    .{ .code = "0007", .model = "Raspberry Pi Model A", .revision = "2.0", .memory_mb = 256, .manufacturer = "Egoman" },
    .{ .code = "0008", .model = "Raspberry Pi Model A", .revision = "2.0", .memory_mb = 256, .manufacturer = "Sony UK" },
    .{ .code = "0009", .model = "Raspberry Pi Model A", .revision = "2.0", .memory_mb = 256, .manufacturer = "Qisda" },
    .{ .code = "000d", .model = "Raspberry Pi Model B", .revision = "2.0", .memory_mb = 512, .manufacturer = "Egoman" },
    .{ .code = "000e", .model = "Raspberry Pi Model B", .revision = "2.0", .memory_mb = 512, .manufacturer = "Sony UK" },
    .{ .code = "000f", .model = "Raspberry Pi Model B", .revision = "2.0", .memory_mb = 512, .manufacturer = "Egoman" },
    .{ .code = "0010", .model = "Raspberry Pi Model B+", .revision = "1.2", .memory_mb = 512, .manufacturer = "Sony UK" },
    .{ .code = "0011", .model = "Raspberry Pi Compute Module 1", .revision = "1.0", .memory_mb = 512, .manufacturer = "Sony UK" },
    .{ .code = "0012", .model = "Raspberry Pi Model A+", .revision = "1.1", .memory_mb = 256, .manufacturer = "Sony UK" },
    .{ .code = "0013", .model = "Raspberry Pi Model B+", .revision = "1.2", .memory_mb = 512, .manufacturer = "Embest" },
    .{ .code = "0014", .model = "Raspberry Pi Compute Module 1", .revision = "1.0", .memory_mb = 512, .manufacturer = "Embest" },
    .{ .code = "0015", .model = "Raspberry Pi Model A+", .revision = "1.1", .memory_mb = 256, .manufacturer = "Embest" },
};

pub fn lookupLegacyRpi(code: []const u8): LegacyRpiEntry? {
    for (entry of LEGACY_RPI_REVISIONS) {
        if (eqlIgnoreCase(entry.code, code)) return entry;
    }
    return null;
}

// ============================================================================
// DMI Memory Form Factor & Type Lookup (SMBIOS Table 17)
// ============================================================================

pub fn lookupMemoryFormFactor(code: u16): []const u8 {
    return switch (code) {
        1 => "Other",
        2 => "Unknown",
        3 => "SIMM",
        4 => "SIP",
        5 => "Chip",
        6 => "DIP",
        7 => "ZIP",
        8 => "Proprietary Card",
        9 => "DIMM",
        10 => "TSOP",
        11 => "Row of chips",
        12 => "RIMM",
        13 => "SODIMM",
        14 => "SRIMM",
        15 => "FB-DIMM",
        16 => "Die",
        else => "Unknown",
    };
}

pub fn lookupMemoryType(code: u16): []const u8 {
    return switch (code) {
        0x01 => "Other",
        0x02 => "Unknown",
        0x03 => "DRAM",
        0x04 => "EDRAM",
        0x05 => "VRAM",
        0x06 => "SRAM",
        0x07 => "RAM",
        0x08 => "ROM",
        0x09 => "FLASH",
        0x0a => "EEPROM",
        0x0b => "FEPROM",
        0x0c => "EPROM",
        0x0d => "CDRAM",
        0x0e => "3DRAM",
        0x0f => "SDRAM",
        0x10 => "SGRAM",
        0x11 => "RDRAM",
        0x12 => "DDR",
        0x13 => "DDR2",
        0x14 => "DDR2 FB-DIMM",
        0x18 => "DDR3",
        0x19 => "FBD2",
        0x1a => "DDR4",
        0x1b => "LPDDR",
        0x1c => "LPDDR2",
        0x1d => "LPDDR3",
        0x1e => "LPDDR4",
        0x1f => "Logical non-volatile device",
        0x20 => "HBM",
        0x21 => "HBM2",
        0x22 => "DDR5",
        0x23 => "LPDDR5",
        0x24 => "HBM3",
        else => "Unknown",
    };
}

/// Maps Windows `SMBIOSMemoryType` numeric code string to DDR generation name.
pub fn lookupWinMemoryType(code_str: []const u8): []const u8 {
    const code = toU16(code_str, 0);
    return lookupMemoryType(code);
}
