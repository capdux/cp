// Axes and named instances in a variable font.
//
// Ported from `skrifa::variation` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    Tag,
    Fixed,
    F2Dot14,
} from "../../font-types/src/index.cp";
import {
    FontRef,
    Fvar,
    Avar,
    VariationAxisRecord,
    InstanceRecord,
    SegmentMaps,
} from "../../read-fonts/src/index.cp";
import { StringId } from "./string.cp";
import { NormalizedCoord, Location } from "./instance.cp";
import { VariationSetting } from "./setting.cp";

// ============================================================================
// Axis
// ============================================================================

/// An axis of variation in a variable font.
pub struct Axis {
    indexVal: usize,
    record: VariationAxisRecord,

    /// Creates an `Axis` from its index and underlying `VariationAxisRecord`.
    pub static fn fromRecord(indexVal: usize, record: VariationAxisRecord): Axis {
        return Axis {
            .indexVal = indexVal,
            .record = record,
        };
    }

    /// Returns the zero-based index of the axis in its owning `fvar` table.
    pub fn index(): usize {
        return _.indexVal;
    }

    /// Returns the tag that identifies the axis (e.g. `wght`, `wdth`, `opsz`).
    pub fn tag(): Tag {
        return _.record.axisTag;
    }

    /// Returns the localized string identifier for the axis name.
    pub fn nameId(): StringId {
        return _.record.axisNameId;
    }

    /// Returns true if the axis should be hidden from user interfaces.
    pub fn isHidden(): bool {
        return _.record.isHidden();
    }

    /// Returns the minimum value of the axis in user space.
    pub fn minValue(): f32 {
        return _.record.minValue.toF32();
    }

    /// Returns the default value of the axis in user space.
    pub fn defaultValue(): f32 {
        return _.record.defaultValue.toF32();
    }

    /// Returns the maximum value of the axis in user space.
    pub fn maxValue(): f32 {
        return _.record.maxValue.toF32();
    }

    /// Returns the minimum value as `Fixed`.
    pub fn minFixed(): Fixed {
        return _.record.minValue;
    }

    /// Returns the default value as `Fixed`.
    pub fn defaultFixed(): Fixed {
        return _.record.defaultValue;
    }

    /// Returns the maximum value as `Fixed`.
    pub fn maxFixed(): Fixed {
        return _.record.maxValue;
    }

    /// Returns a normalized coordinate for the given user-space value,
    /// without applying `avar` segment mapping.
    pub fn normalize(value: f32): NormalizedCoord {
        return _.normalizeFixed(Fixed.fromF64(@as(f64, value))).toF2Dot14();
    }

    /// Returns a normalized 16.16 `Fixed` coordinate for the given `Fixed` user value.
    pub fn normalizeFixed(value: Fixed): Fixed {
        return _.record.normalize(value);
    }
}

// ============================================================================
// AxisIter
// ============================================================================

/// Iterator over the variation axes in an `AxisCollection`.
pub struct AxisIter {
    fvarOpt: Fvar?,
    index: usize,
    totalCount: usize,

    pub fn next(*_): Axis? {
        const fvarTable = _.fvarOpt orelse return null;
        if (_.index >= _.totalCount) return null;
        const idx = _.index;
        _.index += 1;
        const rec = fvarTable.axis(idx) catch return null;
        return Axis.fromRecord(idx, rec);
    }
}

// ============================================================================
// AxisCollection
// ============================================================================

/// Collection of axes in a variable font.
pub struct AxisCollection {
    fvarOpt: Fvar?,
    avarOpt: Avar?,

    /// Creates a new `AxisCollection` from the given `FontRef`.
    pub static fn new(font: FontRef): AxisCollection {
        const fvarOpt: Fvar? = font.fvar() catch null;
        const avarOpt: Avar? = font.avar() catch null;
        return AxisCollection {
            .fvarOpt = fvarOpt,
            .avarOpt = avarOpt,
        };
    }

    /// Creates a new `AxisCollection` directly from optional `Fvar` and `Avar` tables.
    pub static fn fromTables(fvarOpt: Fvar?, avarOpt: Avar?): AxisCollection {
        return AxisCollection {
            .fvarOpt = fvarOpt,
            .avarOpt = avarOpt,
        };
    }

    /// Returns the number of variation axes in the font.
    pub fn len(): usize {
        if (fvarTable := _.fvarOpt) {
            return fvarTable.numAxes();
        }
        return 0;
    }

