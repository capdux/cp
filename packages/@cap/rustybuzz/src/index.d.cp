// Type definitions for CP

import { cp_rustybuzz_version, cp_rustybuzz_shape, cp_rustybuzz_measure, cp_rustybuzz_free } from "./_rustybuzz.cp";
export error RustybuzzError { ShapeFailed, OutOfMemory }

export class ShapeMetrics {
    glyph_count: usize,
    total_x_advance: i32,
    units_per_em: u16,
}

export fn version(): &[]u8;
export fn shapeTsv(alloc: std.mem.Allocator, font_data: &[]u8, face_index: u32, text: &[]u8): ![]u8;
export fn measure(font_data: &[]u8, face_index: u32, text: &[]u8): !ShapeMetrics;
