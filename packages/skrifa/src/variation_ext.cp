// Extended variable font utilities: `STAT` table axis value resolution,
// nearest named-instance matching, and `AxisSpace` coordinate helpers.

const std = @import("std");
import { Tag, Fixed, NameId } from "../../font-types/src/index.cp";
import {
    FontRef,
    Stat,
    AxisValue,
    AxisValueKind,
} from "../../read-fonts/src/index.cp";
import { LocationRef, NormalizedCoord } from "./instance.cp";
import { VariationSetting } from "./setting.cp";
import { AxisCollection, NamedInstance, NamedInstanceCollection } from "./variation.cp";

// ============================================================================
// ResolvedAxisLabel — Matched `STAT` Axis Value Entry
// ============================================================================

/// A matched `STAT` axis value label (e.g. "Bold", "Condensed", "Italic").
pub struct ResolvedAxisLabel {
    valueNameId: NameId,
    isElidable: bool,
    isOlderSiblingAttribute: bool,
}

/// Queries the `STAT` table of `font` for axis `axisTag` at user-space `value`,
/// returning the matching `ResolvedAxisLabel` (handling Formats 1, 2, and 3).
pub fn matchStatAxisValue(font: FontRef, axisTag: Tag, userValue: f32): ResolvedAxisLabel? {
    const stat = font.stat() catch return null;
    const axisCount = stat.designAxisCount();
    let targetAxisIdx: u16? = null;
    let a: usize = 0;
    while (a < axisCount) : (a += 1) {
        const rec = stat.designAxis(a) catch continue;
        if (rec.axisTag.eql(axisTag)) {
            targetAxisIdx = @intCast(a);
            break;
        }
    }
    const axisIdx = targetAxisIdx orelse return null;

    const valCount = stat.axisValueCount();
    let i: usize = 0;
    while (i < valCount) : (i += 1) {
        const av = stat.axisValue(i) catch continue;
        switch (av.kind) {
            .Format1 => {
                if (f1 := av.format1) {
                    if (f1.axisIndex == axisIdx and @abs(f1.value.toF32() - userValue) < 1e-3) {
                        return ResolvedAxisLabel {
                            .valueNameId = f1.valueNameId,
                            .isElidable = f1.flags.elidableAxisValueName(),
                            .isOlderSiblingAttribute = f1.flags.olderSiblingFontAttribute(),
                        };
                    }
                }
            },
            .Format2 => {
                if (f2 := av.format2) {
                    if (f2.axisIndex == axisIdx and
                        userValue >= f2.rangeMinValue.toF32() and
                        userValue <= f2.rangeMaxValue.toF32())
                    {
                        return ResolvedAxisLabel {
                            .valueNameId = f2.valueNameId,
                            .isElidable = f2.flags.elidableAxisValueName(),
                            .isOlderSiblingAttribute = f2.flags.olderSiblingFontAttribute(),
                        };
                    }
                }
            },
            .Format3 => {
                if (f3 := av.format3) {
                    if (f3.axisIndex == axisIdx and @abs(f3.value.toF32() - userValue) < 1e-3) {
                        return ResolvedAxisLabel {
                            .valueNameId = f3.valueNameId,
                            .isElidable = f3.flags.elidableAxisValueName(),
                            .isOlderSiblingAttribute = f3.flags.olderSiblingFontAttribute(),
                        };
                    }
                }
            },
            .Format4 => {},
        }
    }
    return null;
}

// ============================================================================
// Nearest NamedInstance Matcher
// ============================================================================

/// Result of finding the closest `NamedInstance` to a target `LocationRef`.
pub struct NearestInstanceMatch {
    instance: NamedInstance,
    squaredDistance: f32,
}

/// Finds the `NamedInstance` in `font` whose normalized location is closest
/// (in Euclidean distance) to `targetLocation`.
pub fn findNearestNamedInstance(
    font: FontRef,
    targetLocation: LocationRef,
): NearestInstanceMatch? {
    const instances = NamedInstanceCollection.new(font);
    if (instances.isEmpty()) return null;

    let bestMatch: NearestInstanceMatch? = null;
    let buf: [16]NormalizedCoord = std.mem.zeroes([16]NormalizedCoord);
    const axisCount = @min(AxisCollection.new(font).len(), 16);

    let it = instances.iter();
    while (inst := it.next()) {
        let slice = buf[0..axisCount];
        inst.locationToSlice(&slice);
        let distSq: f32 = 0.0;
        let i: usize = 0;
        while (i < axisCount) : (i += 1) {
            const a = @as(f32, @floatFromInt(buf[i].toBits())) / 16384.0;
            const b = @as(f32, @floatFromInt(targetLocation.get(i).toBits())) / 16384.0;
            const d = a - b;
            distSq += d * d;
        }
        if (cur := bestMatch) {
            if (distSq < cur.squaredDistance) {
                bestMatch = NearestInstanceMatch { .instance = inst, .squaredDistance = distSq };
            }
        } else {
            bestMatch = NearestInstanceMatch { .instance = inst, .squaredDistance = distSq };
        }
    }
    return bestMatch;
}
