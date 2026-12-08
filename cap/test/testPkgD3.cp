const std = @import("std");
import * as d3 from "d3";

pub fn main(): !void {
    // 1. Version and module inventory
    if (!std.mem.eql(u8, "7.9.2", d3.version)) return error.BadVersion;
    if (!d3.hasModule("d3-array")) return error.MissingArray;
    if (!d3.hasModule("d3-scale")) return error.MissingScale;
    if (!d3.hasModule("d3-shape")) return error.MissingShape;
    if (!d3.hasModule("d3-time-format")) return error.MissingTimeFormat;
    if (d3.hasModule("d3-nonexistent")) return error.UnexpectedModule;

    // 2. Re-exported array, scale, ease, interpolate, polygon
    const vals: [5]f64 = [1.0, 2.0, 3.0, 4.0, 5.0];
    if (@abs(d3.array.sumF64(&vals) - 15.0) > 1e-9) return error.BadSum;
    const s = d3.scale.linearScale(0.0, 10.0, 0.0, 100.0);
    if (@abs(s.apply(5.0) - 50.0) > 1e-9) return error.BadScale;
    if (@abs(d3.ease.easeLinear(0.5) - 0.5) > 1e-9) return error.BadEase;
    if (@abs(d3.interpolate.interpolateNumber(0.0, 10.0, 0.5) - 5.0) > 1e-9) return error.BadInterp;
    const poly: [4]d3.polygon.Point = [
        d3.polygon.Point{ x: 0.0, y: 0.0 },
        d3.polygon.Point{ x: 4.0, y: 0.0 },
        d3.polygon.Point{ x: 4.0, y: 3.0 },
        d3.polygon.Point{ x: 0.0, y: 3.0 },
    ];
    if (@abs(@abs(d3.polygon.polygonArea(&poly)) - 12.0) > 1e-9) return error.BadPolygonArea;

    // 3. Re-exported format, axis, time
    let buf: [64]u8 = undefined;
    const n = d3.format.formatNumber(".2f", 3.14159, &buf);
    if (!std.mem.eql(u8, "3.14", buf[0..n])) return error.BadFormat;
    if (d3.axis.TOP != 1) return error.BadAxisTop;
    const ms = d3.time.utcFromYmd(2024, 1, 1);
    if (ms <= 0) return error.BadTime;
}
