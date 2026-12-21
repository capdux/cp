// Cytoscape Style Value Parser, Unit Conversion, `data(...)` / `mapData(...)` Mappers, and CSS Block Parser
// Ported from cytoscape/src/style/{parse.mjs, string-sheet.mjs}
const std = @import("std");
import { RgbaColor, parseColor, lerpColor } from "./colors.cp";
import { PI } from "./math.cp";
import {
    Value, PropertyMap, trimAscii, eqlIgnoreCase, parseFloatPrefix, parseFloatLoose,
    splitComma, clampF64, lerpF64, camelToDash,
} from "./util.cp";

pub enum LengthUnit {
    Px,
    Percent,
    Em,
    Rad,
    Deg,
    Unitless,
}

pub enum StyleValueKind {
    Keyword,
    Number,
    Color,
    String,
    DataMapper,    // data(field)
    MapDataNumber, // mapData(field, inMin, inMax, outMin, outMax)
    MapDataColor,  // mapData(field, inMin, inMax, colorMin, colorMax)
}

pub struct ParsedStyleValue {
    pub kind: StyleValueKind = StyleValueKind.Keyword,
    pub raw: []u8 = "",
    pub numVal: f64 = 0.0,
    pub unit: LengthUnit = LengthUnit.Px,
    pub colorVal: RgbaColor = RgbaColor{},
    pub mapperField: []u8 = "",
    pub mapInMin: f64 = 0.0,
    pub mapInMax: f64 = 1.0,
    pub mapOutMin: f64 = 0.0,
    pub mapOutMax: f64 = 1.0,
    pub mapColorMin: RgbaColor = RgbaColor{},
    pub mapColorMax: RgbaColor = RgbaColor{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.raw.len > 0) unsafe { allocator.free(_.raw); }
        if (_.mapperField.len > 0) unsafe { allocator.free(_.mapperField); }
        _.raw = "";
        _.mapperField = "";
    }

    pub fn clone(allocator: std.mem.Allocator): !ParsedStyleValue {
        return ParsedStyleValue{
            kind: _.kind,
            raw: if (_.raw.len > 0) try unsafe { allocator.dupe(u8, _.raw) } else "",
            numVal: _.numVal,
            unit: _.unit,
            colorVal: _.colorVal,
            mapperField: if (_.mapperField.len > 0) try unsafe { allocator.dupe(u8, _.mapperField) } else "",
            mapInMin: _.mapInMin,
            mapInMax: _.mapInMax,
            mapOutMin: _.mapOutMin,
            mapOutMax: _.mapOutMax,
            mapColorMin: _.mapColorMin,
            mapColorMax: _.mapColorMax,
        };
    }

    /// Convert angle/length value to pixels or radians.
    pub fn pfValue(): f64 {
        switch (_.unit) {
            LengthUnit.Deg => return _.numVal * PI / 180.0,
            LengthUnit.Em => return _.numVal * 16.0,
            else => return _.numVal,
        }
    }

    /// Evaluate numeric style value against element data (resolving `data()` and `mapData()`).
    pub fn evalNumber(data: PropertyMap, fallback: f64): f64 {
        switch (_.kind) {
            StyleValueKind.Number => return _.pfValue(),
            StyleValueKind.DataMapper => {
                if (v := data.getFloat(_.mapperField)) return v;
                return fallback;
            },
            StyleValueKind.MapDataNumber => {
                const v = data.getFloat(_.mapperField) orelse return _.mapOutMin;
                const denom = _.mapInMax - _.mapInMin;
                if (@abs(denom) < 1e-12) return _.mapOutMin;
                const t = clampF64((v - _.mapInMin) / denom, 0.0, 1.0);
                return lerpF64(_.mapOutMin, _.mapOutMax, t);
            },
            else => return fallback,
        }
    }

    /// Evaluate color style value against element data.
    pub fn evalColor(allocator: std.mem.Allocator, data: PropertyMap, fallback: RgbaColor): RgbaColor {
        switch (_.kind) {
            StyleValueKind.Color => return _.colorVal,
            StyleValueKind.DataMapper => {
                if (s := data.getStr(_.mapperField)) {
                    return parseColor(allocator, s) orelse fallback;
                }
                return fallback;
            },
            StyleValueKind.MapDataColor => {
                const v = data.getFloat(_.mapperField) orelse return _.mapColorMin;
                const denom = _.mapInMax - _.mapInMin;
                if (@abs(denom) < 1e-12) return _.mapColorMin;
                const t = clampF64((v - _.mapInMin) / denom, 0.0, 1.0);
                return lerpColor(_.mapColorMin, _.mapColorMax, t);
            },
            else => return fallback,
        }
    }

    /// Evaluate string/label style value against element data.
    pub fn evalString(allocator: std.mem.Allocator, data: PropertyMap): ![]u8 {
        switch (_.kind) {
            StyleValueKind.DataMapper => {
                if (v := data.get(_.mapperField)) {
                    return try v.toString(allocator);
                }
                return try unsafe { allocator.dupe(u8, "") };
            },
            else => return try unsafe { allocator.dupe(u8, _.raw) },
        }
    }
}

