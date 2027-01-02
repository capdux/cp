// MSL inline sampler types and `constexpr sampler` emission.
// Ported from `naga-31.0.1/src/back/msl/sampler.rs` and `writer.rs` inline sampler emission.

const std = @import("std");

/// Texture coordinate mode for a Metal inline `constexpr sampler`.
/// Mirrors `naga::back::msl::sampler::Coord`.
pub enum Coord: u8 {
    Normalized = 0,
    Pixel = 1,

    pub fn asStr(): string {
        return switch (_) {
            .Normalized => "normalized",
            .Pixel => "pixel",
        };
    }

    pub fn isDefault(): bool {
        return _ == .Normalized;
    }

    pub fn eql(other: Coord): bool {
        return _ == other;
    }
}

/// Texture addressing mode for a Metal inline `constexpr sampler`.
/// Mirrors `naga::back::msl::sampler::Address`.
pub enum Address: u8 {
    Repeat = 0,
    MirroredRepeat = 1,
    ClampToEdge = 2,
    ClampToZero = 3,
    ClampToBorder = 4,

    pub fn asStr(): string {
        return switch (_) {
            .Repeat => "repeat",
            .MirroredRepeat => "mirrored_repeat",
            .ClampToEdge => "clamp_to_edge",
            .ClampToZero => "clamp_to_zero",
            .ClampToBorder => "clamp_to_border",
        };
    }

    pub fn isDefault(): bool {
        return _ == .ClampToEdge;
    }

    pub fn eql(other: Address): bool {
        return _ == other;
    }
}

/// Border color used when `Address.ClampToBorder` is selected.
/// Mirrors `naga::back::msl::sampler::BorderColor`.
pub enum BorderColor: u8 {
    TransparentBlack = 0,
    OpaqueBlack = 1,
    OpaqueWhite = 2,

    pub fn asStr(): string {
        return switch (_) {
            .TransparentBlack => "transparent_black",
            .OpaqueBlack => "opaque_black",
            .OpaqueWhite => "opaque_white",
        };
    }

    pub fn isDefault(): bool {
        return _ == .TransparentBlack;
    }

    pub fn eql(other: BorderColor): bool {
        return _ == other;
    }
}

/// Magnification, minification, or mipmap filter mode for Metal inline samplers.
/// Mirrors `naga::back::msl::sampler::Filter`.
pub enum Filter: u8 {
    Nearest = 0,
    Linear = 1,

    pub fn asStr(): string {
        return switch (_) {
            .Nearest => "nearest",
            .Linear => "linear",
        };
    }

    pub fn isDefault(): bool {
        return _ == .Nearest;
    }

    pub fn eql(other: Filter): bool {
        return _ == other;
    }
}

/// Depth comparison function for Metal inline comparison samplers.
/// Mirrors `naga::back::msl::sampler::CompareFunc`.
pub enum CompareFunc: u8 {
    Never = 0,
    Less = 1,
    LessEqual = 2,
    Greater = 3,
    GreaterEqual = 4,
    Equal = 5,
    NotEqual = 6,
    Always = 7,

    pub fn asStr(): string {
        return switch (_) {
            .Never => "never",
            .Less => "less",
            .LessEqual => "less_equal",
            .Greater => "greater",
            .GreaterEqual => "greater_equal",
            .Equal => "equal",
            .NotEqual => "not_equal",
            .Always => "always",
        };
    }

    pub fn isDefault(): bool {
        return _ == .Never;
    }

    pub fn eql(other: CompareFunc): bool {
        return _ == other;
    }
}

/// Inclusive/exclusive LOD clamping range `[start, end]` for a Metal inline sampler.
pub struct LodRange {
    start: f32 = 0.0,
    end: f32 = 3.4028234663852886e+38,

    pub static fn init(start: f32, end: f32): LodRange {
        return LodRange{
            start: start,
            end: end,
        };
    }

    pub fn eql(other: LodRange): bool {
        const a_start: u32 = @bitCast(_.start);
        const b_start: u32 = @bitCast(other.start);
        const a_end: u32 = @bitCast(_.end);
        const b_end: u32 = @bitCast(other.end);
        return a_start == b_start && a_end == b_end;
    }
}

/// Complete descriptor for a Metal `constexpr metal::sampler` emitted inline in shader code.
/// Mirrors `naga::back::msl::sampler::InlineSampler`.
pub struct InlineSampler {
    coord: Coord = .Normalized,
    address: [3]Address = [.ClampToEdge, .ClampToEdge, .ClampToEdge],
    border_color: BorderColor = .TransparentBlack,
    mag_filter: Filter = .Nearest,
    min_filter: Filter = .Nearest,
    mip_filter: Filter? = null,
    lod_clamp: LodRange? = null,
    max_anisotropy: u32? = null,
    compare_func: CompareFunc = .Never,

