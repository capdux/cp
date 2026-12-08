// Cytoscape Collection Data Aggregation, Numeric Domain Analysis, and Auto-Scaled Stylesheet Builders
const std = @import("std");
import { GraphStore } from "./element.cp";
import { Collection } from "./collection.cp";
import { absF64 } from "./util.cp";

pub struct NumericFieldStats {
    pub count: usize = 0,
    pub sum: f64 = 0.0,
    pub mean: f64 = 0.0,
    pub min: f64 = 0.0,
    pub max: f64 = 0.0,
    pub variance: f64 = 0.0,
    pub stdDev: f64 = 0.0,
}

/// Compute descriptive statistics (count, sum, mean, min, max, variance, stdDev) of numeric data `field` across `col`.
pub fn aggregateNumericField(store: *const GraphStore, col: *const Collection, field: []const u8): NumericFieldStats {
    let stats = NumericFieldStats{};
    let first = true;

    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (v := store.elements.items[idx].data.getFloat(field)) {
            stats.count += 1;
            stats.sum += v;
            if (first) {
                stats.min = v;
                stats.max = v;
                first = false;
            } else {
                if (v < stats.min) stats.min = v;
                if (v > stats.max) stats.max = v;
            }
        }
    }

    if (stats.count == 0) return stats;
    const cf = @as(f64, @floatFromInt(stats.count));
    stats.mean = stats.sum / cf;

    let sqSum: f64 = 0.0;
    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (v := store.elements.items[idx].data.getFloat(field)) {
            const d = v - stats.mean;
            sqSum += d * d;
        }
    }
    stats.variance = sqSum / cf;
    stats.stdDev = @sqrt(stats.variance);
    return stats;
}

/// Normalize a numeric data field across `col` into `[0.0, 1.0]` and store under `targetField`.
pub fn normalizeDataField(
    allocator: std.mem.Allocator,
    store: *GraphStore,
    col: *const Collection,
    srcField: []const u8,
    dstField: []const u8,
): !usize {
    const stats = aggregateNumericField(store, col, srcField);
    if (stats.count == 0) return 0;
    const span = stats.max - stats.min;
    let updated: usize = 0;

    for (idx of col.ids.items) {
        if (idx >= store.elements.items.len || store.elements.items[idx].removed) continue;
        if (v := store.elements.items[idx].data.getFloat(srcField)) {
            const norm = if (absF64(span) > 1e-12) (v - stats.min) / span else 0.5;
            try store.elements.items[idx].data.setFloat(allocator, dstField, norm);
            updated += 1;
        }
    }
    return updated;
}

/// Build a Cytoscape `mapData(field, min, max, outMin, outMax)` CSS rule string auto-scaled to actual data domain.
pub fn buildAutoMapDataCss(
    allocator: std.mem.Allocator,
    store: *const GraphStore,
    col: *const Collection,
    selectorStr: []const u8,
    cssProp: []const u8,
    dataField: []const u8,
    outMinStr: []const u8,
    outMaxStr: []const u8,
): ![]u8 {
    const stats = aggregateNumericField(store, col, dataField);
    const lo = stats.min;
    const hi = if (stats.max > stats.min) stats.max else stats.min + 1.0;
    return try std.fmt.allocPrint(
        allocator,
        "{s} {{ {s}: mapData({s}, {d:.4}, {d:.4}, {s}, {s}); }}",
        .{ selectorStr, cssProp, dataField, lo, hi, outMinStr, outMaxStr },
    );
}
