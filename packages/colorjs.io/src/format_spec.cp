// Color.js Format Descriptors, CSS Type Grammar, Global Defaults, and Display Gamut Helpers
// Pure CP port of src/Format.js, src/Type.js, src/defaults.js, src/hooks.js, and src/display.js

import { eqIgnoreCase } from "cap:ascii";
import { Vec3, clamp, mapRange, isNone, skipNone } from "./math_util.cp";
import { SpaceId, getSpaceInfo } from "./spaces_core.cp";
import { convertCoords, inGamutCoords } from "./convert.cp";
import { DeltaEMethod } from "./delta_e.cp";
import { GamutMethod, GamutOptions, toGamutCoords } from "./gamut.cp";
import { Color } from "./color.cp";
import { SerializeFormat, SerializeOptions, serializeColorBuf } from "./serialize.cp";

// ---------------------------------------------------------------------------
// 1. Global Defaults (src/defaults.js)
// ---------------------------------------------------------------------------

pub struct ColorDefaults {
    gamut_mapping: GamutMethod = .LchChroma;
    precision: u32 = 5;
    delta_e: DeltaEMethod = .DeltaE76;
    interpolation_space: SpaceId = .Lab;
    display_space: SpaceId = .Srgb;
    gamut_epsilon: f64 = 0.000075;
}

pub const DEFAULT_SETTINGS: ColorDefaults = ColorDefaults{};

// ---------------------------------------------------------------------------
// 2. CSS Value Type Descriptors (src/Type.js)
// ---------------------------------------------------------------------------

pub enum ValueTypeKind {
    Number,
    Percentage,
    Angle,
}

pub struct ValueTypeSpec {
    kind: ValueTypeKind;
    has_range: bool;
    range_min: f64;
    range_max: f64;
    unit: []const u8;

    static fn number(lo: f64, hi: f64): ValueTypeSpec {
        return ValueTypeSpec{
            kind: .Number,
            has_range: true,
            range_min: lo,
            range_max: hi,
            unit: "",
        };
    }

    static fn numberUnbounded(): ValueTypeSpec {
        return ValueTypeSpec{
            kind: .Number,
            has_range: false,
            range_min: 0.0,
            range_max: 0.0,
            unit: "",
        };
    }

    static fn percentage(lo: f64, hi: f64): ValueTypeSpec {
        return ValueTypeSpec{
            kind: .Percentage,
            has_range: true,
            range_min: lo,
            range_max: hi,
            unit: "%",
        };
    }

    static fn angle(): ValueTypeSpec {
        return ValueTypeSpec{
            kind: .Angle,
            has_range: false,
            range_min: 0.0,
            range_max: 360.0,
            unit: "deg",
        };
    }

    /// Resolve a raw CSS numeric value into the canonical coordinate range `[coord_min, coord_max]`.
    fn resolve(val: f64, coord_min: f64, coord_max: f64): f64 {
        if (isNone(val)) return val;
        switch (_.kind) {
            .Angle => return val,
            .Percentage => {
                if (_.has_range) {
                    return mapRange(0.0, 100.0, _.range_min, _.range_max, val);
                }
                return mapRange(0.0, 100.0, coord_min, coord_max, val);
            },
            .Number => {
                if (_.has_range) {
                    return mapRange(_.range_min, _.range_max, coord_min, coord_max, val);
                }
                return val;
            },
        }
    }

    /// Convert a canonical coordinate value into the serialized numeric value for this type.
    fn serializeVal(val: f64, coord_min: f64, coord_max: f64): f64 {
        if (isNone(val)) return val;
        switch (_.kind) {
            .Angle => return val,
            .Percentage => {
                if (_.has_range) {
                    return mapRange(_.range_min, _.range_max, 0.0, 100.0, val);
                }
                return mapRange(coord_min, coord_max, 0.0, 100.0, val);
            },
            .Number => {
                if (_.has_range) {
                    return mapRange(coord_min, coord_max, _.range_min, _.range_max, val);
                }
                return val;
            },
        }
    }
}

// ---------------------------------------------------------------------------
// 3. Format Descriptors (src/Format.js)
// ---------------------------------------------------------------------------

pub enum FormatKind {
    Function,
    Custom,
}

pub struct FormatDescriptor {
    name: []const u8;
    space: SpaceId;
    kind: FormatKind;
    commas: bool;
    to_gamut: bool;
    can_parse: bool;
    can_serialize: bool;
    serialize_format: SerializeFormat;
    coord_types: [3]ValueTypeSpec;
}

fn valueTypeTriple(a: ValueTypeSpec, b: ValueTypeSpec, c: ValueTypeSpec): [3]ValueTypeSpec {
    const out: [3]ValueTypeSpec = [a, b, c];
    return out;
}

