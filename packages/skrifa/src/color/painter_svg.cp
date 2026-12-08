// COLRv0/COLRv1 SVG serializer & palette resolver (`PaletteResolver`,
// `compositeModeToCss`, `renderColorOpsToSvg`).
//
// Companion to `skrifa::color` for rendering or inspecting recorded `ColorPainter`
// streams as standalone SVG markup.

const std = @import("std");
import {
    GlyphId,
    BoundingBoxF32,
} from "../../../font-types/src/index.cp";
import {
    Cpal,
    ColorRecord,
    CompositeMode,
    Extend,
    FOREGROUND_COLOR_INDEX,
} from "../../../read-fonts/src/index.cp";
import {
    ColorOp,
    ColorOpKind,
    ColorPainter,
    Brush,
    BrushKind,
    Transform,
} from "./mod.cp";

// ============================================================================
// PaletteResolver
// ============================================================================

/// Resolves CPAL palette indices (including `0xFFFF` foreground color) into
/// concrete RGBA `ColorRecord`s with alpha multiplication.
pub struct PaletteResolver {
    cpalOpt: Cpal?,
    paletteIndex: u16,
    foreground: ColorRecord,

    pub static fn new(cpalOpt: Cpal?, paletteIndex: u16, foreground: ColorRecord): PaletteResolver {
        return PaletteResolver {
            .cpalOpt = cpalOpt,
            .paletteIndex = paletteIndex,
            .foreground = foreground,
        };
    }

    /// Resolves `(entryIndex, alphaMul)` into an effective RGBA `ColorRecord`.
    pub fn resolve(entryIndex: u16, alphaMul: f32): ColorRecord {
        if (entryIndex == FOREGROUND_COLOR_INDEX) {
            return _.foreground.withMultipliedAlpha(alphaMul);
        }
        if (cpal := _.cpalOpt) {
            if (rec := cpal.paletteEntry(_.paletteIndex, entryIndex)) {
                return rec.withMultipliedAlpha(alphaMul);
            }
        }
        return _.foreground.withMultipliedAlpha(alphaMul);
    }
}

// ============================================================================
// CompositeMode & Extend -> CSS / SVG Mapping
// ============================================================================

/// Maps a COLRv1 `CompositeMode` to its closest CSS/SVG `mix-blend-mode` name.
pub fn compositeModeToCss(mode: CompositeMode): []const u8 {
    return switch (mode) {
        .Clear => "normal",
        .Src => "normal",
        .Dest => "normal",
        .SrcOver => "normal",
        .DestOver => "normal",
        .SrcIn => "normal",
        .DestIn => "normal",
        .SrcOut => "normal",
        .DestOut => "normal",
        .SrcAtop => "normal",
        .DestAtop => "normal",
        .Xor => "difference",
        .Plus => "lighter",
        .Screen => "screen",
        .Overlay => "overlay",
        .Darken => "darken",
        .Lighten => "lighten",
        .ColorDodge => "color-dodge",
        .ColorBurn => "color-burn",
        .HardLight => "hard-light",
        .SoftLight => "soft-light",
        .Difference => "difference",
        .Exclusion => "exclusion",
        .Multiply => "multiply",
        .HslHue => "hue",
        .HslSaturation => "saturation",
        .HslColor => "color",
        .HslLuminosity => "luminosity",
    };
}

/// Maps a COLRv1 `Extend` mode to an SVG `spreadMethod` attribute value.
pub fn extendToSvgSpread(ext: Extend): []const u8 {
    return switch (ext) {
        .Pad => "pad",
        .Repeat => "repeat",
        .Reflect => "reflect",
    };
}

// ============================================================================
// SVG Paint-Graph Serializer
// ============================================================================

