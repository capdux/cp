// PCI SIG Class / Subclass / Prog-IF codes and common PCI/USB device IDs
// used across graphics, network, storage, audio, and USB identification.
const std = @import("std");
import { eqlIgnoreCase } from "./util.cp";

pub struct PciClassEntry {
    pub base_class: u8,
    pub sub_class: u8,
    pub name: []const u8,
}

pub struct PciDeviceEntry {
    pub vendor_id: u16,
    pub device_id: u16,
    pub category: []const u8,
    pub name: []const u8,
}

// ============================================================================
// PCI SIG Base Class Names (0x00 .. 0x13, 0xff)
// ============================================================================

pub fn lookupPciBaseClass(base_class: u8): []const u8 {
    return switch (base_class) {
        0x00 => "Unclassified device",
        0x01 => "Mass storage controller",
        0x02 => "Network controller",
        0x03 => "Display controller",
        0x04 => "Multimedia controller",
        0x05 => "Memory controller",
        0x06 => "Bridge",
        0x07 => "Communication controller",
        0x08 => "Generic system peripheral",
        0x09 => "Input device controller",
        0x0a => "Docking station",
        0x0b => "Processor",
        0x0c => "Serial bus controller",
        0x0d => "Wireless controller",
        0x0e => "Intelligent controller",
        0x0f => "Satellite communications controller",
        0x10 => "Encryption controller",
        0x11 => "Signal processing controller",
        0x12 => "Processing accelerators",
        0x13 => "Non-Essential Instrumentation",
        0x40 => "Coprocessor",
        0xff => "Unassigned class",
        else => "Unknown",
    };
}

// ============================================================================
// PCI SIG Subclass Table
// ============================================================================

pub const PCI_SUBCLASSES: []const PciClassEntry = &.{
    // 0x01 Mass storage
    .{ .base_class = 0x01, .sub_class = 0x00, .name = "SCSI storage controller" },
    .{ .base_class = 0x01, .sub_class = 0x01, .name = "IDE interface" },
    .{ .base_class = 0x01, .sub_class = 0x02, .name = "Floppy disk controller" },
    .{ .base_class = 0x01, .sub_class = 0x03, .name = "IPI bus controller" },
    .{ .base_class = 0x01, .sub_class = 0x04, .name = "RAID bus controller" },
    .{ .base_class = 0x01, .sub_class = 0x05, .name = "ATA controller" },
    .{ .base_class = 0x01, .sub_class = 0x06, .name = "SATA controller" },
    .{ .base_class = 0x01, .sub_class = 0x07, .name = "Serial Attached SCSI controller" },
    .{ .base_class = 0x01, .sub_class = 0x08, .name = "Non-Volatile memory controller (NVMe)" },
    .{ .base_class = 0x01, .sub_class = 0x80, .name = "Mass storage controller" },
    // 0x02 Network
    .{ .base_class = 0x02, .sub_class = 0x00, .name = "Ethernet controller" },
    .{ .base_class = 0x02, .sub_class = 0x01, .name = "Token ring network controller" },
    .{ .base_class = 0x02, .sub_class = 0x02, .name = "FDDI network controller" },
    .{ .base_class = 0x02, .sub_class = 0x03, .name = "ATM network controller" },
    .{ .base_class = 0x02, .sub_class = 0x04, .name = "ISDN controller" },
    .{ .base_class = 0x02, .sub_class = 0x07, .name = "Infiniband controller" },
    .{ .base_class = 0x02, .sub_class = 0x08, .name = "Fabric controller" },
    .{ .base_class = 0x02, .sub_class = 0x80, .name = "Network controller" },
    // 0x03 Display
    .{ .base_class = 0x03, .sub_class = 0x00, .name = "VGA compatible controller" },
    .{ .base_class = 0x03, .sub_class = 0x01, .name = "XGA compatible controller" },
    .{ .base_class = 0x03, .sub_class = 0x02, .name = "3D controller" },
    .{ .base_class = 0x03, .sub_class = 0x80, .name = "Display controller" },
    // 0x04 Multimedia
    .{ .base_class = 0x04, .sub_class = 0x00, .name = "Multimedia video controller" },
    .{ .base_class = 0x04, .sub_class = 0x01, .name = "Multimedia audio controller" },
    .{ .base_class = 0x04, .sub_class = 0x02, .name = "Computer telephony device" },
    .{ .base_class = 0x04, .sub_class = 0x03, .name = "Audio device (HD Audio)" },
    .{ .base_class = 0x04, .sub_class = 0x80, .name = "Multimedia controller" },
    // 0x06 Bridge
    .{ .base_class = 0x06, .sub_class = 0x00, .name = "Host bridge" },
    .{ .base_class = 0x06, .sub_class = 0x01, .name = "ISA bridge" },
    .{ .base_class = 0x06, .sub_class = 0x04, .name = "PCI bridge" },
    .{ .base_class = 0x06, .sub_class = 0x07, .name = "CardBus bridge" },
    .{ .base_class = 0x06, .sub_class = 0x80, .name = "Bridge" },
    // 0x0c Serial bus
    .{ .base_class = 0x0c, .sub_class = 0x00, .name = "FireWire (IEEE 1394)" },
    .{ .base_class = 0x0c, .sub_class = 0x03, .name = "USB controller" },
    .{ .base_class = 0x0c, .sub_class = 0x04, .name = "Fibre Channel" },
    .{ .base_class = 0x0c, .sub_class = 0x05, .name = "SMBus" },
    .{ .base_class = 0x0c, .sub_class = 0x06, .name = "InfiniBand" },
    .{ .base_class = 0x0c, .sub_class = 0x07, .name = "IPMI Interface" },
    // 0x0d Wireless
    .{ .base_class = 0x0d, .sub_class = 0x11, .name = "Bluetooth" },
    .{ .base_class = 0x0d, .sub_class = 0x12, .name = "Broadband" },
    .{ .base_class = 0x0d, .sub_class = 0x20, .name = "802.1a controller" },
    .{ .base_class = 0x0d, .sub_class = 0x21, .name = "802.1b controller" },
    .{ .base_class = 0x0d, .sub_class = 0x80, .name = "Wireless controller" },
};