    /// Returns true if the collection is empty (non-variable font).
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the axis at the given index, or `null` if out of bounds.
    pub fn get(index: usize): Axis? {
        const fvarTable = _.fvarOpt orelse return null;
        const rec = fvarTable.axis(index) catch return null;
        return Axis.fromRecord(index, rec);
    }

    /// Returns the first axis with the given tag, or `null` if not found.
    pub fn getByTag(tag: Tag): Axis? {
        const fvarTable = _.fvarOpt orelse return null;
        const count = fvarTable.numAxes();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const rec = fvarTable.axis(i) catch continue;
            if (rec.axisTag.eql(tag)) {
                return Axis.fromRecord(i, rec);
            }
        }
        return null;
    }

    /// Returns an iterator over all axes in the collection.
    pub fn iter(): AxisIter {
        return AxisIter {
            .fvarOpt = _.fvarOpt,
            .index = 0,
            .totalCount = _.len(),
        };
    }

    /// Normalizes a slice of user-space `VariationSetting`s into a `Location`
    /// (applying `fvar` linear normalization followed by `avar` segment mapping).
    pub fn location(allocator: std.mem.Allocator, settings: []const VariationSetting): Location! {
        const axisCount = _.len();
        let loc = try Location.new(allocator, axisCount);
        let dst = loc.coordsMut();
        _.locationToSlice(settings, &dst);
        return loc;
    }

    /// Normalizes a slice of user-space `VariationSetting`s into a caller-supplied
    /// slice of `NormalizedCoord`s.
    pub fn locationToSlice(settings: []const VariationSetting, out: *[]NormalizedCoord) {
        const fvarTable = _.fvarOpt orelse {
            let k: usize = 0;
            while (k < out.*.len) : (k += 1) {
                out.*[k] = NormalizedCoord.ZERO;
            }
            return;
        };
        const axisCount = @min(fvarTable.numAxes(), out.*.len);
        let i: usize = 0;
        while (i < axisCount) : (i += 1) {
            const rec = fvarTable.axis(i) catch {
                out.*[i] = NormalizedCoord.ZERO;
                continue;
            };
            // Find last matching setting for this axis tag (per CSS/OpenType rules)
            let userVal: Fixed = rec.defaultValue;
            let found = false;
            for (s of settings) {
                if (s.selector.eql(rec.axisTag)) {
                    userVal = Fixed.fromF64(@as(f64, s.value));
                    found = true;
                }
            }
            if (!found) {
                out.*[i] = NormalizedCoord.ZERO;
                continue;
            }
            let norm = rec.normalize(userVal);
            // Apply avar v1 segment map if present
            if (avarTable := _.avarOpt) {
                const segOpt: SegmentMaps? = avarTable.segmentMap(i) catch null;
                if (seg := segOpt) {
                    norm = seg.applyFixed(norm);
                }
            }
            out.*[i] = norm.toF2Dot14();
        }
        // Zero any trailing elements beyond axisCount
        while (i < out.*.len) : (i += 1) {
            out.*[i] = NormalizedCoord.ZERO;
        }
    }

    /// Normalizes an ordered slice of user-space `Fixed` coordinates (one per axis)
    /// into `out` normalized `F2Dot14` coordinates.
    pub fn normalizeUserCoords(userCoords: []const Fixed, out: *[]NormalizedCoord) {
        const fvarTable = _.fvarOpt orelse {
            let k: usize = 0;
            while (k < out.*.len) : (k += 1) {
                out.*[k] = NormalizedCoord.ZERO;
            }
            return;
        };
        const axisCount = @min(fvarTable.numAxes(), out.*.len);
        let i: usize = 0;
        while (i < axisCount) : (i += 1) {
            const rec = fvarTable.axis(i) catch {
                out.*[i] = NormalizedCoord.ZERO;
                continue;
            };
            const userVal = if (i < userCoords.len) userCoords[i] else rec.defaultValue;
            let norm = rec.normalize(userVal);
            if (avarTable := _.avarOpt) {
                const segOpt: SegmentMaps? = avarTable.segmentMap(i) catch null;
                if (seg := segOpt) {
                    norm = seg.applyFixed(norm);
                }
            }
            out.*[i] = norm.toF2Dot14();
        }
        while (i < out.*.len) : (i += 1) {
            out.*[i] = NormalizedCoord.ZERO;
        }
    }
}

// ============================================================================
// NamedInstance
// ============================================================================