/// Return the default CSS `FormatDescriptor` for a given `SpaceId`.
pub fn getDefaultFormat(space: SpaceId): FormatDescriptor {
    switch (space) {
        .Srgb => return FormatDescriptor{
            name: "rgb",
            space: .Srgb,
            kind: .Function,
            commas: false,
            to_gamut: false,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Rgb,
            coord_types: valueTypeTriple(
                ValueTypeSpec.percentage(0.0, 1.0),
                ValueTypeSpec.percentage(0.0, 1.0),
                ValueTypeSpec.percentage(0.0, 1.0),
            ),
        },
        .Hsl => return FormatDescriptor{
            name: "hsl",
            space: .Hsl,
            kind: .Function,
            commas: false,
            to_gamut: false,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Hsl,
            coord_types: valueTypeTriple(
                ValueTypeSpec.angle(),
                ValueTypeSpec.percentage(0.0, 100.0),
                ValueTypeSpec.percentage(0.0, 100.0),
            ),
        },
        .Hwb => return FormatDescriptor{
            name: "hwb",
            space: .Hwb,
            kind: .Function,
            commas: false,
            to_gamut: false,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Hwb,
            coord_types: valueTypeTriple(
                ValueTypeSpec.angle(),
                ValueTypeSpec.percentage(0.0, 100.0),
                ValueTypeSpec.percentage(0.0, 100.0),
            ),
        },
        .Lab => return FormatDescriptor{
            name: "lab",
            space: .Lab,
            kind: .Function,
            commas: false,
            to_gamut: false,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Lab,
            coord_types: valueTypeTriple(
                ValueTypeSpec.percentage(0.0, 100.0),
                ValueTypeSpec.numberUnbounded(),
                ValueTypeSpec.numberUnbounded(),
            ),
        },
        .Lch => return FormatDescriptor{
            name: "lch",
            space: .Lch,
            kind: .Function,
            commas: false,
            to_gamut: false,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Lch,
            coord_types: valueTypeTriple(
                ValueTypeSpec.percentage(0.0, 100.0),
                ValueTypeSpec.numberUnbounded(),
                ValueTypeSpec.angle(),
            ),
        },
        .Oklab => return FormatDescriptor{
            name: "oklab",
            space: .Oklab,
            kind: .Function,
            commas: false,
            to_gamut: false,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Oklab,
            coord_types: valueTypeTriple(
                ValueTypeSpec.percentage(0.0, 1.0),
                ValueTypeSpec.numberUnbounded(),
                ValueTypeSpec.numberUnbounded(),
            ),
        },
        .Oklch => return FormatDescriptor{
            name: "oklch",
            space: .Oklch,
            kind: .Function,
            commas: false,
            to_gamut: false,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Oklch,
            coord_types: valueTypeTriple(
                ValueTypeSpec.percentage(0.0, 1.0),
                ValueTypeSpec.numberUnbounded(),
                ValueTypeSpec.angle(),
            ),
        },
        else => {
            const info = getSpaceInfo(space);
            return FormatDescriptor{
                name: "color",
                space: space,
                kind: .Function,
                commas: false,
                to_gamut: false,
                can_parse: true,
                can_serialize: true,
                serialize_format: .ColorFunc,
                coord_types: valueTypeTriple(
                    if (info.coords[0].is_angle) ValueTypeSpec.angle() else ValueTypeSpec.numberUnbounded(),
                    if (info.coords[1].is_angle) ValueTypeSpec.angle() else ValueTypeSpec.numberUnbounded(),
                    if (info.coords[2].is_angle) ValueTypeSpec.angle() else ValueTypeSpec.numberUnbounded(),
                ),
            };
        },
    }
}

/// Look up a named format descriptor (e.g. `"hex"`, `"rgb"`, `"rgba"`, `"hsl"`, `"hsla"`, `"hwb"`, `"lab"`, `"lch"`, `"oklab"`, `"oklch"`, `"keyword"`, `"color"`).
pub fn findFormatByName(name: []const u8, fallback_space: SpaceId): FormatDescriptor? {
    if (eqIgnoreCase(name, "hex")) {
        return FormatDescriptor{
            name: "hex",
            space: .Srgb,
            kind: .Custom,
            commas: false,
            to_gamut: true,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Hex,
            coord_types: valueTypeTriple(
                ValueTypeSpec.number(0.0, 255.0),
                ValueTypeSpec.number(0.0, 255.0),
                ValueTypeSpec.number(0.0, 255.0),
            ),
        };
    }
    if (eqIgnoreCase(name, "keyword")) {
        return FormatDescriptor{
            name: "keyword",
            space: .Srgb,
            kind: .Custom,
            commas: false,
            to_gamut: true,
            can_parse: true,
            can_serialize: true,
            serialize_format: .Keyword,
            coord_types: valueTypeTriple(
                ValueTypeSpec.number(0.0, 1.0),
                ValueTypeSpec.number(0.0, 1.0),
                ValueTypeSpec.number(0.0, 1.0),
            ),
        };
    }
    if (eqIgnoreCase(name, "rgb")) return getDefaultFormat(.Srgb);
    if (eqIgnoreCase(name, "rgba")) {
        let d = getDefaultFormat(.Srgb);
        d.name = "rgba";
        d.commas = true;
        d.serialize_format = .Rgba;
        return d;
    }
    if (eqIgnoreCase(name, "hsl")) return getDefaultFormat(.Hsl);
    if (eqIgnoreCase(name, "hsla")) {
        let d = getDefaultFormat(.Hsl);
        d.name = "hsla";
        d.commas = true;
        d.serialize_format = .Hsla;
        return d;
    }
    if (eqIgnoreCase(name, "hwb")) return getDefaultFormat(.Hwb);
    if (eqIgnoreCase(name, "lab")) return getDefaultFormat(.Lab);
    if (eqIgnoreCase(name, "lch")) return getDefaultFormat(.Lch);
    if (eqIgnoreCase(name, "oklab")) return getDefaultFormat(.Oklab);
    if (eqIgnoreCase(name, "oklch")) return getDefaultFormat(.Oklch);
    if (eqIgnoreCase(name, "color")) {
        let d = getDefaultFormat(fallback_space);
        d.name = "color";
        d.serialize_format = .ColorFunc;
        return d;
    }
    return null;
}

