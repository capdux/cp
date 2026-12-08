// VESA PnP 3-letter Monitor Manufacturer ID registry, VESA DMT / CTA-861
// display timing presets, aspect ratio classifier, and PPI/DPI calculator.
const std = @import("std");
import { eqlIgnoreCase, roundTo } from "./util.cp";

pub struct PnpMonitorVendor {
    pub id: []const u8,
    pub name: []const u8,
}

pub struct DisplayPreset {
    pub width: u32,
    pub height: u32,
    pub name: []const u8,
    pub aspect: []const u8,
}

// ============================================================================
// VESA UEFI/PnP Monitor Manufacturer IDs (3-letter ASCII codes from EDID bytes 8..9)
// ============================================================================

pub const PNP_MONITOR_VENDORS: []const PnpMonitorVendor = &.{
    .{ .id = "AAA", .name = "Avolites Ltd" },
    .{ .id = "ACI", .name = "Ancor Communications Inc (ASUS)" },
    .{ .id = "ACR", .name = "Acer Technologies" },
    .{ .id = "ACT", .name = "Applied Creative Technology" },
    .{ .id = "ADI", .name = "ADI Systems Inc" },
    .{ .id = "AEO", .name = "Aeo Display" },
    .{ .id = "AGX", .name = "Aegis Electronic Group" },
    .{ .id = "AJA", .name = "AJA Video Systems" },
    .{ .id = "AMW", .name = "AMW" },
    .{ .id = "AOC", .name = "AOC International" },
    .{ .id = "API", .name = "A Plus Info Corporation" },
    .{ .id = "APP", .name = "Apple Computer Inc" },
    .{ .id = "ART", .name = "Corion Industrial Corporation" },
    .{ .id = "AST", .name = "AST Research Inc" },
    .{ .id = "AUO", .name = "AU Optronics" },
    .{ .id = "AUS", .name = "ASUSTeK Computer Inc" },
    .{ .id = "AVO", .name = "Avocent Corporation" },
    .{ .id = "BMM", .name = "BMM" },
    .{ .id = "BNQ", .name = "BenQ Corporation" },
    .{ .id = "BOE", .name = "BOE Technology Group Co Ltd" },
    .{ .id = "CPL", .name = "Compal Electronics Inc" },
    .{ .id = "CPQ", .name = "Compaq Computer Corp" },
    .{ .id = "CMN", .name = "Chimei Innolux Corporation" },
    .{ .id = "CMO", .name = "Chi Mei Optoelectronics Corp" },
    .{ .id = "CRO", .name = "Extraordinary Technologies" },
    .{ .id = "CSO", .name = "California Institute of Technology" },
    .{ .id = "CTX", .name = "Chuntex Electronic Co Ltd" },
    .{ .id = "DEC", .name = "Digital Equipment Corporation" },
    .{ .id = "DEL", .name = "Dell Inc." },
    .{ .id = "DPC", .name = "Delta Electronics Inc" },
    .{ .id = "DWE", .name = "Daewoo Electronics Company Ltd" },
    .{ .id = "ECS", .name = "Elitegroup Computer Systems" },
    .{ .id = "EIZ", .name = "EIZO Corporation" },
    .{ .id = "ELO", .name = "Elo TouchSystems Inc" },
    .{ .id = "ENC", .name = "EIZO Nanao Corporation" },
    .{ .id = "EPI", .name = "Envision Peripherals Inc" },
    .{ .id = "FCM", .name = "Funai Electric Company" },
    .{ .id = "FUS", .name = "Fujitsu Siemens Computers" },
    .{ .id = "GBT", .name = "GIGA-BYTE TECHNOLOGY CO LTD" },
    .{ .id = "GGL", .name = "Google Inc." },
    .{ .id = "GSM", .name = "LG Electronics (GoldStar)" },
    .{ .id = "GWY", .name = "Gateway 2000" },
    .{ .id = "HEI", .name = "Hyundai Electronics Industries" },
    .{ .id = "HIQ", .name = "Kaohsiung Opto Electronics Americas" },
    .{ .id = "HIT", .name = "Hitachi Ltd" },
    .{ .id = "HKC", .name = "HKC Overseas Limited" },
    .{ .id = "HPN", .name = "HP Inc." },
    .{ .id = "HSD", .name = "HannStar Display Corp" },
    .{ .id = "HSL", .name = "Hansol Electronics" },
    .{ .id = "HTC", .name = "Hitachi Ltd" },
    .{ .id = "HWP", .name = "Hewlett-Packard" },
    .{ .id = "IBM", .name = "IBM Corporation" },
    .{ .id = "ICL", .name = "Fujitsu ICL" },
    .{ .id = "IFS", .name = "InFocus Systems Inc" },
    .{ .id = "IQT", .name = "IMAGEQUEST Co Ltd" },
    .{ .id = "IVM", .name = "Iiyama North America" },
    .{ .id = "JVC", .name = "JVC" },
    .{ .id = "KDS", .name = "Korea Data Systems Co Ltd" },
    .{ .id = "KFC", .name = "KFC Computek" },
    .{ .id = "KTC", .name = "Kingston Tech Corporation" },
    .{ .id = "LEN", .name = "Lenovo Group Limited" },
    .{ .id = "LGD", .name = "LG Display" },
    .{ .id = "LKM", .name = "ADLAS / AZALEA" },
    .{ .id = "LNK", .name = "LINK Technologies Inc" },
    .{ .id = "LPL", .name = "LG.Philips LCD" },
    .{ .id = "LTN", .name = "Lite-On Technology Corp" },
    .{ .id = "MAG", .name = "MAG InnoVision" },
    .{ .id = "MAX", .name = "Rogen Tech Distribution Inc" },
    .{ .id = "MEI", .name = "Panasonic Industry Company" },
    .{ .id = "MEL", .name = "Mitsubishi Electronics" },
    .{ .id = "MIR", .name = "miro Computer Products AG" },
    .{ .id = "MSI", .name = "Micro-Star International Co Ltd" },
    .{ .id = "MTC", .name = "MITAC" },
    .{ .id = "NAN", .name = "Nanao Corporation" },
    .{ .id = "NEC", .name = "NEC Corporation" },
    .{ .id = "NOK", .name = "Nokia Display Products" },
    .{ .id = "NVD", .name = "NVIDIA" },
    .{ .id = "NVT", .name = "Novatek Microelectronics Corp" },
    .{ .id = "OQI", .name = "Optiquest" },
    .{ .id = "PBN", .name = "Packard Bell" },
    .{ .id = "PCK", .name = "PCBANK21" },
    .{ .id = "PDC", .name = "Polaroid" },
    .{ .id = "PGS", .name = "Princeton Graphic Systems" },
    .{ .id = "PHL", .name = "Philips Consumer Electronics" },
    .{ .id = "PIO", .name = "Pioneer Electronic Corporation" },
    .{ .id = "PNR", .name = "Planar Systems Inc" },
    .{ .id = "PRT", .name = "Princeton" },
    .{ .id = "QDS", .name = "Quanta Display Inc" },
    .{ .id = "RAT", .name = "Rent-A-Tech" },
    .{ .id = "REN", .name = "Renesas Technology Corp" },
    .{ .id = "RTK", .name = "Realtek Semiconductor Corp" },
    .{ .id = "SAM", .name = "Samsung Electric Company" },
    .{ .id = "SAN", .name = "Sanyo Electric Co Ltd" },
    .{ .id = "SBT", .name = "Senseboard Technologies AB" },
    .{ .id = "SDC", .name = "Samsung Display Corp" },
    .{ .id = "SEC", .name = "Seiko Epson Corporation" },
    .{ .id = "SGI", .name = "Silicon Graphics Inc" },
    .{ .id = "SHP", .name = "Sharp Corporation" },
    .{ .id = "SII", .name = "Silicon Image Inc" },
    .{ .id = "SNI", .name = "Siemens Nixdorf" },
    .{ .id = "SNY", .name = "Sony Corporation" },
    .{ .id = "SPT", .name = "Sceptre Tech Inc" },
    .{ .id = "SRC", .name = "Shamrock Technology" },
    .{ .id = "STN", .name = "Samtron" },
    .{ .id = "STP", .name = "StreamPlay Ltd" },
    .{ .id = "SUN", .name = "Sun Microsystems" },
    .{ .id = "TAT", .name = "Tatung Co of America Inc" },
    .{ .id = "TCL", .name = "TCL Corporation" },
    .{ .id = "TOS", .name = "Toshiba Corporation" },
    .{ .id = "TRL", .name = "Royal Information Company" },
    .{ .id = "TSB", .name = "Toshiba America Info Systems" },
    .{ .id = "UNK", .name = "Unknown" },
    .{ .id = "VES", .name = "Vestel Elektronik" },
    .{ .id = "VIZ", .name = "VIZIO Inc" },
    .{ .id = "VSC", .name = "ViewSonic Corporation" },
    .{ .id = "WTC", .name = "Wen Technology" },
    .{ .id = "XMI", .name = "Xiaomi Corporation" },
    .{ .id = "ZCM", .name = "Zenith Data Systems" },
};

