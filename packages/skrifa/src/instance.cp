// Types for configuring a font instance (size and variation location).
//
// Ported from `skrifa::instance` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    F2Dot14,
    Fixed,
} from "../../font-types/src/index.cp";

// ============================================================================
// NormalizedCoord
// ============================================================================

/// Type for a normalized variation coordinate in the range `[-1.0, 1.0]`,
/// represented as a 2.14 fixed-point number (`F2Dot14`).
pub const NormalizedCoord = F2Dot14;

// ============================================================================
// Size
// ============================================================================

/// Font size in pixels per em units.
///
/// Sizes in this crate are represented as a ratio of pixels to the size of
/// the em square defined by the font. This is equivalent to the `px` unit
/// in CSS (assuming a DPI of 96).
///
/// For conversion from typographic points:
/// `px = pt * dpi / 72.0`
pub struct Size {
    ppemVal: f32?,

    /// Creates a new font size from the given value in pixels per em units.
    pub static fn new(ppemVal: f32): Size {
        return Size { .ppemVal = ppemVal };
    }

    /// Creates a new font size for generating unscaled metrics or outlines in
    /// font units.
    pub static fn unscaled(): Size {
        return Size { .ppemVal = null };
    }

    /// Creates a new font size from points and dots per inch (DPI).
    pub static fn fromPoints(points: f32, dpi: f32): Size {
        return Size { .ppemVal = points * dpi / 72.0 };
    }

    /// Returns the size in pixels per em units, or `null` if unscaled.
    pub fn ppem(): f32? {
        return _.ppemVal;
    }

    /// Returns true if this size represents unscaled font units.
    pub fn isUnscaled(): bool {
        return _.ppemVal == null;
    }

    /// Computes a linear scale factor for this font size and the given
    /// `unitsPerEm` value which can be retrieved from the `head` table or
    /// from the `Metrics` type.
    ///
    /// Returns `1.0` for an unscaled size or when `unitsPerEm == 0`.
    pub fn linearScale(unitsPerEm: u16): f32 {
        if (ppemVal := _.ppemVal) {
            if (unitsPerEm != 0) {
                return ppemVal / @as(f32, @floatFromInt(unitsPerEm));
            }
        }
        return 1.0;
    }

    /// Computes a 16.16 fixed-point scale factor compatible with FreeType's
    /// `FT_MulDiv(ppem * 64, 0x10000, upem)`.
    ///
    /// Returns `Fixed.ZERO` for unscaled sizes or when `unitsPerEm == 0`.
    pub fn fixedLinearScale(unitsPerEm: u16): Fixed {
        if (ppemVal := _.ppemVal) {
            if (unitsPerEm == 0 or ppemVal <= 0.0) {
                return Fixed.ZERO;
            }
            // Scale in 26.6 ppem -> 16.16 Fixed
            const scaledPpem: i64 = @intFromFloat(@round(ppemVal * 64.0));
            const upem64: i64 = @as(i64, unitsPerEm);
            const raw: i64 = @divTrunc(scaledPpem * 0x10000 + @divTrunc(upem64, 2), upem64);
            return Fixed.fromBits(@intCast(std.math.clamp(raw, std.math.minInt(i32), std.math.maxInt(i32))));
        }
        return Fixed.ZERO;
    }

    /// Returns the integer ppem rounded to nearest `u16`, or `0` if unscaled.
    pub fn ppemRounded(): u16 {
        if (ppemVal := _.ppemVal) {
            if (ppemVal <= 0.0) return 0;
            if (ppemVal >= 65535.0) return 65535;
            return @intFromFloat(@round(ppemVal));
        }
        return 0;
    }

    /// Exact equality check.
    pub fn eql(other: Size): bool {
        if (a := _.ppemVal) {
            if (b := other.ppemVal) {
                return a == b;
            }
            return false;
        }
        return other.ppemVal == null;
    }
}

// ============================================================================
// LocationRef
// ============================================================================

/// Reference to an ordered sequence of normalized variation coordinates.
///
/// To convert from user coordinates see `AxisCollection.location`.
pub struct LocationRef {
    coordsSlice: []const NormalizedCoord,

    /// Creates a new `LocationRef` with the given slice of normalized coordinates.
    pub static fn new(coordsSlice: []const NormalizedCoord): LocationRef {
        return LocationRef { .coordsSlice = coordsSlice };
    }

    /// Returns an empty `LocationRef` representing the default instance.
    pub static fn defaultVal(): LocationRef {
        return LocationRef { .coordsSlice = &.{} };
    }

    /// Returns the underlying slice of normalized coordinates.
    pub fn coords(): []const NormalizedCoord {
        return _.coordsSlice;
    }

    /// Returns the number of axes in this location.
    pub fn len(): usize {
        return _.coordsSlice.len;
    }

