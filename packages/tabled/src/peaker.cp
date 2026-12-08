// Measurement and Peaker priority strategies for width and height distribution.
// Ported from `tabled/src/settings/measurement/mod.rs` and `tabled/src/settings/peaker/{mod.rs, none.rs, max.rs, min.rs, left.rs, right.rs}`.

const std = @import("std");
import { SpannedConfig, VecRecords } from "../../papergrid/src/index.cp";
import { CompleteDimension } from "./grid_config.cp";

/// Measurement specification for width or height constraints.
/// Mirrors `tabled::settings::measurement::{Measurement, Percent, Min, Max}`.
pub enum MeasurementTag {
    Exact,
    Percent,
    Min,
    Max,
}

pub const Measurement = union(MeasurementTag) {
    Exact: usize,
    Percent: usize,
    Min: void,
    Max: void,

    pub static fn exact(value: usize): Measurement {
        return Measurement { .Exact = value };
    }

    pub static fn percent(pct: usize): Measurement {
        return Measurement { .Percent = pct };
    }

    pub static fn min(): Measurement {
        return Measurement { .Min = std.mem.zeroes(void) };
    }

    pub static fn max(): Measurement {
        return Measurement { .Max = std.mem.zeroes(void) };
    }

    /// Resolves this measurement against a reference total (e.g. current total width or height)
    /// and a list of individual column widths / row heights.
    pub fn resolve(total: usize, items: []const usize): usize {
        switch (_) {
            .Exact => |v| return v,
            .Percent => |pct| {
                if (pct == 0) return 0;
                return (total * pct) / 100;
            },
            .Min => {
                if (items.len == 0) return 0;
                let m = items[0];
                for (v of items[1..]) {
                    if (v < m) m = v;
                }
                return m;
            },
            .Max => {
                let m: usize = 0;
                for (v of items) {
                    if (v > m) m = v;
                }
                return m;
            },
        }
    }

    /// Resolves this measurement for table width using `records` and `cfg`.
    pub fn measureWidth(
        alloc: std.mem.Allocator,
        records: *const VecRecords,
        cfg: *const SpannedConfig,
    ): !usize {
        switch (_) {
            .Exact => |v| return v,
            else => {
                let dims = CompleteDimension.init();
                defer dims.deinit(alloc);
                try dims.estimate(alloc, records, cfg);
                const total = dims.totalWidth(cfg);
                return _.resolve(total, dims.getWidths());
            },
        }
    }

    /// Resolves this measurement for table height using `records` and `cfg`.
    pub fn measureHeight(
        alloc: std.mem.Allocator,
        records: *const VecRecords,
        cfg: *const SpannedConfig,
    ): !usize {
        switch (_) {
            .Exact => |v| return v,
            else => {
                let dims = CompleteDimension.init();
                defer dims.deinit(alloc);
                try dims.estimate(alloc, records, cfg);
                const total = dims.totalHeight(cfg);
                return _.resolve(total, dims.getHeights());
            },
        }
    }
};

/// Priority strategy for selecting which column or row to shrink or grow next
/// when adjusting total table width or height.
/// Mirrors `tabled::settings::peaker::{Peaker, PriorityNone, PriorityMax, PriorityMin, PriorityLeft, PriorityRight}`.
pub enum PeakerKind {
    None,
    Max,
    Min,
    Left,
    Right,
}

pub struct Peaker {
    pub kind: PeakerKind = .None,
    pub cursor: usize = 0,
    pub left_to_right: bool = true,

    /// Even round-robin distribution (`PriorityNone`).
    pub static fn none(): Peaker {
        return Peaker { .kind = .None, .cursor = 0, .left_to_right = true };
    }

    /// Always picks the largest entry (`PriorityMax`).
    pub static fn max(left_to_right: bool): Peaker {
        return Peaker { .kind = .Max, .cursor = 0, .left_to_right = left_to_right };
    }

    /// Always picks the smallest entry above minimum (`PriorityMin`).
    pub static fn min(left_to_right: bool): Peaker {
        return Peaker { .kind = .Min, .cursor = 0, .left_to_right = left_to_right };
    }

    /// Always picks the leftmost eligible entry (`PriorityLeft`).
    pub static fn left(): Peaker {
        return Peaker { .kind = .Left, .cursor = 0, .left_to_right = true };
    }

    /// Always picks the rightmost eligible entry (`PriorityRight`).
    pub static fn right(): Peaker {
        return Peaker { .kind = .Right, .cursor = 0, .left_to_right = false };
    }

