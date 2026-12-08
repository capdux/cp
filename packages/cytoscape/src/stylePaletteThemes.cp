// Cytoscape Scientific & Accessible Color Palettes for Data Mapping (Viridis, Plasma, Inferno, ColorBrewer, Okabe-Ito)
// Plus Continuous Color Ramp Sampling, Discrete Category Colors, and WCAG Auto-Contrast Label Color Picker
const std = @import("std");
import { RgbColor, RgbaColor, lerpColor, contrastRatio } from "./colors.cp";
import { clampF64 } from "./util.cp";

pub enum PaletteKind {
    Viridis,
    Plasma,
    Inferno,
    Blues,
    Reds,
    RdBu,
    OkabeIto,
    Set2,
}

pub const PALETTE_VIRIDIS: [6]RgbColor = .{
    .{ r: 68, g: 1, b: 84 },
    .{ r: 59, g: 82, b: 139 },
    .{ r: 33, g: 145, b: 140 },
    .{ r: 94, g: 201, b: 98 },
    .{ r: 189, g: 223, b: 38 },
    .{ r: 253, g: 231, b: 37 },
};

pub const PALETTE_PLASMA: [6]RgbColor = .{
    .{ r: 13, g: 8, b: 135 },
    .{ r: 106, g: 0, b: 168 },
    .{ r: 177, g: 42, b: 144 },
    .{ r: 225, g: 100, b: 98 },
    .{ r: 252, g: 166, b: 54 },
    .{ r: 240, g: 249, b: 33 },
};

pub const PALETTE_INFERNO: [6]RgbColor = .{
    .{ r: 0, g: 0, b: 4 },
    .{ r: 87, g: 16, b: 110 },
    .{ r: 188, g: 55, b: 84 },
    .{ r: 249, g: 142, b: 9 },
    .{ r: 252, g: 205, b: 37 },
    .{ r: 252, g: 255, b: 164 },
};

pub const PALETTE_BLUES: [6]RgbColor = .{
    .{ r: 239, g: 243, b: 255 },
    .{ r: 198, g: 219, b: 239 },
    .{ r: 158, g: 202, b: 225 },
    .{ r: 107, g: 174, b: 214 },
    .{ r: 49, g: 130, b: 189 },
    .{ r: 8, g: 81, b: 156 },
};

pub const PALETTE_REDS: [6]RgbColor = .{
    .{ r: 254, g: 229, b: 217 },
    .{ r: 252, g: 187, b: 161 },
    .{ r: 252, g: 146, b: 114 },
    .{ r: 251, g: 106, b: 74 },
    .{ r: 222, g: 45, b: 38 },
    .{ r: 165, g: 15, b: 21 },
};

pub const PALETTE_RDBU: [6]RgbColor = .{
    .{ r: 178, g: 24, b: 43 },
    .{ r: 239, g: 138, b: 98 },
    .{ r: 253, g: 219, b: 199 },
    .{ r: 209, g: 229, b: 240 },
    .{ r: 103, g: 169, b: 207 },
    .{ r: 33, g: 102, b: 172 },
};

/// Okabe-Ito 8-color colorblind-safe qualitative palette for categorical node/community coloring.
pub const PALETTE_OKABE_ITO: [8]RgbColor = .{
    .{ r: 230, g: 159, b: 0 },   // orange
    .{ r: 86, g: 180, b: 233 },  // sky blue
    .{ r: 0, g: 158, b: 115 },   // bluish green
    .{ r: 240, g: 228, b: 66 },  // yellow
    .{ r: 0, g: 114, b: 178 },   // blue
    .{ r: 213, g: 94, b: 0 },    // vermilion
    .{ r: 204, g: 121, b: 167 }, // reddish purple
    .{ r: 0, g: 0, b: 0 },       // black
};

pub const PALETTE_SET2: [8]RgbColor = .{
    .{ r: 102, g: 194, b: 165 },
    .{ r: 252, g: 141, b: 98 },
    .{ r: 141, g: 160, b: 203 },
    .{ r: 231, g: 138, b: 195 },
    .{ r: 166, g: 216, b: 84 },
    .{ r: 255, g: 217, b: 47 },
    .{ r: 229, g: 196, b: 148 },
    .{ r: 179, g: 179, b: 179 },
};

pub fn getPaletteStops(kind: PaletteKind): []const RgbColor {
    switch (kind) {
        PaletteKind.Viridis => return &PALETTE_VIRIDIS,
        PaletteKind.Plasma => return &PALETTE_PLASMA,
        PaletteKind.Inferno => return &PALETTE_INFERNO,
        PaletteKind.Blues => return &PALETTE_BLUES,
        PaletteKind.Reds => return &PALETTE_REDS,
        PaletteKind.RdBu => return &PALETTE_RDBU,
        PaletteKind.OkabeIto => return &PALETTE_OKABE_ITO,
        PaletteKind.Set2 => return &PALETTE_SET2,
    }
}

/// Sample a continuous multi-stop color palette at normalized position `t` in [0.0, 1.0].
pub fn sampleColorRamp(kind: PaletteKind, tIn: f64): RgbaColor {
    const stops = getPaletteStops(kind);
    if (stops.len == 0) return RgbaColor{};
    if (stops.len == 1) return stops[0].toRgba(1.0);

    const t = clampF64(tIn, 0.0, 1.0);
    const scaled = t * @as(f64, @floatFromInt(stops.len - 1));
    const idx = @min(@as(usize, @intFromFloat(@floor(scaled))), stops.len - 2);
    const frac = scaled - @as(f64, @floatFromInt(idx));
    return lerpColor(stops[idx].toRgba(1.0), stops[idx + 1].toRgba(1.0), frac);
}

/// Assign a discrete categorical color for cluster/community index `categoryIdx` (wraps around palette).
pub fn categoryColor(kind: PaletteKind, categoryIdx: usize): RgbaColor {
    const stops = getPaletteStops(kind);
    if (stops.len == 0) return RgbaColor{};
    return stops[categoryIdx % stops.len].toRgba(1.0);
}

/// Pick optimal high-contrast label color (black or white) against a node's `bg` color per WCAG contrast ratio.
pub fn autoContrastTextColor(bg: RgbColor): RgbColor {
    const black = RgbColor{ r: 0, g: 0, b: 0 };
    const white = RgbColor{ r: 255, g: 255, b: 255 };
    return if (contrastRatio(bg, white) >= contrastRatio(bg, black)) white else black;
}