/// Serializes a recorded `ColorPainter` command stream into an SVG `<g>` fragment
/// with `<linearGradient>` / `<radialGradient>` / `<clipPath>` / `<g transform=...>`
/// nodes for inspection or rendering.
pub fn serializeColorOpsToSvg(
    allocator: std.mem.Allocator,
    painter: ColorPainter,
    palette: PaletteResolver,
): ([]u8)! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let tmp: [256]u8 = undefined;

    try out.appendSlice(allocator, "<g class=\"colr-glyph\">\n");
    let gradIdx: usize = 0;

    for (op of painter.items()) {
        switch (op.kind) {
            .pushTransform => {
                const t = op.transform;
                const s = std.fmt.bufPrint(
                    &tmp,
                    "  <g transform=\"matrix({d:.4} {d:.4} {d:.4} {d:.4} {d:.4} {d:.4})\">\n",
                    .{ t.xx, t.yx, t.xy, t.yy, t.dx, t.dy },
                ) catch "";
                try out.appendSlice(allocator, s);
            },
            .popTransform => {
                try out.appendSlice(allocator, "  </g>\n");
            },
            .pushClipBox => {
                const b = op.clipBox;
                const s = std.fmt.bufPrint(
                    &tmp,
                    "  <g data-clip-box=\"{d:.2},{d:.2},{d:.2},{d:.2}\">\n",
                    .{ b.xMin, b.yMin, b.xMax, b.yMax },
                ) catch "";
                try out.appendSlice(allocator, s);
            },
            .pushClipGlyph => {
                const s = std.fmt.bufPrint(&tmp, "  <g data-clip-glyph=\"{d}\">\n", .{op.glyphId.toU32()}) catch "";
                try out.appendSlice(allocator, s);
            },
            .popClip => {
                try out.appendSlice(allocator, "  </g>\n");
            },
            .pushLayer => {
                const blend = compositeModeToCss(op.compositeMode);
                const s = std.fmt.bufPrint(&tmp, "  <g style=\"mix-blend-mode:{s}\">\n", .{blend}) catch "";
                try out.appendSlice(allocator, s);
            },
            .popLayer => {
                try out.appendSlice(allocator, "  </g>\n");
            },
            .fill => {
                try appendBrushSvg(allocator, &out, op.brush, palette, &gradIdx, null);
            },
            .fillGlyph => {
                try appendBrushSvg(allocator, &out, op.brush, palette, &gradIdx, op.glyphId);
            },
        }
    }

    try out.appendSlice(allocator, "</g>\n");
    return out.toOwnedSlice(allocator);
}

fn appendBrushSvg(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    brush: Brush,
    palette: PaletteResolver,
    gradIdx: *usize,
    gidOpt: GlyphId?,
): void! {
    let tmp: [256]u8 = undefined;
    switch (brush.kind) {
        .solid => {
            const c = palette.resolve(brush.paletteIndex, brush.alpha);
            if (gid := gidOpt) {
                const s = std.fmt.bufPrint(
                    &tmp,
                    "    <use data-glyph=\"{d}\" fill=\"rgba({d},{d},{d},{d:.3})\"/>\n",
                    .{ gid.toU32(), c.red, c.green, c.blue, c.alphaF32() },
                ) catch "";
                try out.appendSlice(allocator, s);
            } else {
                const s = std.fmt.bufPrint(
                    &tmp,
                    "    <rect fill=\"rgba({d},{d},{d},{d:.3})\"/>\n",
                    .{ c.red, c.green, c.blue, c.alphaF32() },
                ) catch "";
                try out.appendSlice(allocator, s);
            }
        },
        .linearGradient => {
            const id = gradIdx.*;
            gradIdx.* += 1;
            const spread = extendToSvgSpread(brush.extend);
            const s = std.fmt.bufPrint(
                &tmp,
                "    <linearGradient id=\"g{d}\" x1=\"{d:.2}\" y1=\"{d:.2}\" x2=\"{d:.2}\" y2=\"{d:.2}\" spreadMethod=\"{s}\"/>\n",
                .{ id, brush.x0, brush.y0, brush.x1, brush.y1, spread },
            ) catch "";
            try out.appendSlice(allocator, s);
        },
        .radialGradient => {
            const id = gradIdx.*;
            gradIdx.* += 1;
            const spread = extendToSvgSpread(brush.extend);
            const s = std.fmt.bufPrint(
                &tmp,
                "    <radialGradient id=\"g{d}\" fx=\"{d:.2}\" fy=\"{d:.2}\" fr=\"{d:.2}\" cx=\"{d:.2}\" cy=\"{d:.2}\" r=\"{d:.2}\" spreadMethod=\"{s}\"/>\n",
                .{ id, brush.x0, brush.y0, brush.r0, brush.x1, brush.y1, brush.r1, spread },
            ) catch "";
            try out.appendSlice(allocator, s);
        },
        .sweepGradient => {
            const id = gradIdx.*;
            gradIdx.* += 1;
            const s = std.fmt.bufPrint(
                &tmp,
                "    <g data-sweep-gradient=\"g{d}\" cx=\"{d:.2}\" cy=\"{d:.2}\" start=\"{d:.2}\" end=\"{d:.2}\"/>\n",
                .{ id, brush.x0, brush.y0, brush.startAngle, brush.endAngle },
            ) catch "";
            try out.appendSlice(allocator, s);
        },
    }
}
