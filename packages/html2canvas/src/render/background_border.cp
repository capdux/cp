// Background positioning/sizing/repeat & Border path/color geometry (port of render/background.ts & render/border.ts)
const std = @import("std");
import { Bounds } from "../css/layout/bounds.cp";
import { CSSParsedDeclaration } from "../css/declaration.cp";
import { BackgroundClip, BackgroundOrigin, BackgroundRepeat, BackgroundSizeKind, BorderStyle } from "../css/property_descriptors.cp";
import { Color, unpack, packBytes } from "../css/types/color.cp";
import { getAbsoluteValue, getAbsoluteValueForTuple } from "../css/types/length.cp";
import {
    BoundCurves, QuadPath, PathSegment, Vector,
    calculateBorderBox, calculatePaddingBox, calculateContentBox,
    calculateBorderBoxPath, calculatePaddingBoxPath, calculateContentBoxPath,
} from "./geometry.cp";

pub fn calculateBackgroundPositioningArea(origin: BackgroundOrigin, bounds: Bounds, styles: *const CSSParsedDeclaration): Bounds {
    if (origin == BackgroundOrigin.BorderBox) return calculateBorderBox(bounds);
    if (origin == BackgroundOrigin.ContentBox) return calculateContentBox(bounds, styles);
    return calculatePaddingBox(bounds, styles);
}

pub fn calculateBackgroundPaintingArea(curves: BoundCurves, clip: BackgroundClip): QuadPath {
    if (clip == BackgroundClip.BorderBox) return calculateBorderBoxPath(curves);
    if (clip == BackgroundClip.ContentBox) return calculateContentBoxPath(curves);
    return calculatePaddingBoxPath(curves);
}

pub struct BackgroundSizeResult {
    pub width: f64,
    pub height: f64,
}

pub fn calculateBackgroundSize(
    styles: *const CSSParsedDeclaration,
    layer_idx: usize,
    area_w: f64,
    area_h: f64,
    intrinsic_w: f64,
    intrinsic_h: f64,
): BackgroundSizeResult {
    if (styles.background_size.items.len == 0) {
        return BackgroundSizeResult { width: intrinsic_w, height: intrinsic_h };
    }
    const idx = if (layer_idx < styles.background_size.items.len) layer_idx else styles.background_size.items.len - 1;
    const size_info = styles.background_size.items[idx];
    const ratio = if (intrinsic_h > 0.0) intrinsic_w / intrinsic_h else 1.0;

    if (size_info.kind == BackgroundSizeKind.Cover) {
        if (area_w / ratio >= area_h) {
            return BackgroundSizeResult { width: area_w, height: area_w / ratio };
        }
        return BackgroundSizeResult { width: area_h * ratio, height: area_h };
    }
    if (size_info.kind == BackgroundSizeKind.Contain) {
        if (area_w / ratio <= area_h) {
            return BackgroundSizeResult { width: area_w, height: area_w / ratio };
        }
        return BackgroundSizeResult { width: area_h * ratio, height: area_h };
    }
    if (size_info.kind == BackgroundSizeKind.Length) {
        const w = getAbsoluteValue(size_info.width, area_w);
        const h = if (size_info.has_height) getAbsoluteValue(size_info.height, area_h) else w / ratio;
        return BackgroundSizeResult { width: w, height: h };
    }
    return BackgroundSizeResult {
        width: if (intrinsic_w > 0.0) intrinsic_w else area_w,
        height: if (intrinsic_h > 0.0) intrinsic_h else area_h,
    };
}

pub struct BackgroundRenderGeometry {
    pub area: Bounds,
    pub image_width: f64,
    pub image_height: f64,
    pub offset_x: f64,
    pub offset_y: f64,
    pub repeat: BackgroundRepeat,
}

pub fn calculateBackgroundRendering(
    bounds: Bounds,
    styles: *const CSSParsedDeclaration,
    layer_idx: usize,
    intrinsic_w: f64,
    intrinsic_h: f64,
): BackgroundRenderGeometry {
    const origin = if (styles.background_origin.items.len > 0)
        styles.background_origin.items[if (layer_idx < styles.background_origin.items.len) layer_idx else 0]
    else BackgroundOrigin.PaddingBox;

    const area = calculateBackgroundPositioningArea(origin, bounds, styles);
    const sz = calculateBackgroundSize(styles, layer_idx, area.width, area.height, intrinsic_w, intrinsic_h);

    let ox: f64 = 0.0;
    let oy: f64 = 0.0;
    if (styles.background_position.items.len > 0) {
        const pidx = if (layer_idx < styles.background_position.items.len) layer_idx else 0;
        const pos = getAbsoluteValueForTuple(styles.background_position.items[pidx], area.width - sz.width, area.height - sz.height);
        ox = pos[0];
        oy = pos[1];
    }

    const rep = if (styles.background_repeat.items.len > 0)
        styles.background_repeat.items[if (layer_idx < styles.background_repeat.items.len) layer_idx else 0]
    else BackgroundRepeat.Repeat;

    return BackgroundRenderGeometry {
        area: area,
        image_width: sz.width,
        image_height: sz.height,
        offset_x: area.left + ox,
        offset_y: area.top + oy,
        repeat: rep,
    };
}

// --- Border side paths & 3D shading (port of render/border.ts) ---
pub enum BorderSide {
    Top,
    Right,
    Bottom,
    Left,
}