/// Parse a Cytoscape style value string (numbers, units, colors, `data(...)`, `mapData(...)`, keywords).
pub fn parseStyleValue(allocator: std.mem.Allocator, rawIn: []const u8): !ParsedStyleValue {
    const s = trimAscii(rawIn);
    const rawCopy = try unsafe { allocator.dupe(u8, s) };
    errdefer { unsafe { allocator.free(rawCopy); } }

    // 1. Check `data(field)` mapper
    if (s.len > 6 && eqlIgnoreCase(s[0..5], "data(") && s[s.len - 1] == ')') {
        const field = trimAscii(s[5..s.len - 1]);
        const fieldCopy = try unsafe { allocator.dupe(u8, field) };
        return ParsedStyleValue{
            kind: StyleValueKind.DataMapper,
            raw: rawCopy,
            mapperField: fieldCopy,
        };
    }

    // 2. Check `mapData(field, inMin, inMax, outMin, outMax)` mapper
    if (s.len > 9 && eqlIgnoreCase(s[0..8], "mapData(") && s[s.len - 1] == ')') {
        const inner = trimAscii(s[8..s.len - 1]);
        const parts = try splitComma(allocator, inner);
        defer { unsafe { allocator.free(parts); } }
        if (parts.len == 5) {
            const fieldCopy = try unsafe { allocator.dupe(u8, trimAscii(parts[0])) };
            errdefer { unsafe { allocator.free(fieldCopy); } }
            const inMin = parseFloatLoose(parts[1]) orelse 0.0;
            const inMax = parseFloatLoose(parts[2]) orelse 1.0;

            if (cMin := parseColor(allocator, parts[3])) {
                if (cMax := parseColor(allocator, parts[4])) {
                    return ParsedStyleValue{
                        kind: StyleValueKind.MapDataColor,
                        raw: rawCopy,
                        mapperField: fieldCopy,
                        mapInMin: inMin,
                        mapInMax: inMax,
                        mapColorMin: cMin,
                        mapColorMax: cMax,
                    };
                }
            }

            const outMin = if (p := parseFloatPrefix(parts[3])) p.value else 0.0;
            const outMax = if (p := parseFloatPrefix(parts[4])) p.value else 1.0;
            return ParsedStyleValue{
                kind: StyleValueKind.MapDataNumber,
                raw: rawCopy,
                mapperField: fieldCopy,
                mapInMin: inMin,
                mapInMax: inMax,
                mapOutMin: outMin,
                mapOutMax: outMax,
            };
        }
    }

    // 3. Check numeric + optional unit
    if (pref := parseFloatPrefix(s)) {
        const rest = pref.rest;
        if (rest.len == 0) {
            return ParsedStyleValue{
                kind: StyleValueKind.Number,
                raw: rawCopy,
                numVal: pref.value,
                unit: LengthUnit.Unitless,
            };
        } else if (eqlIgnoreCase(rest, "px")) {
            return ParsedStyleValue{
                kind: StyleValueKind.Number,
                raw: rawCopy,
                numVal: pref.value,
                unit: LengthUnit.Px,
            };
        } else if (std.mem.eql(u8, rest, "%")) {
            return ParsedStyleValue{
                kind: StyleValueKind.Number,
                raw: rawCopy,
                numVal: pref.value,
                unit: LengthUnit.Percent,
            };
        } else if (eqlIgnoreCase(rest, "em")) {
            return ParsedStyleValue{
                kind: StyleValueKind.Number,
                raw: rawCopy,
                numVal: pref.value,
                unit: LengthUnit.Em,
            };
        } else if (eqlIgnoreCase(rest, "deg")) {
            return ParsedStyleValue{
                kind: StyleValueKind.Number,
                raw: rawCopy,
                numVal: pref.value,
                unit: LengthUnit.Deg,
            };
        } else if (eqlIgnoreCase(rest, "rad")) {
            return ParsedStyleValue{
                kind: StyleValueKind.Number,
                raw: rawCopy,
                numVal: pref.value,
                unit: LengthUnit.Rad,
            };
        }
    }

    // 4. Check color
    if (col := parseColor(allocator, s)) {
        return ParsedStyleValue{
            kind: StyleValueKind.Color,
            raw: rawCopy,
            colorVal: col,
        };
    }

    // 5. Fallback keyword / string
    return ParsedStyleValue{
        kind: StyleValueKind.Keyword,
        raw: rawCopy,
    };
}

