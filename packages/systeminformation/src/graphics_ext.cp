// Extended graphics utilities: Windows video connector types, GPU vendor normalization,
// Apple Metal version lookup, `nvidia-smi` XML parser, and Linux `amdgpu` sysfs telemetry.
// Ported from systeminformation/lib/graphics.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toU16,
    toU32,
    toU64,
    toFloat,
    roundTo,
} from "./util.cp";
import { GraphicsControllerData } from "./graphics.cp";

// ============================================================================
// Windows WMI VideoOutputTechnology Connector Type Lookup (mirrors `videoTypes`)
// ============================================================================

pub fn lookupVideoOutputType(code: i32): []const u8 {
    return switch (code) {
        -2 => "UNINITIALIZED",
        -1 => "OTHER",
        0 => "HD15 (VGA)",
        1 => "SVIDEO",
        2 => "COMPOSITE_VIDEO",
        3 => "COMPONENT_VIDEO",
        4 => "DVI",
        5 => "HDMI",
        6 => "LVDS",
        8 => "D_JPN",
        9 => "SDI",
        10 => "DISPLAYPORT_EXTERNAL",
        11 => "DISPLAYPORT_EMBEDDED",
        12 => "UDI_EXTERNAL",
        13 => "UDI_EMBEDDED",
        14 => "SDTVDONGLE",
        15 => "MIRACAST",
        16 => "INDIRECT_WIRED",
        else => "INTERNAL",
    };
}

// ============================================================================
// GPU Vendor Normalization & Apple Metal Version Decoder
// ============================================================================

/// Normalizes a GPU vendor name from a model string (mirrors `getVendorFromModel`).
pub fn getGpuVendorFromModel(model: []const u8): []const u8 {
    if (containsIgnoreCase(model, "NVIDIA") or containsIgnoreCase(model, "GeForce") or
        containsIgnoreCase(model, "Quadro") or containsIgnoreCase(model, "Tesla") or
        containsIgnoreCase(model, "RTX ") or containsIgnoreCase(model, "GTX "))
    {
        return "NVIDIA";
    }
    if (containsIgnoreCase(model, "AMD") or containsIgnoreCase(model, "Radeon") or
        containsIgnoreCase(model, "ATI") or containsIgnoreCase(model, "FirePro") or
        containsIgnoreCase(model, "Instinct"))
    {
        return "AMD";
    }
    if (containsIgnoreCase(model, "Intel") or containsIgnoreCase(model, "UHD Graphics") or
        containsIgnoreCase(model, "Iris") or containsIgnoreCase(model, "Arc "))
    {
        return "Intel";
    }
    if (containsIgnoreCase(model, "Apple")) return "Apple";
    if (containsIgnoreCase(model, "VMware")) return "VMware";
    if (containsIgnoreCase(model, "Virtio") or containsIgnoreCase(model, "VirtIO")) return "Red Hat";
    if (containsIgnoreCase(model, "Matrox")) return "Matrox";
    if (containsIgnoreCase(model, "ASPEED")) return "ASPEED";
    if (containsIgnoreCase(model, "Qualcomm") or containsIgnoreCase(model, "Adreno")) return "Qualcomm";
    if (containsIgnoreCase(model, "ARM") or containsIgnoreCase(model, "Mali")) return "ARM";
    return "";
}

/// Maps 4-hex-digit PCI vendor ID string to canonical GPU vendor name (mirrors `getVendorFromId`).
pub fn getGpuVendorFromId(id_hex: []const u8): []const u8 {
    const clean = std.mem.trimStart(u8, trimSpaces(id_hex), "0xX");
    if (eqlIgnoreCase(clean, "10de")) return "NVIDIA";
    if (eqlIgnoreCase(clean, "1002") or eqlIgnoreCase(clean, "1022")) return "AMD";
    if (eqlIgnoreCase(clean, "8086")) return "Intel";
    if (eqlIgnoreCase(clean, "106b")) return "Apple";
    if (eqlIgnoreCase(clean, "15ad")) return "VMware";
    if (eqlIgnoreCase(clean, "1af4")) return "Red Hat";
    if (eqlIgnoreCase(clean, "102b")) return "Matrox";
    if (eqlIgnoreCase(clean, "1a03")) return "ASPEED";
    if (eqlIgnoreCase(clean, "1414")) return "Microsoft";
    return "";
}