    pub static fn default(): InlineSampler {
        return InlineSampler{
            coord: .Normalized,
            address: [.ClampToEdge, .ClampToEdge, .ClampToEdge],
            border_color: .TransparentBlack,
            mag_filter: .Nearest,
            min_filter: .Nearest,
            mip_filter: null,
            lod_clamp: null,
            max_anisotropy: null,
            compare_func: .Never,
        };
    }

    pub fn eql(other: InlineSampler): bool {
        if (!_.coord.eql(other.coord)) {
            return false;
        }
        if (!_.address[0].eql(other.address[0]) ||
            !_.address[1].eql(other.address[1]) ||
            !_.address[2].eql(other.address[2]))
        {
            return false;
        }
        if (!_.border_color.eql(other.border_color)) {
            return false;
        }
        if (!_.mag_filter.eql(other.mag_filter) || !_.min_filter.eql(other.min_filter)) {
            return false;
        }
        if (_.mip_filter != other.mip_filter) {
            return false;
        }
        if (a_lod := _.lod_clamp) {
            if (b_lod := other.lod_clamp) {
                if (!a_lod.eql(b_lod)) {
                    return false;
                }
            } else {
                return false;
            }
        } else if (other.lod_clamp != null) {
            return false;
        }
        if (_.max_anisotropy != other.max_anisotropy) {
            return false;
        }
        return _.compare_func.eql(other.compare_func);
    }

    /// Returns true if all three texture address modes (s, t, r) are identical.
    pub fn hasUniformAddress(): bool {
        return _.address[0] == _.address[1] && _.address[0] == _.address[2];
    }

    /// Returns true if any axis uses `ClampToBorder`.
    pub fn usesBorderColor(): bool {
        return _.address[0] == .ClampToBorder ||
            _.address[1] == .ClampToBorder ||
            _.address[2] == .ClampToBorder;
    }

    /// Returns true if this sampler enables depth comparison.
    pub fn isComparison(): bool {
        return _.compare_func != .Never;
    }

    /// Returns true if all properties match Metal's default `constexpr sampler()` constructor.
    pub fn isAllDefault(): bool {
        return _.coord == .Normalized &&
            _.address[0] == .ClampToEdge &&
            _.address[1] == .ClampToEdge &&
            _.address[2] == .ClampToEdge &&
            _.border_color == .TransparentBlack &&
            _.mag_filter == .Nearest &&
            _.min_filter == .Nearest &&
            _.mip_filter == null &&
            _.lod_clamp == null &&
            _.max_anisotropy == null &&
            _.compare_func == .Never;
    }
}

fn appendSamplerStr(allocator: std.mem.Allocator, out: auto, s: string): void! {
    if (comptime @hasField(@TypeOf(out.*), "alloc")) {
        * = allocator;
        try out.appendSlice(s);
    } else {
        try out.appendSlice(allocator, s);
    }
}

/// Formats a floating-point literal for Metal sampler `lod_clamp(...)` arguments.
fn writeSamplerFloat(
    allocator: std.mem.Allocator,
    out: auto,
    value: f32,
): void! {
    let buf: [64]u8 = [0; 64];
    const formatted = std.fmt.bufPrint(&buf, "{d}", [value]) catch "0.0";
    try appendSamplerStr(allocator, out, formatted);
    let has_dot = false;
    for (ch of formatted) {
        if (ch == '.' || ch == 'e' || ch == 'E') {
            has_dot = true;
            break;
        }
    }
    if (!has_dot) {
        try appendSamplerStr(allocator, out, ".0");
    }
}

/// Helper for emitting comma-separated MSL sampler constructor arguments.
fn writePropSep(
    allocator: std.mem.Allocator,
    out: auto,
    indent: string,
    is_first: *bool,
): void! {
    if (!is_first.*) {
        try appendSamplerStr(allocator, out, ",\n");
    }
    is_first.* = false;
    try appendSamplerStr(allocator, out, indent);
}