pub struct StyleDecl {
    pub name: []u8,
    pub value: ParsedStyleValue,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        _.value.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !StyleDecl {
        return StyleDecl{
            name: try unsafe { allocator.dupe(u8, _.name) },
            value: try _.value.clone(allocator),
        };
    }
}

pub struct RawCssBlock {
    pub selectorText: []u8,
    pub declarations: std.ArrayListUnmanaged(StyleDecl) = std.ArrayListUnmanaged(StyleDecl).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.selectorText); }
        let i: usize = 0;
        while (i < _.declarations.items.len) {
            _.declarations.items[i].deinit(allocator);
            i += 1;
        }
        _.declarations.deinit(allocator);
    }
}

/// Parse a Cytoscape CSS stylesheet string (e.g. `node { background-color: red; width: 40px; } edge { line-color: #ccc; }`).
pub fn parseCssStylesheet(allocator: std.mem.Allocator, css: []const u8): !std.ArrayListUnmanaged(RawCssBlock) {
    let blocks = std.ArrayListUnmanaged(RawCssBlock).empty;
    errdefer {
        let k: usize = 0;
        while (k < blocks.items.len) {
            blocks.items[k].deinit(allocator);
            k += 1;
        }
        blocks.deinit(allocator);
    }

    let i: usize = 0;
    while (i < css.len) {
        // Skip whitespace & /* ... */ comments
        while (i < css.len) {
            if (css[i] == '/' && i + 1 < css.len && css[i + 1] == '*') {
                i += 2;
                while (i + 1 < css.len && !(css[i] == '*' && css[i + 1] == '/')) i += 1;
                if (i + 1 < css.len) i += 2;
            } else if (css[i] <= 0x20) {
                i += 1;
            } else {
                break;
            }
        }
        if (i >= css.len) break;

        // Read selector until '{'
        const selStart = i;
        while (i < css.len && css[i] != '{') i += 1;
        if (i >= css.len) break;
        const selText = trimAscii(css[selStart..i]);
        i += 1; // consume '{'

        const bodyStart = i;
        while (i < css.len && css[i] != '}') i += 1;
        const bodySlice = css[bodyStart..i];
        if (i < css.len) i += 1; // consume '}'

        if (selText.len == 0) continue;

        let block = RawCssBlock{
            selectorText: try unsafe { allocator.dupe(u8, selText) },
            declarations: std.ArrayListUnmanaged(StyleDecl).empty,
        };
        errdefer block.deinit(allocator);

        // Split declarations by ';'
        let j: usize = 0;
        while (j < bodySlice.len) {
            const dStart = j;
            while (j < bodySlice.len && bodySlice[j] != ';') j += 1;
            const declRaw = trimAscii(bodySlice[dStart..j]);
            if (j < bodySlice.len) j += 1;
            if (declRaw.len == 0) continue;

            if (colon := std.mem.indexOfScalar(u8, declRaw, ':')) {
                const propNameRaw = trimAscii(declRaw[0..colon]);
                const propValRaw = trimAscii(declRaw[colon + 1..]);
                if (propNameRaw.len == 0 || propValRaw.len == 0) continue;
                const propName = try camelToDash(allocator, propNameRaw);
                errdefer { unsafe { allocator.free(propName); } }
                const parsedVal = try parseStyleValue(allocator, propValRaw);
                try block.declarations.append(allocator, StyleDecl{
                    name: propName,
                    value: parsedVal,
                });
            }
        }

        try blocks.append(allocator, block);
    }

    return blocks;
}
