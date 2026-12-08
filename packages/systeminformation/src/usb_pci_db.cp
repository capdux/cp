// Extended USB Product ID database, USB speed decoder, and PCIe link bandwidth calculator.
const std = @import("std");
import { eqlIgnoreCase, roundTo } from "./util.cp";

pub struct UsbDeviceEntry {
    pub vendor_id: u16,
    pub product_id: u16,
    pub category: []const u8,
    pub name: []const u8,
}

pub const COMMON_USB_DEVICES: []const UsbDeviceEntry = &.{
    // Linux Foundation Root Hubs
    .{ .vendor_id = 0x1d6b, .product_id = 0x0001, .category = "Hub", .name = "1.1 root hub" },
    .{ .vendor_id = 0x1d6b, .product_id = 0x0002, .category = "Hub", .name = "2.0 root hub" },
    .{ .vendor_id = 0x1d6b, .product_id = 0x0003, .category = "Hub", .name = "3.0 root hub" },
    // Intel Bluetooth Adapters
    .{ .vendor_id = 0x8087, .product_id = 0x0025, .category = "Bluetooth", .name = "Wireless-AC 9260 Bluetooth Adapter" },
    .{ .vendor_id = 0x8087, .product_id = 0x0026, .category = "Bluetooth", .name = "AX201 Bluetooth" },
    .{ .vendor_id = 0x8087, .product_id = 0x0029, .category = "Bluetooth", .name = "AX200 Bluetooth" },
    .{ .vendor_id = 0x8087, .product_id = 0x0032, .category = "Bluetooth", .name = "AX210 Bluetooth" },
    .{ .vendor_id = 0x8087, .product_id = 0x0033, .category = "Bluetooth", .name = "AX211 Bluetooth" },
    .{ .vendor_id = 0x8087, .product_id = 0x0036, .category = "Bluetooth", .name = "BE200 Bluetooth" },
    .{ .vendor_id = 0x8087, .product_id = 0x0aaa, .category = "Bluetooth", .name = "Bluetooth 9460/9560 Jefferson Peak" },
    // Logitech Receivers, Mice, Keyboards, Webcams
    .{ .vendor_id = 0x046d, .product_id = 0xc52b, .category = "HID", .name = "Unifying Receiver" },
    .{ .vendor_id = 0x046d, .product_id = 0xc548, .category = "HID", .name = "Logi Bolt Receiver" },
    .{ .vendor_id = 0x046d, .product_id = 0xc539, .category = "HID", .name = "Lightspeed Receiver" },
    .{ .vendor_id = 0x046d, .product_id = 0x082d, .category = "Video", .name = "HD Pro Webcam C920" },
    .{ .vendor_id = 0x046d, .product_id = 0x085e, .category = "Video", .name = "BRIO Ultra HD Webcam" },
    .{ .vendor_id = 0x046d, .product_id = 0x0892, .category = "Video", .name = "C920 PRO HD Webcam" },
    .{ .vendor_id = 0x046d, .product_id = 0xc077, .category = "HID", .name = "M105 Optical Mouse" },
    .{ .vendor_id = 0x046d, .product_id = 0xc31c, .category = "HID", .name = "Keyboard K120" },
    // Apple Peripherals
    .{ .vendor_id = 0x05ac, .product_id = 0x024f, .category = "HID", .name = "Aluminum Keyboard (ANSI)" },
    .{ .vendor_id = 0x05ac, .product_id = 0x0267, .category = "HID", .name = "Magic Keyboard" },
    .{ .vendor_id = 0x05ac, .product_id = 0x0265, .category = "HID", .name = "Magic Trackpad 2" },
    .{ .vendor_id = 0x05ac, .product_id = 0x0269, .category = "HID", .name = "Magic Mouse 2" },
    .{ .vendor_id = 0x05ac, .product_id = 0x12a8, .category = "Mobile", .name = "iPhone" },
    .{ .vendor_id = 0x05ac, .product_id = 0x12ab, .category = "Mobile", .name = "iPad" },
    .{ .vendor_id = 0x05ac, .product_id = 0x110a, .category = "Audio", .name = "USB-C to 3.5mm Headphone Jack Adapter" },
    // Yubico Security Keys
    .{ .vendor_id = 0x1050, .product_id = 0x0407, .category = "Security", .name = "YubiKey 5 OTP+FIDO+CCID" },
    .{ .vendor_id = 0x1050, .product_id = 0x0402, .category = "Security", .name = "YubiKey FIDO" },
    .{ .vendor_id = 0x1050, .product_id = 0x0120, .category = "Security", .name = "Security Key by Yubico" },
    // USB-to-Serial / Embedded Debuggers
    .{ .vendor_id = 0x0403, .product_id = 0x6001, .category = "Serial", .name = "FT232 Serial (UART) IC" },
    .{ .vendor_id = 0x0403, .product_id = 0x6010, .category = "Serial", .name = "FT2232C/D/H Dual UART/FIFO IC" },
    .{ .vendor_id = 0x0403, .product_id = 0x6014, .category = "Serial", .name = "FT232H Single HS USB-UART/FIFO IC" },
    .{ .vendor_id = 0x0403, .product_id = 0x6015, .category = "Serial", .name = "Bridge(I2C/SPI/UART/FIFO)" },
    .{ .vendor_id = 0x10c4, .product_id = 0xea60, .category = "Serial", .name = "CP210x UART Bridge" },
    .{ .vendor_id = 0x1a86, .product_id = 0x7523, .category = "Serial", .name = "CH340 serial converter" },
    .{ .vendor_id = 0x1a86, .product_id = 0x55d4, .category = "Serial", .name = "USB Single Serial (CH9102)" },
    .{ .vendor_id = 0x0483, .product_id = 0x3748, .category = "Debugger", .name = "ST-LINK/V2" },
    .{ .vendor_id = 0x0483, .product_id = 0x374b, .category = "Debugger", .name = "ST-LINK/V2.1" },
    .{ .vendor_id = 0x0483, .product_id = 0x374e, .category = "Debugger", .name = "STLINK-V3" },
    .{ .vendor_id = 0x2e8a, .product_id = 0x0003, .category = "Microcontroller", .name = "Raspberry Pi RP2040 Boot" },
    .{ .vendor_id = 0x2e8a, .product_id = 0x000a, .category = "Microcontroller", .name = "Raspberry Pi Pico" },
    .{ .vendor_id = 0x2e8a, .product_id = 0x000c, .category = "Debugger", .name = "Raspberry Pi Debug Probe" },
    .{ .vendor_id = 0x2341, .product_id = 0x0043, .category = "Microcontroller", .name = "Arduino Uno Rev3" },
    // Realtek USB Ethernet & Wi-Fi Adapters
    .{ .vendor_id = 0x0bda, .product_id = 0x8152, .category = "Network", .name = "RTL8152 Fast Ethernet Adapter" },
    .{ .vendor_id = 0x0bda, .product_id = 0x8153, .category = "Network", .name = "RTL8153 Gigabit Ethernet Adapter" },
    .{ .vendor_id = 0x0bda, .product_id = 0x8156, .category = "Network", .name = "RTL8156 2.5GbE Adapter" },
    .{ .vendor_id = 0x0bda, .product_id = 0x8176, .category = "Wireless", .name = "RTL8188CUS 802.11n WLAN Adapter" },
    .{ .vendor_id = 0x0bda, .product_id = 0x8812, .category = "Wireless", .name = "RTL8812AU 802.11a/b/g/n/ac WLAN Adapter" },
    .{ .vendor_id = 0x0bda, .product_id = 0x5411, .category = "Hub", .name = "RTS5411 Hub" },
    .{ .vendor_id = 0x0bda, .product_id = 0x0411, .category = "Hub", .name = "Hub (USB 3.0)" },
    // Storage Bridges & Flash Drives
    .{ .vendor_id = 0x0781, .product_id = 0x5581, .category = "Storage", .name = "SanDisk Ultra" },
    .{ .vendor_id = 0x0781, .product_id = 0x5583, .category = "Storage", .name = "SanDisk Ultra Fit" },
    .{ .vendor_id = 0x0781, .product_id = 0x5591, .category = "Storage", .name = "SanDisk Ultra Flair" },
    .{ .vendor_id = 0x0951, .product_id = 0x1666, .category = "Storage", .name = "Kingston DataTraveler 100 G3" },
    .{ .vendor_id = 0x04e8, .product_id = 0x61f5, .category = "Storage", .name = "Samsung Portable SSD T5" },
    .{ .vendor_id = 0x04e8, .product_id = 0x4001, .category = "Storage", .name = "Samsung Portable SSD T7" },
    // QEMU Virtual USB Devices
    .{ .vendor_id = 0x0627, .product_id = 0x0001, .category = "HID", .name = "QEMU USB Tablet" },
    // Google Android / Pixel
    .{ .vendor_id = 0x18d1, .product_id = 0x4ee7, .category = "Mobile", .name = "Google Nexus/Pixel (ADB)" },
    .{ .vendor_id = 0x18d1, .product_id = 0x4ee0, .category = "Mobile", .name = "Google Nexus/Pixel (Fastboot)" },
};

