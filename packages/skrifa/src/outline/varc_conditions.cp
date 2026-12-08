// VARC condition evaluation (Formats 1–5) and sparse axis-index remapping
// for nested Variable Composite components.
//
// Ported from `skrifa::outline::varc` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { F2Dot14, Fixed } from "../../../font-types/src/index.cp";
import {
    FontData,
    ConditionList,
    Condition,
    ConditionFormat,
    AxisIndicesList,
    MultiItemVariationStore,
    evaluateConditionWithDepth,
} from "../../../read-fonts/src/index.cp";
import { Location, LocationRef, NormalizedCoord } from "../instance.cp";
import { evalMultiVarDeltas } from "./varc.cp";

// ============================================================================
// VARC Condition Evaluation
// ============================================================================

/// Evaluates a `VARC` condition at `conditionIndex` in `condList` against
/// normalized variation `coords` (supporting Formats 1–5 with recursion guard).
pub fn evaluateVarcCondition(
    condList: ConditionList,
    conditionIndex: u32,
    coords: []const F2Dot14,
): bool {
    const condData = condList.conditionData(@intCast(conditionIndex)) catch return true;
    const cond = Condition.read(condData) catch return true;
    return evaluateConditionWithDepth(cond, coords, 0);
}

// ============================================================================
// Sparse Axis Remapping for Nested VARC Components
// ============================================================================

/// Builds the child variation `Location` for a VARC component given:
/// - `parentCoords`: parent glyph's normalized coordinates
/// - `axisIndices`: list of axis indices specified by this component
/// - `axisValues`: normalized `F2Dot14` values corresponding to `axisIndices`
/// - `resetUnspecifiedAxes`: if true, axes not in `axisIndices` reset to `0`;
///   otherwise they inherit from `parentCoords`.
pub fn mapVarcComponentLocation(
    allocator: std.mem.Allocator,
    parentCoords: []const NormalizedCoord,
    axisIndices: []const u16,
    axisValues: []const F2Dot14,
    resetUnspecifiedAxes: bool,
): Location! {
    let maxAxis: usize = parentCoords.len;
    for (idx of axisIndices) {
        const nextLen = @as(usize, idx) + 1;
        if (nextLen > maxAxis) maxAxis = nextLen;
    }

    let child = try Location.new(allocator, maxAxis);
    let dst = child.coordsMut();

    if (!resetUnspecifiedAxes) {
        const copyLen = @min(parentCoords.len, dst.len);
        @memcpy(dst[0..copyLen], parentCoords[0..copyLen]);
    }

    const n = @min(axisIndices.len, axisValues.len);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const axisIdx: usize = @as(usize, axisIndices[i]);
        if (axisIdx < dst.len) {
            dst[axisIdx] = axisValues[i];
        }
    }
    return child;
}

/// Applies `MultiItemVariationStore` deltas to a component's axis values in-place
/// (clamping each `F2Dot14` coordinate to `[-1.0, 1.0]`).
pub fn applyVarcAxisValueDeltas(
    store: MultiItemVariationStore,
    varIdx: u32,
    parentCoords: []const F2Dot14,
    axisValues: *[]F2Dot14,
) {
    if (axisValues.*.len == 0 or parentCoords.len == 0) return;
    let deltaBuf: [32]f32 = std.mem.zeroes([32]f32);
    const n = @min(axisValues.*.len, deltaBuf.len);
    let deltaSlice = deltaBuf[0..n];
    evalMultiVarDeltas(store, varIdx, parentCoords, &deltaSlice);

    let i: usize = 0;
    while (i < n) : (i += 1) {
        const deltaBits: i32 = @intFromFloat(@round(deltaBuf[i]));
        const sum: i32 = @as(i32, axisValues.*[i].toBits()) +% deltaBits;
        const clamped: i16 = @intCast(std.math.clamp(sum, -16384, 16384));
        axisValues.*[i] = F2Dot14.fromBits(clamped);
    }
}
