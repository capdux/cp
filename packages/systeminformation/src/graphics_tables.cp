// PCI GPU device ID database, `nvidia-smi` telemetry parser, `xrandr` parser,
// and macOS `SPDisplaysDataType` parser.
// Ported from systeminformation/lib/graphics.js.
const std = @import("std");
import {
    SmallStr,
    MedStr,
    getValue,
    parseCsvLine,
    splitWhitespace,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    startsWithIgnoreCase,
    toInt,
    toU16,
    toU32,
    toU64,
    toFloat,
    roundTo,
} from "./util.cp";
import { GraphicsControllerData, GraphicsDisplayData, GraphicsData } from "./graphics.cp";

// ============================================================================
// PCI GPU Device ID Lookup Table (NVIDIA, AMD, Intel, VirtIO, VMware, ASPEED)
// ============================================================================

pub struct PciGpuEntry {
    pub vendor_id: u16,
    pub device_id: u16,
    pub model: []const u8,
    pub default_vram_mb: u32,
}

pub const PCI_GPU_DEVICES: []const PciGpuEntry = &.{
    // NVIDIA GeForce RTX 20 / 30 / 40 / 50 & Data Center
    .{ .vendor_id = 0x10de, .device_id = 0x1e04, .model = "GeForce RTX 2080 Ti", .default_vram_mb = 11264 },
    .{ .vendor_id = 0x10de, .device_id = 0x1e84, .model = "GeForce RTX 2070 Super", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x10de, .device_id = 0x1f08, .model = "GeForce RTX 2060", .default_vram_mb = 6144 },
    .{ .vendor_id = 0x10de, .device_id = 0x2204, .model = "GeForce RTX 3090", .default_vram_mb = 24576 },
    .{ .vendor_id = 0x10de, .device_id = 0x2206, .model = "GeForce RTX 3080", .default_vram_mb = 10240 },
    .{ .vendor_id = 0x10de, .device_id = 0x2208, .model = "GeForce RTX 3080 Ti", .default_vram_mb = 12288 },
    .{ .vendor_id = 0x10de, .device_id = 0x2484, .model = "GeForce RTX 3070", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x10de, .device_id = 0x2489, .model = "GeForce RTX 3060 Ti", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x10de, .device_id = 0x2504, .model = "GeForce RTX 3060", .default_vram_mb = 12288 },
    .{ .vendor_id = 0x10de, .device_id = 0x2684, .model = "GeForce RTX 4090", .default_vram_mb = 24576 },
    .{ .vendor_id = 0x10de, .device_id = 0x2704, .model = "GeForce RTX 4080", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x10de, .device_id = 0x2702, .model = "GeForce RTX 4080 Super", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x10de, .device_id = 0x2782, .model = "GeForce RTX 4070 Ti", .default_vram_mb = 12288 },
    .{ .vendor_id = 0x10de, .device_id = 0x2786, .model = "GeForce RTX 4070", .default_vram_mb = 12288 },
    .{ .vendor_id = 0x10de, .device_id = 0x2803, .model = "GeForce RTX 4060 Ti", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x10de, .device_id = 0x2882, .model = "GeForce RTX 4060", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x10de, .device_id = 0x2b85, .model = "GeForce RTX 5090", .default_vram_mb = 32768 },
    .{ .vendor_id = 0x10de, .device_id = 0x2c02, .model = "GeForce RTX 5080", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x10de, .device_id = 0x1db4, .model = "Tesla V100 PCIe 16GB", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x10de, .device_id = 0x1eb8, .model = "Tesla T4", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x10de, .device_id = 0x20b0, .model = "A100 SXM4 40GB", .default_vram_mb = 40960 },
    .{ .vendor_id = 0x10de, .device_id = 0x20b2, .model = "A100 SXM4 80GB", .default_vram_mb = 81920 },
    .{ .vendor_id = 0x10de, .device_id = 0x20b5, .model = "A100 PCIe 80GB", .default_vram_mb = 81920 },
    .{ .vendor_id = 0x10de, .device_id = 0x2236, .model = "A10G", .default_vram_mb = 24576 },
    .{ .vendor_id = 0x10de, .device_id = 0x2330, .model = "H100 SXM5 80GB", .default_vram_mb = 81920 },
    .{ .vendor_id = 0x10de, .device_id = 0x2331, .model = "H100 PCIe 80GB", .default_vram_mb = 81920 },
    .{ .vendor_id = 0x10de, .device_id = 0x2335, .model = "H200 SXM 141GB", .default_vram_mb = 144384 },
    .{ .vendor_id = 0x10de, .device_id = 0x26b9, .model = "L40S", .default_vram_mb = 49152 },
    .{ .vendor_id = 0x10de, .device_id = 0x27b8, .model = "L4", .default_vram_mb = 24576 },
    .{ .vendor_id = 0x10de, .device_id = 0x2901, .model = "B200 SXM 192GB", .default_vram_mb = 196608 },
    // AMD Radeon RX & Instinct
    .{ .vendor_id = 0x1002, .device_id = 0x731f, .model = "Radeon RX 5700 XT", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x1002, .device_id = 0x73bf, .model = "Radeon RX 6800 / 6900 XT", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x1002, .device_id = 0x73df, .model = "Radeon RX 6700 XT", .default_vram_mb = 12288 },
    .{ .vendor_id = 0x1002, .device_id = 0x73ff, .model = "Radeon RX 6600 XT", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x1002, .device_id = 0x744c, .model = "Radeon RX 7900 XTX / XT", .default_vram_mb = 24576 },
    .{ .vendor_id = 0x1002, .device_id = 0x747e, .model = "Radeon RX 7800 XT / 7700 XT", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x1002, .device_id = 0x7480, .model = "Radeon RX 7600", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x1002, .device_id = 0x738c, .model = "Instinct MI100", .default_vram_mb = 32768 },
    .{ .vendor_id = 0x1002, .device_id = 0x7408, .model = "Instinct MI250X", .default_vram_mb = 131072 },
    .{ .vendor_id = 0x1002, .device_id = 0x74a1, .model = "Instinct MI300X", .default_vram_mb = 196608 },
    // Intel Integrated & Arc Discrete
    .{ .vendor_id = 0x8086, .device_id = 0x3e92, .model = "UHD Graphics 630", .default_vram_mb = 0 },
    .{ .vendor_id = 0x8086, .device_id = 0x9a49, .model = "Iris Xe Graphics", .default_vram_mb = 0 },
    .{ .vendor_id = 0x8086, .device_id = 0x4680, .model = "UHD Graphics 770", .default_vram_mb = 0 },
    .{ .vendor_id = 0x8086, .device_id = 0xa780, .model = "UHD Graphics 770 (Raptor Lake)", .default_vram_mb = 0 },
    .{ .vendor_id = 0x8086, .device_id = 0x56a0, .model = "Arc A770", .default_vram_mb = 16384 },
    .{ .vendor_id = 0x8086, .device_id = 0x56a1, .model = "Arc A750", .default_vram_mb = 8192 },
    .{ .vendor_id = 0x8086, .device_id = 0x56a5, .model = "Arc A380", .default_vram_mb = 6144 },
    .{ .vendor_id = 0x8086, .device_id = 0xe20b, .model = "Arc B580", .default_vram_mb = 12288 },
    // Virtual & Server BMC GPUs
    .{ .vendor_id = 0x1af4, .device_id = 0x1050, .model = "VirtIO GPU", .default_vram_mb = 0 },
    .{ .vendor_id = 0x15ad, .device_id = 0x0405, .model = "VMware SVGA II Adapter", .default_vram_mb = 128 },
    .{ .vendor_id = 0x1234, .device_id = 0x1111, .model = "QEMU Standard VGA (Bochs)", .default_vram_mb = 16 },
    .{ .vendor_id = 0x1a03, .device_id = 0x2000, .model = "ASPEED AST2500/2600 Graphics", .default_vram_mb = 64 },
    .{ .vendor_id = 0x102b, .device_id = 0x0536, .model = "Matrox G200eW3", .default_vram_mb = 16 },
};