/// Looks up a common USB device by vendor ID and product ID.
pub fn lookupCommonUsbDevice(vendor_id: u16, product_id: u16): UsbDeviceEntry? {
    for (entry of COMMON_USB_DEVICES) {
        if (entry.vendor_id == vendor_id and entry.product_id == product_id) return entry;
    }
    return null;
}

// ============================================================================
// USB Speed & PCIe Link Bandwidth Decoders
// ============================================================================

/// Maps Linux sysfs `/sys/bus/usb/devices/*/speed` (Mbps) to human-readable USB generation.
pub fn decodeUsbSpeedSpec(mbps: u32): []const u8 {
    return switch (mbps) {
        1, 2 => "USB 1.0 Low-Speed (1.5 Mbps)",
        12 => "USB 1.1 Full-Speed (12 Mbps)",
        480 => "USB 2.0 High-Speed (480 Mbps)",
        5000 => "USB 3.0 / 3.2 Gen 1 SuperSpeed (5 Gbps)",
        10000 => "USB 3.1 / 3.2 Gen 2 SuperSpeed+ (10 Gbps)",
        20000 => "USB 3.2 Gen 2x2 / USB4 (20 Gbps)",
        40000 => "USB4 Gen 3x2 / Thunderbolt 3/4 (40 Gbps)",
        80000 => "USB4 Version 2.0 (80 Gbps)",
        else => "USB",
    };
}