pub fn lookupPciSubclass(base_class: u8, sub_class: u8): []const u8 {
    for (entry of PCI_SUBCLASSES) {
        if (entry.base_class == base_class and entry.sub_class == sub_class) return entry.name;
    }
    return lookupPciBaseClass(base_class);
}

// ============================================================================
// Common Network, Storage, Audio & Virtualization PCI Device IDs
// ============================================================================

pub const COMMON_PCI_DEVICES: []const PciDeviceEntry = &.{
    // Intel NICs
    .{ .vendor_id = 0x8086, .device_id = 0x100e, .category = "network", .name = "82540EM Gigabit Ethernet Controller" },
    .{ .vendor_id = 0x8086, .device_id = 0x10d3, .category = "network", .name = "82574L Gigabit Network Connection" },
    .{ .vendor_id = 0x8086, .device_id = 0x10fb, .category = "network", .name = "82599ES 10-Gigabit SFI/SFP+ Network Connection" },
    .{ .vendor_id = 0x8086, .device_id = 0x1521, .category = "network", .name = "I350 Gigabit Network Connection" },
    .{ .vendor_id = 0x8086, .device_id = 0x1533, .category = "network", .name = "I210 Gigabit Network Connection" },
    .{ .vendor_id = 0x8086, .device_id = 0x1539, .category = "network", .name = "I211 Gigabit Network Connection" },
    .{ .vendor_id = 0x8086, .device_id = 0x1572, .category = "network", .name = "Ethernet Controller X710 for 10GbE SFP+" },
    .{ .vendor_id = 0x8086, .device_id = 0x1592, .category = "network", .name = "Ethernet Controller E810-C for QSFP" },
    .{ .vendor_id = 0x8086, .device_id = 0x1593, .category = "network", .name = "Ethernet Controller E810-XXV for SFP" },
    .{ .vendor_id = 0x8086, .device_id = 0x15b8, .category = "network", .name = "Ethernet Connection (2) I219-V" },
    .{ .vendor_id = 0x8086, .device_id = 0x15f3, .category = "network", .name = "Ethernet Controller I225-V" },
    .{ .vendor_id = 0x8086, .device_id = 0x125c, .category = "network", .name = "Ethernet Controller I226-V" },
    .{ .vendor_id = 0x8086, .device_id = 0x2723, .category = "wifi", .name = "Wi-Fi 6 AX200" },
    .{ .vendor_id = 0x8086, .device_id = 0x2725, .category = "wifi", .name = "Wi-Fi 6E AX210/AX1675" },
    .{ .vendor_id = 0x8086, .device_id = 0x272b, .category = "wifi", .name = "Wi-Fi 7 BE200" },
    // Realtek NICs
    .{ .vendor_id = 0x10ec, .device_id = 0x8136, .category = "network", .name = "RTL810xE PCI Express Fast Ethernet controller" },
    .{ .vendor_id = 0x10ec, .device_id = 0x8168, .category = "network", .name = "RTL8111/8168/8411 PCI Express Gigabit Ethernet Controller" },
    .{ .vendor_id = 0x10ec, .device_id = 0x8125, .category = "network", .name = "RTL8125 2.5GbE Controller" },
    .{ .vendor_id = 0x10ec, .device_id = 0x8126, .category = "network", .name = "RTL8126 5GbE Controller" },
    // Mellanox / NVIDIA ConnectX NICs
    .{ .vendor_id = 0x15b3, .device_id = 0x1013, .category = "network", .name = "MT27700 Family [ConnectX-4]" },
    .{ .vendor_id = 0x15b3, .device_id = 0x1015, .category = "network", .name = "MT27710 Family [ConnectX-4 Lx]" },
    .{ .vendor_id = 0x15b3, .device_id = 0x1017, .category = "network", .name = "MT27800 Family [ConnectX-5]" },
    .{ .vendor_id = 0x15b3, .device_id = 0x101b, .category = "network", .name = "MT28908 Family [ConnectX-6]" },
    .{ .vendor_id = 0x15b3, .device_id = 0x101d, .category = "network", .name = "MT2892 Family [ConnectX-6 Dx]" },
    .{ .vendor_id = 0x15b3, .device_id = 0x1021, .category = "network", .name = "MT2910 Family [ConnectX-7]" },
    // VirtIO & Cloud Virtual Devices
    .{ .vendor_id = 0x1af4, .device_id = 0x1000, .category = "network", .name = "Virtio network device" },
    .{ .vendor_id = 0x1af4, .device_id = 0x1001, .category = "storage", .name = "Virtio block device" },
    .{ .vendor_id = 0x1af4, .device_id = 0x1002, .category = "memory", .name = "Virtio memory balloon" },
    .{ .vendor_id = 0x1af4, .device_id = 0x1004, .category = "storage", .name = "Virtio SCSI" },
    .{ .vendor_id = 0x1af4, .device_id = 0x1041, .category = "network", .name = "Virtio 1.0 network device" },
    .{ .vendor_id = 0x1af4, .device_id = 0x1042, .category = "storage", .name = "Virtio 1.0 block device" },
    .{ .vendor_id = 0x1af4, .device_id = 0x1048, .category = "storage", .name = "Virtio 1.0 SCSI" },
    .{ .vendor_id = 0x1d0f, .device_id = 0xec20, .category = "network", .name = "Amazon Elastic Network Adapter (ENA)" },
    .{ .vendor_id = 0x1d0f, .device_id = 0x8061, .category = "storage", .name = "Amazon NVMe EBS Controller" },
    .{ .vendor_id = 0x15ad, .device_id = 0x07b0, .category = "network", .name = "VMware VMXNET3 Ethernet Controller" },
    .{ .vendor_id = 0x15ad, .device_id = 0x07c0, .category = "storage", .name = "VMware PVSCSI SCSI Controller" },
    // NVMe SSD Controllers
    .{ .vendor_id = 0x144d, .device_id = 0xa808, .category = "storage", .name = "Samsung NVMe SSD Controller SM981/PM981/PM983" },
    .{ .vendor_id = 0x144d, .device_id = 0xa80a, .category = "storage", .name = "Samsung NVMe SSD Controller PM9A1/PM9A3/980PRO" },
    .{ .vendor_id = 0x144d, .device_id = 0xa80c, .category = "storage", .name = "Samsung NVMe SSD Controller S4LV008 [Pascal / 990 PRO]" },
    .{ .vendor_id = 0x15b7, .device_id = 0x5006, .category = "storage", .name = "WD Black SN750 / PC SN730 NVMe SSD" },
    .{ .vendor_id = 0x15b7, .device_id = 0x5011, .category = "storage", .name = "WD Black SN850 NVMe SSD" },
    .{ .vendor_id = 0x15b7, .device_id = 0x5030, .category = "storage", .name = "WD Black SN850X NVMe SSD" },
    .{ .vendor_id = 0x1c5c, .device_id = 0x174a, .category = "storage", .name = "SK hynix Gold P31 / Platinum P41 NVMe SSD" },
    .{ .vendor_id = 0x1e0f, .device_id = 0x0001, .category = "storage", .name = "KIOXIA NVMe SSD Controller" },
};

pub fn lookupCommonPciDevice(vendor_id: u16, device_id: u16): PciDeviceEntry? {
    for (entry of COMMON_PCI_DEVICES) {
        if (entry.vendor_id == vendor_id and entry.device_id == device_id) return entry;
    }
    return null;
}