/// Maps macOS `spdisplays_metal` identifier to Metal API version string (mirrors `getMetalVersion`).
pub fn getMetalVersion(id: []const u8): []const u8 {
    if (eqlIgnoreCase(id, "spdisplays_metal3")) return "Metal 3";
    if (eqlIgnoreCase(id, "spdisplays_metal2") or eqlIgnoreCase(id, "spdisplays_metalfeaturesetfamily2")) return "Metal 2";
    if (eqlIgnoreCase(id, "spdisplays_metal") or eqlIgnoreCase(id, "spdisplays_metalfeaturesetfamily1")) return "Metal";
    if (containsIgnoreCase(id, "metal3")) return "Metal 3";
    if (containsIgnoreCase(id, "metal2")) return "Metal 2";
    if (containsIgnoreCase(id, "metal")) return "Metal";
    return "";
}

// ============================================================================
// `nvidia-smi -q -x` XML Telemetry Parser
// ============================================================================

fn extractXmlTagValue(xml: []const u8, tag: []const u8): []const u8 {
    let open_buf: [64]u8 = undefined;
    let close_buf: [64]u8 = undefined;
    const open_tag = std.fmt.bufPrint(&open_buf, "<{s}>", .{tag}) catch return "";
    const close_tag = std.fmt.bufPrint(&close_buf, "</{s}>", .{tag}) catch return "";

    const start_idx = std.mem.indexOf(u8, xml, open_tag) orelse return "";
    const val_start = start_idx + open_tag.len;
    const end_idx = std.mem.indexOf(u8, xml[val_start..], close_tag) orelse return "";
    return trimSpaces(xml[val_start .. val_start + end_idx]);
}

/// Parses a `<gpu>...</gpu>` XML section from `nvidia-smi -q -x` into `GraphicsControllerData`.
pub fn parseNvidiaSmiXmlGpu(gpu_xml: []const u8): GraphicsControllerData {
    let ctrl = GraphicsControllerData{};
    ctrl.vendor.set("NVIDIA Corporation");
    ctrl.vendor_id.set("0x10de");
    ctrl.bus.set("PCI");

    const name = extractXmlTagValue(gpu_xml, "product_name");
    if (name.len > 0) {
        ctrl.model.set(name);
        ctrl.name.set(name);
    }
    const bus_id = extractXmlTagValue(gpu_xml, "pci_bus_id");
    if (bus_id.len > 0) ctrl.bus_address.set(bus_id);

    const fb_total = extractXmlTagValue(gpu_xml, "total");
    if (fb_total.len > 0) ctrl.vram = toU64(fb_total, 0);

    const gpu_util = extractXmlTagValue(gpu_xml, "gpu_util");
    if (gpu_util.len > 0) ctrl.utilization_gpu = roundTo(toFloat(gpu_util, 0.0), 1);

    const mem_util = extractXmlTagValue(gpu_xml, "memory_util");
    if (mem_util.len > 0) ctrl.utilization_memory = roundTo(toFloat(mem_util, 0.0), 1);

    const temp = extractXmlTagValue(gpu_xml, "gpu_temp");
    if (temp.len > 0) ctrl.temperature_gpu = roundTo(toFloat(temp, -1.0), 1);

    const pwr = extractXmlTagValue(gpu_xml, "power_draw");
    if (pwr.len > 0) ctrl.power_draw = roundTo(toFloat(pwr, 0.0), 2);

    const gr_clk = extractXmlTagValue(gpu_xml, "graphics_clock");
    if (gr_clk.len > 0) ctrl.clock_core = toU32(gr_clk, 0);

    const mem_clk = extractXmlTagValue(gpu_xml, "mem_clock");
    if (mem_clk.len > 0) ctrl.clock_memory = toU32(mem_clk, 0);

    return ctrl;
}