    /// Picks the next index in `values` that is strictly greater than `min_values[i]` to decrement by 1.
    /// Returns `null` if no entry can be shrunk further.
    pub fn peakShrink(*_, values: []const usize, min_values: []const usize): usize? {
        if (values.len == 0) return null;
        switch (_.kind) {
            .None => {
                let checked: usize = 0;
                while (checked < values.len) {
                    const idx = _.cursor % values.len;
                    _.cursor = (idx + 1) % values.len;
                    checked += 1;
                    const floor = if (idx < min_values.len) min_values[idx] else 0;
                    if (values[idx] > floor) {
                        return idx;
                    }
                }
                return null;
            },
            .Max => {
                let best_idx: usize? = null;
                let best_val: usize = 0;
                let i: usize = 0;
                while (i < values.len) {
                    defer i += 1;
                    const idx = if (_.left_to_right) i else (values.len - 1 - i);
                    const floor = if (idx < min_values.len) min_values[idx] else 0;
                    if (values[idx] > floor) {
                        if (best_idx == null || values[idx] > best_val) {
                            best_idx = idx;
                            best_val = values[idx];
                        }
                    }
                }
                return best_idx;
            },
            .Min => {
                let best_idx: usize? = null;
                let best_val: usize = std.math.maxInt(usize);
                let i: usize = 0;
                while (i < values.len) {
                    defer i += 1;
                    const idx = if (_.left_to_right) i else (values.len - 1 - i);
                    const floor = if (idx < min_values.len) min_values[idx] else 0;
                    if (values[idx] > floor) {
                        if (best_idx == null || values[idx] < best_val) {
                            best_idx = idx;
                            best_val = values[idx];
                        }
                    }
                }
                return best_idx;
            },
            .Left => {
                let i: usize = 0;
                while (i < values.len) {
                    defer i += 1;
                    const floor = if (i < min_values.len) min_values[i] else 0;
                    if (values[i] > floor) return i;
                }
                return null;
            },
            .Right => {
                let i = values.len;
                while (i > 0) {
                    i -= 1;
                    const floor = if (i < min_values.len) min_values[i] else 0;
                    if (values[i] > floor) return i;
                }
                return null;
            },
        }
    }

    /// Picks the next index in `values` to increment by 1 when growing to a larger target total.
    pub fn peakGrow(*_, values: []const usize): usize? {
        if (values.len == 0) return null;
        switch (_.kind) {
            .None => {
                const idx = _.cursor % values.len;
                _.cursor = (idx + 1) % values.len;
                return idx;
            },
            .Max => {
                let best_idx: usize = 0;
                let best_val: usize = values[0];
                let i: usize = 1;
                while (i < values.len) {
                    defer i += 1;
                    const idx = if (_.left_to_right) i else (values.len - 1 - i);
                    if (values[idx] > best_val) {
                        best_val = values[idx];
                        best_idx = idx;
                    }
                }
                return best_idx;
            },
            .Min => {
                let best_idx: usize = 0;
                let best_val: usize = values[0];
                let i: usize = 1;
                while (i < values.len) {
                    defer i += 1;
                    const idx = if (_.left_to_right) i else (values.len - 1 - i);
                    if (values[idx] < best_val) {
                        best_val = values[idx];
                        best_idx = idx;
                    }
                }
                return best_idx;
            },
            .Left => return 0,
            .Right => return values.len - 1,
        }
    }

    /// Decrements `values` in-place by `amount` total units respecting `min_values`.
    pub fn shrinkValues(*_, values: []usize, min_values: []const usize, amount: usize): usize {
        let remaining = amount;
        while (remaining > 0) {
            if (idx := _.peakShrink(values, min_values)) {
                values[idx] -= 1;
                remaining -= 1;
            } else {
                break;
            }
        }
        return amount - remaining;
    }

    /// Increments `values` in-place by `amount` total units.
    pub fn growValues(*_, values: []usize, amount: usize): usize {
        let remaining = amount;
        while (remaining > 0) {
            if (idx := _.peakGrow(values)) {
                values[idx] += 1;
                remaining -= 1;
            } else {
                break;
            }
        }
        return amount - remaining;
    }
}

/// Named peaker priority aliases matching upstream `tabled::settings::peaker::*`.
pub struct Priority {
    pub static fn none(): Peaker {
        return Peaker.none();
    }

    pub static fn max(left_to_right: bool): Peaker {
        return Peaker.max(left_to_right);
    }

    pub static fn min(left_to_right: bool): Peaker {
        return Peaker.min(left_to_right);
    }

    pub static fn left(): Peaker {
        return Peaker.left();
    }

    pub static fn right(): Peaker {
        return Peaker.right();
    }
}
