// KaTeX Units and Measurements
// Ported from src/units.ts
const std = @import("std");
import { Measurement } from "./types.cp";
import { formatFixed4, minF64 } from "./utils.cp";

pub const PT_PER_EM: f64 = 10.0;

pub struct UnitScale {
    name: []const u8,
    ptFactor: f64,
}

// Absolute TeX units expressed in points (pt)
pub const PT_PER_UNIT: [9]UnitScale = [
    UnitScale{ name: "pt", ptFactor: 1.0 },
    UnitScale{ name: "mm", ptFactor: 7227.0 / 2540.0 },
    UnitScale{ name: "cm", ptFactor: 7227.0 / 254.0 },
    UnitScale{ name: "in", ptFactor: 72.27 },
    UnitScale{ name: "bp", ptFactor: 803.0 / 800.0 },
    UnitScale{ name: "pc", ptFactor: 12.0 },
    UnitScale{ name: "dd", ptFactor: 1238.0 / 1157.0 },
    UnitScale{ name: "cc", ptFactor: 14856.0 / 1157.0 },
    UnitScale{ name: "nd", ptFactor: 685.0 / 642.0 },
];

pub const ALL_VALID_UNITS: [14][]const u8 = [
    "pt", "mm", "cm", "in", "bp", "pc", "dd", "cc", "nd",
    "nc", "sp", "px", "ex", "em",
];

pub fn lookupPtPerUnit(unit: []const u8): f64? {
    for (u of PT_PER_UNIT) {
        if (std.mem.eql(u8, u.name, unit)) return u.ptFactor;
    }
    if (std.mem.eql(u8, unit, "nc")) return 1370.0 / 107.0;
    if (std.mem.eql(u8, unit, "sp")) return 1.0 / 65536.0;
    if (std.mem.eql(u8, unit, "px")) return 803.0 / 800.0;
    return null;
}

/// Determine whether a unit string is a valid TeX length unit.
pub fn validUnit(unit: []const u8): bool {
    if (lookupPtPerUnit(unit) != null) return true;
    return std.mem.eql(u8, unit, "ex") ||
        std.mem.eql(u8, unit, "em") ||
        std.mem.eql(u8, unit, "mu");
}

/// Calculate a measurement in em units, given font metrics and size multipliers.
pub fn calculateSizeWithMetrics(
    sizeValue: Measurement,
    ptPerEm: f64,
    xHeight: f64,
    quad: f64,
    sizeMultiplier: f64,
    maxSize: f64,
): !f64 {
    let scale: f64 = 0.0;
    if (ptFactor := lookupPtPerUnit(sizeValue.unit)) {
        scale = ptFactor / ptPerEm / sizeMultiplier;
    } else if (std.mem.eql(u8, sizeValue.unit, "mu")) {
        scale = quad / 18.0;
    } else if (std.mem.eql(u8, sizeValue.unit, "ex")) {
        scale = xHeight;
    } else if (std.mem.eql(u8, sizeValue.unit, "em")) {
        scale = quad;
    } else {
        return error.InvalidUnit;
    }
    return minF64(sizeValue.number * scale, maxSize);
}

/// Format a numeric em value as a CSS em string, e.g. "0.5em", "1.2345em".
pub fn makeEm(allocator: std.mem.Allocator, n: f64): ![]u8 {
    const numStr = try formatFixed4(allocator, n);
    defer { unsafe { allocator.free(numStr); } }
    let out = try unsafe { allocator.alloc(u8, numStr.len + 2) };
    @memcpy(out[0..numStr.len], numStr);
    out[numStr.len] = 'e';
    out[numStr.len + 1] = 'm';
    return out;
}

/// Map a unit slice to a static string literal so Measurements never dangle.
pub fn canonicalUnit(unit: []const u8): ([]const u8)? {
    for (u of PT_PER_UNIT) {
        if (std.mem.eql(u8, u.name, unit)) return u.name;
    }
    if (std.mem.eql(u8, unit, "nc")) return "nc";
    if (std.mem.eql(u8, unit, "sp")) return "sp";
    if (std.mem.eql(u8, unit, "px")) return "px";
    if (std.mem.eql(u8, unit, "ex")) return "ex";
    if (std.mem.eql(u8, unit, "em")) return "em";
    if (std.mem.eql(u8, unit, "mu")) return "mu";
    return null;
}

/// Parse a size string like "1.5em", "-2pt", "0.5mu" into a Measurement.
pub fn parseMeasurement(s: []const u8): Measurement? {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len < 3) return null;
    const rawUnit = trimmed[trimmed.len - 2 ..];
    const unit = canonicalUnit(rawUnit) orelse return null;
    const numPart = std.mem.trim(u8, trimmed[0 .. trimmed.len - 2], " \t");
    const num = std.fmt.parseFloat(f64, numPart) catch return null;
    return Measurement{
        number: num,
        unit: unit,
    };
}