/// Looks up a known PCI GPU model and default VRAM by PCI vendor & device IDs.
pub fn lookupPciGpu(vendor_id: u16, device_id: u16): PciGpuEntry? {
    for (entry of PCI_GPU_DEVICES) {
        if (entry.vendor_id == vendor_id and entry.device_id == device_id) return entry;
    }
    return null;
}

// ============================================================================
// `nvidia-smi` CSV Telemetry Parser
// ============================================================================

/// Parses `nvidia-smi --query-gpu=name,pci.bus_id,driver_version,memory.total,utilization.gpu,utilization.memory,temperature.gpu,power.draw,clocks.gr,clocks.mem --format=csv,noheader,nounits`
pub fn parseNvidiaSmiCsv(allocator: std.mem.Allocator, text: []const u8): ![]GraphicsControllerData {
    let list = std.ArrayListUnmanaged(GraphicsControllerData).empty;
    errdefer list.deinit(allocator);

    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const line = trimSpaces(raw);
        if (line.len == 0) continue;
        let fields: [12][]const u8 = undefined;
        const n = parseCsvLine(line, ',', &fields);
        if (n < 7) continue;

        let ctrl = GraphicsControllerData{};
        ctrl.vendor.set("NVIDIA Corporation");
        ctrl.vendor_id.set("0x10de");
        ctrl.bus.set("PCI");
        ctrl.model.set(fields[0]);
        ctrl.name.set(fields[0]);
        ctrl.bus_address.set(fields[1]);
        ctrl.driver_version.set(fields[2]);
        ctrl.vram = toU64(fields[3], 0);
        ctrl.utilization_gpu = roundTo(toFloat(fields[4], 0.0), 1);
        ctrl.utilization_memory = roundTo(toFloat(fields[5], 0.0), 1);
        ctrl.temperature_gpu = roundTo(toFloat(fields[6], -1.0), 1);
        if (n > 7) ctrl.power_draw = roundTo(toFloat(fields[7], 0.0), 2);
        if (n > 8) ctrl.clock_core = toU32(fields[8], 0);
        if (n > 9) ctrl.clock_memory = toU32(fields[9], 0);
        list.append(allocator, ctrl)?;
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// `xrandr` Multi-Display Output Parser
// ============================================================================

/// Parses `xrandr` connected display lines (`DP-1 connected primary 2560x1440+0+0 ... 597mm x 336mm`).
pub fn parseXrandrOutput(allocator: std.mem.Allocator, text: []const u8): ![]GraphicsDisplayData {
    let list = std.ArrayListUnmanaged(GraphicsDisplayData).empty;
    errdefer list.deinit(allocator);

    let current_idx: usize? = null;
    let it = std.mem.splitScalar(u8, text, '\n');
    while (raw := it.next()) {
        const trimmed = trimSpaces(raw);
        if (trimmed.len == 0) continue;

        // Indented mode line: "   2560x1440     59.95*+ 144.00"
        if (raw[0] == ' ' or raw[0] == '\t') {
            if (idx := current_idx) {
                if (std.mem.indexOfScalar(u8, trimmed, '*') != null) {
                    let toks: [12][]const u8 = undefined;
                    const n = splitWhitespace(trimmed, &toks);
                    let ti: usize = 1;
                    while (ti < n) : (ti += 1) {
                        if (std.mem.indexOfScalar(u8, toks[ti], '*') != null) {
                            list.items[idx].current_refresh_rate = roundTo(toFloat(toks[ti], 0.0), 2);
                            break;
                        }
                    }
                }
            }
            continue;
        }

        if (std.mem.indexOf(u8, trimmed, " connected") != null) {
            let toks: [12][]const u8 = undefined;
            const n = splitWhitespace(trimmed, &toks);
            if (n < 2) continue;

            let disp = GraphicsDisplayData{};
            disp.device_name.set(toks[0]);
            disp.connection.set(toks[0]);
            disp.builtin_display = startsWithIgnoreCase(toks[0], "eDP") or startsWithIgnoreCase(toks[0], "LVDS");

            let ti: usize = 2;
            while (ti < n) : (ti += 1) {
                const tok = toks[ti];
                if (eqlIgnoreCase(tok, "primary")) {
                    disp.main = true;
                } else if (std.mem.indexOfScalar(u8, tok, 'x') != null and std.mem.indexOfScalar(u8, tok, '+') != null) {
                    // Geometry: WxH+X+Y
                    if (xi := std.mem.indexOfScalar(u8, tok, 'x')) {
                        disp.current_res_x = toU32(tok[0..xi], 0);
                        disp.resolution_x = disp.current_res_x;
                        const after_x = tok[xi + 1 ..];
                        if (p1 := std.mem.indexOfScalar(u8, after_x, '+')) {
                            disp.current_res_y = toU32(after_x[0..p1], 0);
                            disp.resolution_y = disp.current_res_y;
                            const after_p1 = after_x[p1 + 1 ..];
                            if (p2 := std.mem.indexOfScalar(u8, after_p1, '+')) {
                                disp.position_x = toInt(after_p1[0..p2]);
                                disp.position_y = toInt(after_p1[p2 + 1 ..]);
                            }
                        }
                    }
                } else if (std.mem.endsWith(u8, tok, "mm") and ti + 2 < n and eqlIgnoreCase(toks[ti + 1], "x")) {
                    disp.size_x = toU32(tok, 0) / 10;
                    disp.size_y = toU32(toks[ti + 2], 0) / 10;
                }
            }
            list.append(allocator, disp)?;
            current_idx = list.items.len - 1;
        } else {
            current_idx = null;
        }
    }
    return list.toOwnedSlice(allocator);
}

// ============================================================================
// macOS `system_profiler SPDisplaysDataType` Parser
// ============================================================================

/// Parses macOS `system_profiler SPDisplaysDataType` output into `GraphicsControllerData`.
pub fn parseMacosDisplaysController(text: []const u8): GraphicsControllerData {
    let ctrl = GraphicsControllerData{};
    const chipset = getValue(text, "Chipset Model", ':', true, false);
    const vendor = getValue(text, "Vendor", ':', true, false);
    const bus = getValue(text, "Bus", ':', true, false);
    const vram_s = getValue(text, "VRAM", ':', true, true);

    if (chipset.len > 0) {
        ctrl.model.set(chipset);
        ctrl.name.set(chipset);
    }
    if (vendor.len > 0) {
        ctrl.vendor.set(vendor);
    } else if (containsIgnoreCase(chipset, "Apple")) {
        ctrl.vendor.set("Apple");
        ctrl.vram_dynamic = true;
    }
    if (bus.len > 0) ctrl.bus.set(bus);
    if (vram_s.len > 0) {
        const num = toU64(vram_s, 0);
        if (containsIgnoreCase(vram_s, "GB")) {
            ctrl.vram = num * 1024;
        } else {
            ctrl.vram = num;
        }
    }
    return ctrl;
}