/// A named instance in a variable font (e.g. "Bold", "Condensed Light").
pub struct NamedInstance {
    fvarTable: Fvar,
    avarOpt: Avar?,
    record: InstanceRecord,
    indexVal: usize,

    /// Returns the index of this named instance.
    pub fn index(): usize {
        return _.indexVal;
    }

    /// Returns the localized string identifier for the subfamily name.
    pub fn subfamilyNameId(): StringId {
        return _.record.subfamilyNameId;
    }

    /// Returns the optional localized string identifier for the PostScript name.
    pub fn postscriptNameId(): StringId? {
        return _.record.postScriptNameId;
    }

    /// Returns the number of axes (coordinates) in this named instance.
    pub fn axisCount(): usize {
        return _.record.axisCount();
    }

    /// Returns the user-space coordinate for `axisIndex`, or `null` if out of bounds.
    pub fn userCoord(axisIndex: usize): f32? {
        if (fx := _.record.coordinate(axisIndex)) {
            return fx.toF32();
        }
        return null;
    }

    /// Computes the normalized `Location` for this named instance.
    pub fn location(allocator: std.mem.Allocator): Location! {
        const axes = AxisCollection.fromTables(_.fvarTable, _.avarOpt);
        const count = axes.len();
        let loc = try Location.new(allocator, count);
        let dst = loc.coordsMut();
        _.locationToSlice(&dst);
        return loc;
    }

    /// Computes the normalized coordinates for this named instance into `out`.
    pub fn locationToSlice(out: *[]NormalizedCoord) {
        const count = @min(_.fvarTable.numAxes(), out.*.len);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const axisRec = _.fvarTable.axis(i) catch {
                out.*[i] = NormalizedCoord.ZERO;
                continue;
            };
            const userVal = _.record.coordinate(i) orelse axisRec.defaultValue;
            let norm = axisRec.normalize(userVal);
            if (avarTable := _.avarOpt) {
                const segOpt: SegmentMaps? = avarTable.segmentMap(i) catch null;
                if (seg := segOpt) {
                    norm = seg.applyFixed(norm);
                }
            }
            out.*[i] = norm.toF2Dot14();
        }
        while (i < out.*.len) : (i += 1) {
            out.*[i] = NormalizedCoord.ZERO;
        }
    }
}

// ============================================================================
// NamedInstanceIter & NamedInstanceCollection
// ============================================================================

/// Iterator over the named instances of a variable font.
pub struct NamedInstanceIter {
    fvarOpt: Fvar?,
    avarOpt: Avar?,
    index: usize,
    totalCount: usize,

    pub fn next(*_): NamedInstance? {
        const fvarTable = _.fvarOpt orelse return null;
        if (_.index >= _.totalCount) return null;
        const idx = _.index;
        _.index += 1;
        const rec = fvarTable.instance(idx) catch return null;
        return NamedInstance {
            .fvarTable = fvarTable,
            .avarOpt = _.avarOpt,
            .record = rec,
            .indexVal = idx,
        };
    }
}

/// Collection of named instances in a variable font.
pub struct NamedInstanceCollection {
    fvarOpt: Fvar?,
    avarOpt: Avar?,

    /// Creates a new `NamedInstanceCollection` from the given `FontRef`.
    pub static fn new(font: FontRef): NamedInstanceCollection {
        const fvarOpt: Fvar? = font.fvar() catch null;
        const avarOpt: Avar? = font.avar() catch null;
        return NamedInstanceCollection {
            .fvarOpt = fvarOpt,
            .avarOpt = avarOpt,
        };
    }

    /// Returns the number of named instances in the font.
    pub fn len(): usize {
        if (fvarTable := _.fvarOpt) {
            return fvarTable.numInstances();
        }
        return 0;
    }

    /// Returns true if the collection has no named instances.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the named instance at `index`, or `null` if out of bounds.
    pub fn get(index: usize): NamedInstance? {
        const fvarTable = _.fvarOpt orelse return null;
        const rec = fvarTable.instance(index) catch return null;
        return NamedInstance {
            .fvarTable = fvarTable,
            .avarOpt = _.avarOpt,
            .record = rec,
            .indexVal = index,
        };
    }

    /// Returns an iterator over all named instances.
    pub fn iter(): NamedInstanceIter {
        return NamedInstanceIter {
            .fvarOpt = _.fvarOpt,
            .avarOpt = _.avarOpt,
            .index = 0,
            .totalCount = _.len(),
        };
    }
}