    /// Returns true if there are no coordinates or all coordinates are zero.
    pub fn isDefault(): bool {
        for (c of _.coordsSlice) {
            if (c.toBits() != 0) return false;
        }
        return true;
    }

    /// Returns the normalized coordinate at `index`, or `NormalizedCoord.ZERO` if out of bounds.
    pub fn get(index: usize): NormalizedCoord {
        if (index < _.coordsSlice.len) {
            return _.coordsSlice[index];
        }
        return NormalizedCoord.ZERO;
    }

    /// Returns effective coordinates slice: empty slice if all coordinates are zero,
    /// otherwise the full coordinate slice.
    pub fn effectiveCoords(): []const NormalizedCoord {
        if (_.isDefault()) {
            return &.{};
        }
        return _.coordsSlice;
    }

    /// Returns true if two `LocationRef`s represent the same effective location.
    pub fn eql(other: LocationRef): bool {
        const maxLen = @max(_.coordsSlice.len, other.coordsSlice.len);
        let i: usize = 0;
        while (i < maxLen) : (i += 1) {
            if (_.get(i).toBits() != other.get(i).toBits()) return false;
        }
        return true;
    }
}

// ============================================================================
// Location
// ============================================================================

/// Maximum inline capacity for small-buffer optimization in `Location`.
pub const LOCATION_INLINE_CAP: usize = 8;

/// Ordered sequence of normalized variation coordinates (owned).
///
/// Stores up to 8 axes inline without heap allocation; spills to heap when
/// `len > 8`.
pub struct Location {
    inlineBuf: [LOCATION_INLINE_CAP]NormalizedCoord,
    heapCoords: std.ArrayListUnmanaged(NormalizedCoord),
    count: usize,
    useHeap: bool,

    /// Creates a new empty `Location`.
    pub static fn empty(): Location {
        return Location {
            .inlineBuf = std.mem.zeroes([LOCATION_INLINE_CAP]NormalizedCoord),
            .heapCoords = std.ArrayListUnmanaged(NormalizedCoord).empty,
            .count = 0,
            .useHeap = false,
        };
    }

    /// Creates a new `Location` of `len` zeroed coordinates.
    pub static fn new(allocator: std.mem.Allocator, axisCount: usize): Location! {
        let loc = Location.empty();
        if (axisCount <= LOCATION_INLINE_CAP) {
            loc.count = axisCount;
            return loc;
        }
        try loc.heapCoords.resize(allocator, axisCount);
        let i: usize = 0;
        while (i < axisCount) : (i += 1) {
            loc.heapCoords.items[i] = NormalizedCoord.ZERO;
        }
        loc.count = axisCount;
        loc.useHeap = true;
        return loc;
    }

    /// Creates a `Location` from an existing slice of coordinates.
    pub static fn fromSlice(allocator: std.mem.Allocator, src: []const NormalizedCoord): Location! {
        let loc = try Location.new(allocator, src.len);
        let dst = loc.coordsMut();
        @memcpy(dst, src);
        return loc;
    }

    /// Releases any heap memory owned by this `Location`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.useHeap) {
            _.heapCoords.deinit(allocator);
            _.useHeap = false;
        }
        _.count = 0;
    }

    /// Returns the number of coordinates.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns a read-only slice of the normalized coordinates.
    pub fn coords(): []const NormalizedCoord {
        if (_.useHeap) {
            return _.heapCoords.items[0.._.count];
        }
        return _.inlineBuf[0.._.count];
    }

    /// Returns a mutable slice of the normalized coordinates.
    pub fn coordsMut(*_): []NormalizedCoord {
        if (_.useHeap) {
            return _.heapCoords.items[0.._.count];
        }
        return _.inlineBuf[0.._.count];
    }

    /// Borrows this location as a `LocationRef`.
    pub fn asRef(): LocationRef {
        return LocationRef.new(_.coords());
    }

    /// Returns true if all coordinates are zero (or empty).
    pub fn isDefault(): bool {
        return _.asRef().isDefault();
    }

    /// Appends a coordinate to this location.
    pub fn push(*_, allocator: std.mem.Allocator, coord: NormalizedCoord): void! {
        if (!_.useHeap and _.count < LOCATION_INLINE_CAP) {
            _.inlineBuf[_.count] = coord;
            _.count += 1;
            return;
        }
        if (!_.useHeap) {
            try _.heapCoords.appendSlice(allocator, _.inlineBuf[0.._.count]);
            _.useHeap = true;
        }
        try _.heapCoords.append(allocator, coord);
        _.count = _.heapCoords.items.len;
    }

    /// Resets all coordinates to zero without changing length.
    pub fn clear(*_) {
        let dst = _.coordsMut();
        let i: usize = 0;
        while (i < dst.len) : (i += 1) {
            dst[i] = NormalizedCoord.ZERO;
        }
    }

    /// Exact comparison against another `Location`.
    pub fn eql(other: Location): bool {
        return _.asRef().eql(other.asRef());
    }
}