/// Looks up a monitor manufacturer name by 3-letter VESA PnP ID.
pub fn lookupPnpMonitorVendor(pnp_id: []const u8): []const u8 {
    for (v of PNP_MONITOR_VENDORS) {
        if (eqlIgnoreCase(v.id, pnp_id)) return v.name;
    }
    return "";
}

// ============================================================================
// Standard Display Resolution Presets & Geometry Helpers
// ============================================================================

pub const DISPLAY_PRESETS: []const DisplayPreset = &.{
    .{ .width = 1280, .height = 720, .name = "HD 720p", .aspect = "16:9" },
    .{ .width = 1280, .height = 800, .name = "WXGA", .aspect = "16:10" },
    .{ .width = 1366, .height = 768, .name = "FWXGA", .aspect = "16:9" },
    .{ .width = 1440, .height = 900, .name = "WXGA+", .aspect = "16:10" },
    .{ .width = 1600, .height = 900, .name = "HD+", .aspect = "16:9" },
    .{ .width = 1680, .height = 1050, .name = "WSXGA+", .aspect = "16:10" },
    .{ .width = 1920, .height = 1080, .name = "Full HD 1080p", .aspect = "16:9" },
    .{ .width = 1920, .height = 1200, .name = "WUXGA", .aspect = "16:10" },
    .{ .width = 2560, .height = 1080, .name = "UW-FHD", .aspect = "21:9" },
    .{ .width = 2560, .height = 1440, .name = "QHD 1440p", .aspect = "16:9" },
    .{ .width = 2560, .height = 1600, .name = "WQXGA", .aspect = "16:10" },
    .{ .width = 2880, .height = 1800, .name = "Retina 15", .aspect = "16:10" },
    .{ .width = 3024, .height = 1964, .name = "Liquid Retina XDR 14", .aspect = "16:10" },
    .{ .width = 3440, .height = 1440, .name = "UW-QHD", .aspect = "21:9" },
    .{ .width = 3456, .height = 2234, .name = "Liquid Retina XDR 16", .aspect = "16:10" },
    .{ .width = 3840, .height = 1080, .name = "DFHD", .aspect = "32:9" },
    .{ .width = 3840, .height = 1600, .name = "UW-QHD+", .aspect = "24:10" },
    .{ .width = 3840, .height = 2160, .name = "4K UHD", .aspect = "16:9" },
    .{ .width = 3840, .height = 2400, .name = "WQUXGA", .aspect = "16:10" },
    .{ .width = 4480, .height = 2520, .name = "4.5K Retina", .aspect = "16:9" },
    .{ .width = 5120, .height = 1440, .name = "DQHD", .aspect = "32:9" },
    .{ .width = 5120, .height = 2160, .name = "5K2K", .aspect = "21:9" },
    .{ .width = 5120, .height = 2880, .name = "5K Retina", .aspect = "16:9" },
    .{ .width = 6016, .height = 3384, .name = "6K Retina XDR", .aspect = "16:9" },
    .{ .width = 7680, .height = 4320, .name = "8K UHD", .aspect = "16:9" },
};

