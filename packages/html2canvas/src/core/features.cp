// Runtime feature detection flags (port of core/features.ts)
const std = @import("std");

pub struct Features {
    pub support_range_bounds: bool = true,
    pub support_svg_drawing: bool = true,
    pub support_foreign_object_drawing: bool = true,
    pub support_crossorigin_images: bool = true,
    pub support_response_type: bool = true,
    pub support_svg_images: bool = true,
    pub support_image_rendering: bool = true,
    pub support_webkit_line_clamp: bool = false,
    pub support_box_shadow: bool = true,
    pub support_linear_gradient: bool = true,
    pub support_radial_gradient: bool = true,

    pub static fn defaultFeatures(): Features {
        return Features {};
    }

    pub fn supportsForeignObject(): bool {
        return _.support_foreign_object_drawing && _.support_svg_drawing;
    }

    pub fn supportsCors(): bool {
        return _.support_crossorigin_images && _.support_response_type;
    }
}

pub fn createForeignObjectSvgHeader(width: f64, height: f64, alloc: std.mem.Allocator): ![]u8 {
    return std.fmt.allocPrint(
        alloc,
        "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{d}\" height=\"{d}\"><foreignObject width=\"100%\" height=\"100%\">",
        .{ width, height },
    );
}