/// Emits the parenthesized property list for a Metal `constexpr metal::sampler`
/// (e.g. `metal::s_address::repeat, metal::mag_filter::linear, ...`).
/// Mirrors `Writer::put_inline_sampler_properties`.
pub fn writeInlineSamplerProperties(
    allocator: std.mem.Allocator,
    out: auto,
    sampler: *const InlineSampler,
    namespace: string,
    indent: string,
): void! {
    let is_first = true;

    // 1. Address mode (s, t, r)
    if (sampler.hasUniformAddress()) {
        if (sampler.address[0] != .ClampToEdge) {
            try writePropSep(allocator, out, indent, &is_first);
            try appendSamplerStr(allocator, out, namespace);
            try appendSamplerStr(allocator, out, "::address::");
            try appendSamplerStr(allocator, out, sampler.address[0].asStr());
        }
    } else {
        const axes: [3]string = ["s_address", "t_address", "r_address"];
        let i: usize = 0;
        while (i < 3) {
            if (sampler.address[i] != .ClampToEdge) {
                try writePropSep(allocator, out, indent, &is_first);
                try appendSamplerStr(allocator, out, namespace);
                try appendSamplerStr(allocator, out, "::");
                try appendSamplerStr(allocator, out, axes[i]);
                try appendSamplerStr(allocator, out, "::");
                try appendSamplerStr(allocator, out, sampler.address[i].asStr());
            }
            i += 1;
        }
    }

    // 2. Border color (only relevant if clamp_to_border is used)
    if (sampler.usesBorderColor() && sampler.border_color != .TransparentBlack) {
        try writePropSep(allocator, out, indent, &is_first);
        try appendSamplerStr(allocator, out, namespace);
        try appendSamplerStr(allocator, out, "::border_color::");
        try appendSamplerStr(allocator, out, sampler.border_color.asStr());
    }

    // 3. Coordinate mode
    if (sampler.coord != .Normalized) {
        try writePropSep(allocator, out, indent, &is_first);
        try appendSamplerStr(allocator, out, namespace);
        try appendSamplerStr(allocator, out, "::coord::");
        try appendSamplerStr(allocator, out, sampler.coord.asStr());
    }

    // 4. Mag & Min filters
    if (sampler.mag_filter == sampler.min_filter) {
        if (sampler.mag_filter != .Nearest) {
            try writePropSep(allocator, out, indent, &is_first);
            try appendSamplerStr(allocator, out, namespace);
            try appendSamplerStr(allocator, out, "::filter::");
            try appendSamplerStr(allocator, out, sampler.mag_filter.asStr());
        }
    } else {
        if (sampler.mag_filter != .Nearest) {
            try writePropSep(allocator, out, indent, &is_first);
            try appendSamplerStr(allocator, out, namespace);
            try appendSamplerStr(allocator, out, "::mag_filter::");
            try appendSamplerStr(allocator, out, sampler.mag_filter.asStr());
        }
        if (sampler.min_filter != .Nearest) {
            try writePropSep(allocator, out, indent, &is_first);
            try appendSamplerStr(allocator, out, namespace);
            try appendSamplerStr(allocator, out, "::min_filter::");
            try appendSamplerStr(allocator, out, sampler.min_filter.asStr());
        }
    }

    // 5. Mip filter
    if (mip := sampler.mip_filter) {
        try writePropSep(allocator, out, indent, &is_first);
        try appendSamplerStr(allocator, out, namespace);
        try appendSamplerStr(allocator, out, "::mip_filter::");
        try appendSamplerStr(allocator, out, mip.asStr());
    }

    // 6. LOD clamp
    if (lod := sampler.lod_clamp) {
        try writePropSep(allocator, out, indent, &is_first);
        try appendSamplerStr(allocator, out, namespace);
        try appendSamplerStr(allocator, out, "::lod_clamp(");
        try writeSamplerFloat(allocator, out, lod.start);
        try appendSamplerStr(allocator, out, ", ");
        try writeSamplerFloat(allocator, out, lod.end);
        try appendSamplerStr(allocator, out, ")");
    }

    // 7. Max anisotropy
    if (aniso := sampler.max_anisotropy) {
        if (aniso > 1) {
            try writePropSep(allocator, out, indent, &is_first);
            try appendSamplerStr(allocator, out, namespace);
            try appendSamplerStr(allocator, out, "::max_anisotropy(");
            let buf: [24]u8 = [0; 24];
            const s = std.fmt.bufPrint(&buf, "{d}", [aniso]) catch "1";
            try appendSamplerStr(allocator, out, s);
            try appendSamplerStr(allocator, out, ")");
        }
    }

    // 8. Compare function
    if (sampler.compare_func != .Never) {
        try writePropSep(allocator, out, indent, &is_first);
        try appendSamplerStr(allocator, out, namespace);
        try appendSamplerStr(allocator, out, "::compare_func::");
        try appendSamplerStr(allocator, out, sampler.compare_func.asStr());
    }
}

/// Emits a full `constexpr metal::sampler <name>(...);` declaration at the given indentation.
pub fn writeInlineSamplerDeclaration(
    allocator: std.mem.Allocator,
    out: auto,
    name: string,
    sampler: *const InlineSampler,
    namespace: string,
    base_indent: string,
    prop_indent: string,
): void! {
    try appendSamplerStr(allocator, out, base_indent);
    try appendSamplerStr(allocator, out, "constexpr ");
    try appendSamplerStr(allocator, out, namespace);
    try appendSamplerStr(allocator, out, "::sampler ");
    try appendSamplerStr(allocator, out, name);
    try appendSamplerStr(allocator, out, "(\n");
    try writeInlineSamplerProperties(allocator, out, sampler, namespace, prop_indent);
    try appendSamplerStr(allocator, out, "\n");
    try appendSamplerStr(allocator, out, base_indent);
    try appendSamplerStr(allocator, out, ");\n");
}
