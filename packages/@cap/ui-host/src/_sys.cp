// Origin: Derived from _ref/blood/pkg/ui/{ui_host_abi.h,ui_host_abi_gen.h,mac/ui_types.h} (MIT, anomalyco/blood, commit 302a713fa5f2)
// @cap/ui-host — Private low-level C-ABI struct layouts and POSIX dynamic loader declarations.
// Exact binary layout parity with `native/include/cap_ui_types.h` and `@cap/ui/src/gpu/abi.cp`.

export * from "./_consts.cp";

pub @c struct CapQuadInst {
    pub rect: [4]f32 align(16) = [0.0; 4];
    pub clip: [4]f32 align(16) = [0.0; 4];
    pub kind: u32 = 0;
    pub flags: u32 = 0;
    pub radii: [4]f16 align(8) = [0.0; 4];
    pub border: [4]f16 align(8) = [0.0; 4];
    pub fill: [4]f16 align(8) = [0.0; 4];
    pub second_ink: [4]f16 align(8) = [0.0; 4];
    pub shadow: [4]f16 align(8) = [0.0; 4];
}

pub @c struct CapGlyphInst {
    pub pos: [2]f32 align(8) = [0.0; 2];
    pub color: [4]f16 align(8) = [0.0; 4];
    pub size: [2]f16 align(4) = [0.0; 2];
    pub uv_pos: [2]f16 align(4) = [0.0; 2];
    pub uv_size: [2]f16 align(4) = [0.0; 2];
    pub clip_ix: u32 = 0xFFFFFFFF;
}

pub @c struct CapStrokeInst {
    pub ctrl: [4]f32 align(16) = [0.0; 4];
    pub end_w: [4]f32 align(16) = [0.0; 4];
    pub arc: [4]f16 align(8) = [0.0; 4];
    pub ink: [4]f16 align(8) = [0.0; 4];
    pub meta: [4]u32 align(16) = [0; 4];
}

pub @c struct CapTriInst {
    pub a: [2]f32 align(8) = [0.0; 2];
    pub b: [2]f32 align(8) = [0.0; 2];
    pub c: [2]f32 align(8) = [0.0; 2];
    pub ink_a: [4]f16 align(8) = [0.0; 4];
    pub ink_b: [4]f16 align(8) = [0.0; 4];
    pub ink_c: [4]f16 align(8) = [0.0; 4];
    pub meta: [4]u32 align(16) = [0; 4];
}

pub @c struct CapImageInst {
    pub rect: [4]f32 align(16) = [0.0; 4];
    pub clip: [4]f32 align(16) = [0.0; 4];
    pub uv: [4]f32 align(16) = .{ 0.0, 0.0, 1.0, 1.0 };
    pub tint: [4]f16 align(8) = .{ 1.0, 1.0, 1.0, 1.0 };
    pub image: u32 = 0;
    pub flags: u32 = 0;
}

pub @c struct CapTextRun {
    pub rect: [4]f32 align(16) = [0.0; 4];
    pub clip: [4]f32 align(16) = [0.0; 4];
    pub byte_off: u32 = 0;
    pub byte_len: u32 = 0;
    pub size_milli: u16 = 0;
    pub face: u8 = 0;
    pub align_bits: u8 = 0;
    pub rgba: [4]u8 = .{ 255, 255, 255, 255 };
    pub shift: [2]f32 align(8) = [0.0; 2];
    pub loose: f32 = 0.0;
    pub fade_y: f32 = 0.0;
}

pub @c struct CapIconRun {
    pub rect: [4]f32 align(16) = [0.0; 4];
    pub clip: [4]f32 align(16) = [0.0; 4];
    pub byte_off: u32 = 0;
    pub byte_len: u32 = 0;
    pub size_milli: u16 = 0;
    pub kind: u8 = 0;
    pub weight: u8 = 0;
    pub rgba: [4]u8 = .{ 255, 255, 255, 255 };
}

pub @c struct CapHostEvent {
    pub kind: u32 = 0;
    pub mods: u32 = 0;
    pub a: i32 = 0;
    pub b: i32 = 0;
    pub t_ns: u64 = 0;
}

pub @c struct CapClipRect {
    pub rect: [4]f32 align(16) = [0.0; 4];
    pub radii: [4]f32 align(16) = [0.0; 4];
}

pub @c struct CapGlassKnobs {
    pub glass_opacity: f32 = 0.0;
    pub frost_opacity: f32 = 0.0;
    pub tint_alpha: f32 = 0.0;
    pub corner_radius: f32 = 0.0;
    pub tint_rgb: u32 = 0;
    pub style: u32 = 0;
    pub appearance: u32 = 0;
}

pub @c struct CapDisplayMetrics {
    pub frame: [4]f32 align(16) = [0.0; 4];
    pub visible: [4]f32 align(16) = [0.0; 4];
    pub safe_insets: [4]f32 align(16) = [0.0; 4];
    pub aux_top_left_w: f32 = 0.0;
    pub aux_top_right_w: f32 = 0.0;
    pub scale: f32 = 1.0;
    pub flags: u32 = 0;
}

pub @c struct CapA11yNode {
    pub id: u64 = 0;
    pub parent: u64 = 0;
    pub x: f32 = 0.0;
    pub y: f32 = 0.0;
    pub w: f32 = 0.0;
    pub h: f32 = 0.0;
    pub label_at: u32 = 0;
    pub label_len: u32 = 0;
    pub value_at: u32 = 0;
    pub value_len: u32 = 0;
    pub pos_in_set: u32 = 0;
    pub set_size: u32 = 0;
    pub role: u8 = 0;
    pub flags: u8 = 0;
    pub reserved: u16 = 0;
    pub pad: u32 = 0;
}

pub @c struct CapImeCursor {
    pub x: f32 = 0.0;
    pub y: f32 = 0.0;
    pub w: f32 = 0.0;
    pub h: f32 = 0.0;
    pub sel_start: u32 = 0;
    pub sel_end: u32 = 0;
    pub active: u32 = 0;
    pub pad: u32 = 0;
}

pub @c struct CapShapedGlyph {
    pub gid: u32 = 0;
    pub cluster: u32 = 0;
    pub x_advance: f32 = 0.0;
    pub y_advance: f32 = 0.0;
    pub x_offset: f32 = 0.0;
    pub y_offset: f32 = 0.0;
}

// POSIX dynamic loader primitives (resolved from standard libc)
pub @c {
    fn dlopen(filename: ([*:0]const u8)?, flags: c_int): usize;
    fn dlsym(handle: usize, symbol: [*:0]const u8): usize;
    fn getenv(name: [*:0]const u8): ([*:0]const u8)?;
}