/// Computes unidirectional PCIe link bandwidth in GB/s given generation (1..6) and lane width (1..16).
pub fn computePcieBandwidthGBps(gen: u8, lanes: u8): f64 {
    const per_lane: f64 = switch (gen) {
        1 => 0.25,
        2 => 0.50,
        3 => 0.985,
        4 => 1.969,
        5 => 3.938,
        6 => 7.563,
        else => 0.0,
    };
    return roundTo(per_lane * @as(f64, @floatFromInt(lanes)), 2);
}

/// Parses a Linux sysfs PCIe `current_link_speed` string (e.g. `"16.0 GT/s PCIe"`) into PCIe generation number (1..6).
pub fn parsePcieGenFromSpeed(speed_str: []const u8): u8 {
    if (std.mem.startsWith(u8, speed_str, "2.5")) return 1;
    if (std.mem.startsWith(u8, speed_str, "5.0") or std.mem.startsWith(u8, speed_str, "5 ")) return 2;
    if (std.mem.startsWith(u8, speed_str, "8.0") or std.mem.startsWith(u8, speed_str, "8 ")) return 3;
    if (std.mem.startsWith(u8, speed_str, "16.0") or std.mem.startsWith(u8, speed_str, "16 ")) return 4;
    if (std.mem.startsWith(u8, speed_str, "32.0") or std.mem.startsWith(u8, speed_str, "32 ")) return 5;
    if (std.mem.startsWith(u8, speed_str, "64.0") or std.mem.startsWith(u8, speed_str, "64 ")) return 6;
    return 0;
}
