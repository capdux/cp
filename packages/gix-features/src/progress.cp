// Progress units, counters, and I/O wrappers mirroring `crates.io/gix-features@0.50.0/src/progress.rs`.
// Reuses `gix-utils` (`ByteSize`, `ProgressUnit`, `bytesUnit`, `countUnit`, `countUnitWithDecimals`, `stepsUnit`, `ProgressCounter`, `ProgressReader`, `ProgressWriter`).

const std = @import("std");
import {
    ByteSize,
    ProgressUnit,
    bytesUnit,
    countUnit,
    countUnitWithDecimals,
    stepsUnit,
    ProgressCounter,
    ProgressReader,
    ProgressWriter,
} from "gix-utils";

export {
    ByteSize,
    ProgressUnit,
    bytesUnit,
    countUnit,
    countUnitWithDecimals,
    stepsUnit,
    ProgressCounter,
    ProgressReader,
    ProgressWriter,
} from "gix-utils";

/// Upstream-named alias for `ProgressUnit`.
pub const Unit = ProgressUnit;

/// Convenience constructor for a byte-count progress unit (`gix_features::progress::bytes()`).
pub fn bytes(): ProgressUnit {
    return bytesUnit();
}

/// Convenience constructor for a named item-count unit (`gix_features::progress::count(name)`).
pub fn count(name: []const u8): ProgressUnit {
    return countUnit(name);
}

/// Convenience constructor for a named unit with decimal precision (`gix_features::progress::count_with_decimals`).
pub fn countWithDecimals(name: []const u8, decimals: usize): ProgressUnit {
    return countUnitWithDecimals(name, decimals);
}

/// Convenience constructor for a step-count unit (`gix_features::progress::steps()`).
pub fn steps(): ProgressUnit {
    return stepsUnit();
}

/// Zero-overhead no-op progress sink (mirrors `prodash::progress::Discard`).
pub struct DiscardProgress {
    pub fn init(*_, max_val: usize?, unit: ProgressUnit?) { * = max_val; * = unit; }
    pub fn set(*_, step_val: usize) { * = step_val; }
    pub fn incBy(*_, delta: usize) { * = delta; }
    pub fn inc(*_) {}
    pub fn step(): usize { return 0; }
    pub fn max(): usize? { return null; }
}

/// Named hierarchical progress tracker with parent/child nesting and throughput tracking.
pub struct NestedProgress {
    pub name: []const u8,
    pub current_step: usize,
    pub max_step: usize?,
    pub unit: ProgressUnit?,
    pub message: []const u8,
    pub child_count: usize,

    pub static fn new(name: []const u8, max_val: usize?, unit: ProgressUnit?): NestedProgress {
        return NestedProgress {
            name: name,
            current_step: 0,
            max_step: max_val,
            unit: unit,
            message: "",
            child_count: 0,
        };
    }

    pub fn addChild(*_, child_name: []const u8): NestedProgress {
        _.child_count += 1;
        return NestedProgress.new(child_name, null, null);
    }

    pub fn init(*_, max_val: usize?, unit: ProgressUnit?) {
        _.current_step = 0;
        _.max_step = max_val;
        _.unit = unit;
    }

    pub fn set(*_, step_val: usize) {
        _.current_step = step_val;
    }

    pub fn incBy(*_, delta: usize) {
        _.current_step += delta;
    }

    pub fn inc(*_) {
        _.current_step += 1;
    }

    pub fn setName(*_, name: []const u8) {
        _.name = name;
    }

    pub fn info(*_, msg: []const u8) {
        _.message = msg;
    }

    pub fn step(): usize {
        return _.current_step;
    }

    pub fn fraction(): f64 {
        const m = _.max_step orelse return 0.0;
        if (m == 0) return 1.0;
        if (_.current_step >= m) return 1.0;
        return @as(f64, @floatFromInt(_.current_step)) / @as(f64, @floatFromInt(m));
    }
}