/// Looks up the marketing preset name for a pixel resolution (e.g. 3840x2160 -> `"4K UHD"`).
pub fn lookupDisplayPreset(width: u32, height: u32): DisplayPreset? {
    for (p of DISPLAY_PRESETS) {
        if (p.width == width and p.height == height) return p;
    }
    return null;
}

/// Computes diagonal screen size in inches given physical width/height in centimeters.
pub fn computeDisplayDiagonalInches(cm_x: u32, cm_y: u32): f64 {
    if (cm_x == 0 or cm_y == 0) return 0.0;
    const fx: f64 = @floatFromInt(cm_x);
    const fy: f64 = @floatFromInt(cm_y);
    const diag_cm = @sqrt(fx * fx + fy * fy);
    return roundTo(diag_cm / 2.54, 1);
}

/// Computes pixels-per-inch (PPI) given pixel resolution and physical dimensions in centimeters.
pub fn computeDisplayPpi(res_x: u32, res_y: u32, cm_x: u32, cm_y: u32): f64 {
    const diag_in = computeDisplayDiagonalInches(cm_x, cm_y);
    if (diag_in <= 0.0) return 0.0;
    const rx: f64 = @floatFromInt(res_x);
    const ry: f64 = @floatFromInt(res_y);
    return roundTo(@sqrt(rx * rx + ry * ry) / diag_in, 1);
}
