// Complete Raspberry Pi hardware revision decoder & VideoCore GPU lookup.
// Ported from systeminformation/lib/util.js (`decodePiCpuinfo`, `getRpiGpu`).
const std = @import("std");
import {
    SmallStr,
    getValue,
    trimSpaces,
    eqlIgnoreCase,
    containsIgnoreCase,
    parseHexU32,
} from "./util.cp";

pub struct RpiRevisionSpec {
    pub code: []const u8,
    pub model: []const u8,
    pub revision: []const u8,
    pub memory_mb: u32,
    pub manufacturer: []const u8,
    pub processor: []const u8,
    pub gpu: []const u8,
}

/// Comprehensive Raspberry Pi revision table (old 4-digit & modern 6-digit codes).
pub const RPI_REVISIONS: []const RpiRevisionSpec = &.{
    .{ .code = "0002", .model = "B", .revision = "1.0", .memory_mb = 256, .manufacturer = "Egoman", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0003", .model = "B", .revision = "1.0", .memory_mb = 256, .manufacturer = "Egoman", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0004", .model = "B", .revision = "2.0", .memory_mb = 256, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0005", .model = "B", .revision = "2.0", .memory_mb = 256, .manufacturer = "Qisda", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0006", .model = "B", .revision = "2.0", .memory_mb = 256, .manufacturer = "Egoman", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0007", .model = "A", .revision = "2.0", .memory_mb = 256, .manufacturer = "Egoman", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0008", .model = "A", .revision = "2.0", .memory_mb = 256, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0009", .model = "A", .revision = "2.0", .memory_mb = 256, .manufacturer = "Qisda", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "000d", .model = "B", .revision = "2.0", .memory_mb = 512, .manufacturer = "Egoman", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "000e", .model = "B", .revision = "2.0", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "000f", .model = "B", .revision = "2.0", .memory_mb = 512, .manufacturer = "Egoman", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0010", .model = "B+", .revision = "1.2", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0011", .model = "CM1", .revision = "1.0", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0012", .model = "A+", .revision = "1.1", .memory_mb = 256, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0013", .model = "B+", .revision = "1.2", .memory_mb = 512, .manufacturer = "Embest", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0014", .model = "CM1", .revision = "1.0", .memory_mb = 512, .manufacturer = "Embest", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "0015", .model = "A+", .revision = "1.1", .memory_mb = 512, .manufacturer = "Embest", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "900021", .model = "A+", .revision = "1.1", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "900032", .model = "B+", .revision = "1.2", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "900092", .model = "Zero", .revision = "1.2", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "900093", .model = "Zero", .revision = "1.3", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "9000c1", .model = "Zero W", .revision = "1.1", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2835", .gpu = "VideoCore IV" },
    .{ .code = "9020e0", .model = "3A+", .revision = "1.0", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2837", .gpu = "VideoCore IV" },
    .{ .code = "902120", .model = "Zero 2 W", .revision = "1.0", .memory_mb = 512, .manufacturer = "Sony UK", .processor = "BCM2837", .gpu = "VideoCore IV" },
    .{ .code = "a01040", .model = "2B", .revision = "1.0", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2836", .gpu = "VideoCore IV" },
    .{ .code = "a01041", .model = "2B", .revision = "1.1", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2836", .gpu = "VideoCore IV" },
    .{ .code = "a02082", .model = "3B", .revision = "1.2", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2837", .gpu = "VideoCore IV" },
    .{ .code = "a020a0", .model = "CM3", .revision = "1.0", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2837", .gpu = "VideoCore IV" },
    .{ .code = "a020d3", .model = "3B+", .revision = "1.3", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2837", .gpu = "VideoCore IV" },
    .{ .code = "a02100", .model = "CM3+", .revision = "1.0", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2837", .gpu = "VideoCore IV" },
    .{ .code = "a03111", .model = "4B", .revision = "1.1", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "b03111", .model = "4B", .revision = "1.1", .memory_mb = 2048, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "b03112", .model = "4B", .revision = "1.2", .memory_mb = 2048, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "b03114", .model = "4B", .revision = "1.4", .memory_mb = 2048, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "b03115", .model = "4B", .revision = "1.5", .memory_mb = 2048, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "c03111", .model = "4B", .revision = "1.1", .memory_mb = 4096, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "c03112", .model = "4B", .revision = "1.2", .memory_mb = 4096, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "c03114", .model = "4B", .revision = "1.4", .memory_mb = 4096, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "c03115", .model = "4B", .revision = "1.5", .memory_mb = 4096, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "d03114", .model = "4B", .revision = "1.4", .memory_mb = 8192, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "d03115", .model = "4B", .revision = "1.5", .memory_mb = 8192, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "c03130", .model = "400", .revision = "1.0", .memory_mb = 4096, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "a03140", .model = "CM4", .revision = "1.0", .memory_mb = 1024, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "b03140", .model = "CM4", .revision = "1.0", .memory_mb = 2048, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "c03140", .model = "CM4", .revision = "1.0", .memory_mb = 4096, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "d03140", .model = "CM4", .revision = "1.0", .memory_mb = 8192, .manufacturer = "Sony UK", .processor = "BCM2711", .gpu = "VideoCore VI" },
    .{ .code = "b04170", .model = "5", .revision = "1.0", .memory_mb = 2048, .manufacturer = "Sony UK", .processor = "BCM2712", .gpu = "VideoCore VII" },
    .{ .code = "c04170", .model = "5", .revision = "1.0", .memory_mb = 4096, .manufacturer = "Sony UK", .processor = "BCM2712", .gpu = "VideoCore VII" },
    .{ .code = "d04170", .model = "5", .revision = "1.0", .memory_mb = 8192, .manufacturer = "Sony UK", .processor = "BCM2712", .gpu = "VideoCore VII" },
    .{ .code = "e04171", .model = "5", .revision = "1.1", .memory_mb = 16384, .manufacturer = "Sony UK", .processor = "BCM2712", .gpu = "VideoCore VII" },
    .{ .code = "d04180", .model = "CM5", .revision = "1.0", .memory_mb = 8192, .manufacturer = "Sony UK", .processor = "BCM2712", .gpu = "VideoCore VII" },
    .{ .code = "d04190", .model = "500", .revision = "1.0", .memory_mb = 8192, .manufacturer = "Sony UK", .processor = "BCM2712", .gpu = "VideoCore VII" },
};

/// Looks up exact Raspberry Pi board specification by hex revision string.
pub fn lookupRpiRevision(rev_code: []const u8): RpiRevisionSpec? {
    const clean = trimSpaces(rev_code);
    for (spec of RPI_REVISIONS) {
        if (eqlIgnoreCase(spec.code, clean)) return spec;
    }
    return null;
}

/// Returns the VideoCore GPU model name for a Raspberry Pi `/proc/cpuinfo` text.
pub fn getRpiGpuName(cpuinfo: []const u8): []const u8 {
    const rev = getValue(cpuinfo, "Revision", ':', true, false);
    if (spec := lookupRpiRevision(rev)) {
        return spec.gpu;
    }
    if (containsIgnoreCase(cpuinfo, "BCM2712")) return "VideoCore VII";
    if (containsIgnoreCase(cpuinfo, "BCM2711")) return "VideoCore VI";
    if (containsIgnoreCase(cpuinfo, "BCM2835") or containsIgnoreCase(cpuinfo, "BCM2836") or containsIgnoreCase(cpuinfo, "BCM2837")) {
        return "VideoCore IV";
    }
    return "";
}