// ---------------------------------------------------------------------------
// 4. Display Gamut Selection & Serialization (src/display.js)
// ---------------------------------------------------------------------------

pub struct DisplayOptions {
    space: SpaceId = .Srgb;
    fallback_space: SpaceId = .Srgb;
    gamut_method: GamutMethod = .LchChroma;
    precision: u32 = 5;
}

pub struct DisplayResult {
    color: Color;
    space: SpaceId;
    was_gamut_mapped: bool;
}

/// Prepare a color for display in `opts.space`, falling back or gamut-mapping as needed
/// (pure CP port of Color.js `display()`).
pub fn prepareForDisplay(c: Color, opts: DisplayOptions): DisplayResult {
    const target = opts.space;
    const in_g = inGamutCoords(c.coords, c.space, target, 0.0);
    if (in_g) {
        return DisplayResult{
            color: c.to(target),
            space: target,
            was_gamut_mapped: false,
        };
    }
    const mapped_coords = toGamutCoords(c.coords, c.space, GamutOptions{
        target_space: target,
        method: opts.gamut_method,
    });
    const mapped = Color.init(c.space, mapped_coords, c.alpha).to(target);
    return DisplayResult{
        color: mapped,
        space: target,
        was_gamut_mapped: true,
    };
}

/// Pick the narrowest standard display gamut (`Srgb`, `P3`, `Rec2020`, `ProPhoto`) that contains `c`.
pub fn selectDisplayGamut(c: Color): SpaceId {
    if (inGamutCoords(c.coords, c.space, .Srgb, 0.000075)) return .Srgb;
    if (inGamutCoords(c.coords, c.space, .P3, 0.000075)) return .P3;
    if (inGamutCoords(c.coords, c.space, .Rec2020, 0.000075)) return .Rec2020;
    return .ProPhoto;
}

/// Serialize a color for display in `opts.space` into `buf`.
pub fn displayColorBuf(c: Color, opts: DisplayOptions, buf: []u8): []const u8 {
    const res = prepareForDisplay(c, opts);
    return serializeColorBuf(res.color.space, res.color.coords, res.color.alpha, SerializeOptions{
        format: .Default,
        precision: opts.precision,
        in_gamut: true,
        gamut_method: opts.gamut_method,
    }, buf);
}

// ---------------------------------------------------------------------------
// 5. Simple Hook Registry (src/hooks.js)
// ---------------------------------------------------------------------------

pub enum HookEvent {
    ParseStart,
    ChromaticAdaptationStart,
    ChromaticAdaptationEnd,
    SerializeEnd,
}

pub type HookCallback = fn (coords: *Vec3) void;

pub struct HookRegistry {
    parse_hooks: [4]HookCallback?;
    parse_len: usize;
    cat_hooks: [4]HookCallback?;
    cat_len: usize;

    static fn init(): HookRegistry {
        return HookRegistry{
            parse_hooks: [null, null, null, null],
            parse_len: 0,
            cat_hooks: [null, null, null, null],
            cat_len: 0,
        };
    }

    fn add(*_, event: HookEvent, cb: HookCallback): bool {
        switch (event) {
            .ParseStart => {
                if (_.parse_len >= 4) return false;
                _.parse_hooks[_.parse_len] = cb;
                _.parse_len += 1;
                return true;
            },
            .ChromaticAdaptationStart, .ChromaticAdaptationEnd => {
                if (_.cat_len >= 4) return false;
                _.cat_hooks[_.cat_len] = cb;
                _.cat_len += 1;
                return true;
            },
            .SerializeEnd => return false,
        }
    }

    fn run(event: HookEvent, coords: *Vec3) {
        switch (event) {
            .ParseStart => {
                let i: usize = 0;
                while (i < _.parse_len) : (i += 1) {
                    if (cb := _.parse_hooks[i]) cb(coords);
                }
            },
            .ChromaticAdaptationStart, .ChromaticAdaptationEnd => {
                let i: usize = 0;
                while (i < _.cat_len) : (i += 1) {
                    if (cb := _.cat_hooks[i]) cb(coords);
                }
            },
            .SerializeEnd => {},
        }
    }
}