pub struct BorderQuad {
    pub p0: PathSegment,
    pub p1: PathSegment,
    pub p2: PathSegment,
    pub p3: PathSegment,
}

pub fn parsePathForBorder(curves: BoundCurves, side: BorderSide): BorderQuad {
    return switch (side) {
        BorderSide.Top => BorderQuad {
            p0: curves.top_left_border_box,
            p1: curves.top_right_border_box,
            p2: curves.top_right_padding_box.reverse(),
            p3: curves.top_left_padding_box.reverse(),
        },
        BorderSide.Right => BorderQuad {
            p0: curves.top_right_border_box,
            p1: curves.bottom_right_border_box,
            p2: curves.bottom_right_padding_box.reverse(),
            p3: curves.top_right_padding_box.reverse(),
        },
        BorderSide.Bottom => BorderQuad {
            p0: curves.bottom_right_border_box,
            p1: curves.bottom_left_border_box,
            p2: curves.bottom_left_padding_box.reverse(),
            p3: curves.bottom_right_padding_box.reverse(),
        },
        BorderSide.Left => BorderQuad {
            p0: curves.bottom_left_border_box,
            p1: curves.top_left_border_box,
            p2: curves.top_left_padding_box.reverse(),
            p3: curves.bottom_left_padding_box.reverse(),
        },
    };
}

pub fn parsePathForBorderDoubleOuter(curves: BoundCurves, side: BorderSide): BorderQuad {
    return switch (side) {
        BorderSide.Top => BorderQuad {
            p0: curves.top_left_border_box,
            p1: curves.top_right_border_box,
            p2: curves.top_right_border_double_outer_box.reverse(),
            p3: curves.top_left_border_double_outer_box.reverse(),
        },
        BorderSide.Right => BorderQuad {
            p0: curves.top_right_border_box,
            p1: curves.bottom_right_border_box,
            p2: curves.bottom_right_border_double_outer_box.reverse(),
            p3: curves.top_right_border_double_outer_box.reverse(),
        },
        BorderSide.Bottom => BorderQuad {
            p0: curves.bottom_right_border_box,
            p1: curves.bottom_left_border_box,
            p2: curves.bottom_left_border_double_outer_box.reverse(),
            p3: curves.bottom_right_border_double_outer_box.reverse(),
        },
        BorderSide.Left => BorderQuad {
            p0: curves.bottom_left_border_box,
            p1: curves.top_left_border_box,
            p2: curves.top_left_border_double_outer_box.reverse(),
            p3: curves.bottom_left_border_double_outer_box.reverse(),
        },
    };
}

pub fn parsePathForBorderDoubleInner(curves: BoundCurves, side: BorderSide): BorderQuad {
    return switch (side) {
        BorderSide.Top => BorderQuad {
            p0: curves.top_left_border_double_inner_box,
            p1: curves.top_right_border_double_inner_box,
            p2: curves.top_right_padding_box.reverse(),
            p3: curves.top_left_padding_box.reverse(),
        },
        BorderSide.Right => BorderQuad {
            p0: curves.top_right_border_double_inner_box,
            p1: curves.bottom_right_border_double_inner_box,
            p2: curves.bottom_right_padding_box.reverse(),
            p3: curves.top_right_padding_box.reverse(),
        },
        BorderSide.Bottom => BorderQuad {
            p0: curves.bottom_right_border_double_inner_box,
            p1: curves.bottom_left_border_double_inner_box,
            p2: curves.bottom_left_padding_box.reverse(),
            p3: curves.bottom_right_padding_box.reverse(),
        },
        BorderSide.Left => BorderQuad {
            p0: curves.bottom_left_border_double_inner_box,
            p1: curves.top_left_border_double_inner_box,
            p2: curves.top_left_padding_box.reverse(),
            p3: curves.bottom_left_padding_box.reverse(),
        },
    };
}

fn darkenColor(c: Color, factor: f64): Color {
    const rgba = unpack(c);
    const r = ((rgba.r as f64) * factor) as u8;
    const g = ((rgba.g as f64) * factor) as u8;
    const b = ((rgba.b as f64) * factor) as u8;
    return packBytes(r, g, b, rgba.a);
}

fn lightenColor(c: Color, factor: f64): Color {
    const rgba = unpack(c);
    const r = (@min(255.0, (rgba.r as f64) + (255.0 - (rgba.r as f64)) * factor)) as u8;
    const g = (@min(255.0, (rgba.g as f64) + (255.0 - (rgba.g as f64)) * factor)) as u8;
    const b = (@min(255.0, (rgba.b as f64) + (255.0 - (rgba.b as f64)) * factor)) as u8;
    return packBytes(r, g, b, rgba.a);
}

pub fn getShadedBorderColor(base: Color, style: BorderStyle, side: BorderSide): Color {
    const is_top_or_left = side == BorderSide.Top || side == BorderSide.Left;
    if (style == BorderStyle.Inset || style == BorderStyle.Groove) {
        return if (is_top_or_left) darkenColor(base, 0.65) else lightenColor(base, 0.25);
    }
    if (style == BorderStyle.Outset || style == BorderStyle.Ridge) {
        return if (is_top_or_left) lightenColor(base, 0.25) else darkenColor(base, 0.65);
    }
    return base;
}
