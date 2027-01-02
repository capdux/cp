// clean-css/src/options.cp — Compatibility, Format, OptimizationLevel, RoundingPrecision & CleanCSS Options
import { isDigit, strEq, eqIgnoreCase, startsWith, trim } from "cap:ascii";
import { parseI64, parseU64 } from "cap:fmt";
import { splitTopLevel, inStringList } from "./utils.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

// ---------------------------------------------------------------------------
// Compatibility options (mirrors lib/options/compatibility.js)
// ---------------------------------------------------------------------------
pub struct CompatibilityColors {
    pub hex_alpha: bool = false,
    pub opacity: bool = true,
}

pub struct CompatibilityCustomUnits {
    pub rpx: bool = false,
}

pub struct CompatibilityProperties {
    pub background_clip_merging: bool = true,
    pub background_origin_merging: bool = true,
    pub background_size_merging: bool = true,
    pub colors: bool = true,
    pub ie_bang_hack: bool = false,
    pub ie_filters: bool = false,
    pub ie_prefix_hack: bool = false,
    pub ie_suffix_hack: bool = false,
    pub merging: bool = true,
    pub shorter_length_units: bool = false,
    pub space_after_closing_brace: bool = true,
    pub url_quotes: bool = true,
    pub zero_units: bool = true,
}

pub const DEFAULT_MERGEABLE_PSEUDO_CLASSES: [28]string = [
    ":active",
    ":after",
    ":before",
    ":checked",
    ":disabled",
    ":empty",
    ":enabled",
    ":first-child",
    ":first-letter",
    ":first-line",
    ":first-of-type",
    ":focus",
    ":hover",
    ":lang",
    ":last-child",
    ":last-of-type",
    ":link",
    ":not",
    ":nth-child",
    ":nth-last-child",
    ":nth-last-of-type",
    ":nth-of-type",
    ":only-child",
    ":only-of-type",
    ":root",
    ":target",
    ":visited",
    ":where",
];

pub const IE8_MERGEABLE_PSEUDO_CLASSES: [7]string = [
    ":after",
    ":before",
    ":first-child",
    ":first-letter",
    ":focus",
    ":hover",
    ":visited",
];

pub const IE7_MERGEABLE_PSEUDO_CLASSES: [4]string = [
    ":first-child",
    ":first-letter",
    ":hover",
    ":visited",
];

pub const DEFAULT_MERGEABLE_PSEUDO_ELEMENTS: [4]string = [
    "::after",
    "::before",
    "::first-letter",
    "::first-line",
];

pub struct CompatibilitySelectors {
    pub adjacent_space: bool = false,
    pub ie7_hack: bool = false,
    pub mergeable_pseudo_classes: []const string = DEFAULT_MERGEABLE_PSEUDO_CLASSES[0..],
    pub mergeable_pseudo_elements: []const string = DEFAULT_MERGEABLE_PSEUDO_ELEMENTS[0..],
    pub merge_limit: usize = 8191,
    pub multiple_pseudo_merging: bool = true,
}

pub struct CompatibilityUnits {
    pub ch: bool = true,
    pub inch: bool = true,
    pub pc: bool = true,
    pub pt: bool = true,
    pub rem: bool = true,
    pub vh: bool = true,
    pub vm: bool = true,
    pub vmax: bool = true,
    pub vmin: bool = true,
    pub vw: bool = true,
}

pub struct Compatibility {
    pub colors: CompatibilityColors = CompatibilityColors{},
    pub custom_units: CompatibilityCustomUnits = CompatibilityCustomUnits{},
    pub properties: CompatibilityProperties = CompatibilityProperties{},
    pub selectors: CompatibilitySelectors = CompatibilitySelectors{},
    pub units: CompatibilityUnits = CompatibilityUnits{},

    pub static fn defaultCompat(): Compatibility {
        return Compatibility{};
    }

    pub static fn ie11(): Compatibility {
        let c = Compatibility{};
        c.properties.ie_suffix_hack = true;
        return c;
    }

    pub static fn ie10(): Compatibility {
        return Compatibility.ie11();
    }

    pub static fn ie9(): Compatibility {
        let c = Compatibility.ie10();
        c.properties.ie_filters = true;
        return c;
    }

    pub static fn ie8(): Compatibility {
        let c = Compatibility.ie9();
        c.colors.opacity = false;
        c.properties.background_clip_merging = false;
        c.properties.background_origin_merging = false;
        c.properties.background_size_merging = false;
        c.properties.ie_prefix_hack = true;
        c.properties.merging = false;
        c.selectors.mergeable_pseudo_classes = IE8_MERGEABLE_PSEUDO_CLASSES[0..];
        c.selectors.mergeable_pseudo_elements = [];
        c.units.ch = false;
        c.units.rem = false;
        c.units.vh = false;
        c.units.vm = false;
        c.units.vmax = false;
        c.units.vmin = false;
        c.units.vw = false;
        return c;
    }

    pub static fn ie7(): Compatibility {
        let c = Compatibility.ie8();
        c.properties.ie_bang_hack = true;
        c.selectors.ie7_hack = true;
        c.selectors.mergeable_pseudo_classes = IE7_MERGEABLE_PSEUDO_CLASSES[0..];
        return c;
    }

    // Parse compatibility string such as "ie8", "ie9,+colors.opacity,-properties.zeroUnits"
    pub static fn fromString(spec: string): Compatibility {
        let trimmed = trim(spec);
        if (trimmed.len == 0 || strEq(trimmed, "*")) {
            return Compatibility.defaultCompat();
        }
        if (eqIgnoreCase(trimmed, "ie11")) return Compatibility.ie11();
        if (eqIgnoreCase(trimmed, "ie10")) return Compatibility.ie10();
        if (eqIgnoreCase(trimmed, "ie9")) return Compatibility.ie9();
        if (eqIgnoreCase(trimmed, "ie8")) return Compatibility.ie8();
        if (eqIgnoreCase(trimmed, "ie7")) return Compatibility.ie7();

        let base = Compatibility.defaultCompat();
        let pos: usize = 0;
        let first = true;
        while (pos < trimmed.len) {
            let next_comma = pos;
            while (next_comma < trimmed.len && trimmed[next_comma] != ',') {
                next_comma += 1;
            }
            let part = trim(trimmed[pos..next_comma]);
            pos = if (next_comma < trimmed.len) next_comma + 1 else trimmed.len;
            if (part.len == 0) continue;

            if (first && part[0] != '+' && part[0] != '-') {
                if (eqIgnoreCase(part, "ie11")) base = Compatibility.ie11()
                else if (eqIgnoreCase(part, "ie10")) base = Compatibility.ie10()
                else if (eqIgnoreCase(part, "ie9")) base = Compatibility.ie9()
                else if (eqIgnoreCase(part, "ie8")) base = Compatibility.ie8()
                else if (eqIgnoreCase(part, "ie7")) base = Compatibility.ie7();
                first = false;
                continue;
            }
            first = false;

            let enable = part[0] == '+';
            let flag = if (part[0] == '+' || part[0] == '-') part[1..] else part;
            base.applyFlag(flag, enable);
        }
        return base;
    }

    pub fn applyFlag(*_, flag: string, enable: bool) {
        if (strEq(flag, "colors.hexAlpha")) _.colors.hex_alpha = enable
        else if (strEq(flag, "colors.opacity")) _.colors.opacity = enable
        else if (strEq(flag, "customUnits.rpx")) _.custom_units.rpx = enable
        else if (strEq(flag, "properties.backgroundClipMerging")) _.properties.background_clip_merging = enable
        else if (strEq(flag, "properties.backgroundOriginMerging")) _.properties.background_origin_merging = enable
        else if (strEq(flag, "properties.backgroundSizeMerging")) _.properties.background_size_merging = enable
        else if (strEq(flag, "properties.colors")) _.properties.colors = enable
        else if (strEq(flag, "properties.ieBangHack")) _.properties.ie_bang_hack = enable
        else if (strEq(flag, "properties.ieFilters")) _.properties.ie_filters = enable
        else if (strEq(flag, "properties.iePrefixHack")) _.properties.ie_prefix_hack = enable
        else if (strEq(flag, "properties.ieSuffixHack")) _.properties.ie_suffix_hack = enable
        else if (strEq(flag, "properties.merging")) _.properties.merging = enable
        else if (strEq(flag, "properties.shorterLengthUnits")) _.properties.shorter_length_units = enable
        else if (strEq(flag, "properties.spaceAfterClosingBrace")) _.properties.space_after_closing_brace = enable
        else if (strEq(flag, "properties.urlQuotes")) _.properties.url_quotes = enable
        else if (strEq(flag, "properties.zeroUnits")) _.properties.zero_units = enable
        else if (strEq(flag, "selectors.adjacentSpace")) _.selectors.adjacent_space = enable
        else if (strEq(flag, "selectors.ie7Hack")) _.selectors.ie7_hack = enable
        else if (strEq(flag, "selectors.multiplePseudoMerging")) _.selectors.multiple_pseudo_merging = enable
        else if (strEq(flag, "units.ch")) _.units.ch = enable
        else if (strEq(flag, "units.in")) _.units.inch = enable
        else if (strEq(flag, "units.pc")) _.units.pc = enable
        else if (strEq(flag, "units.pt")) _.units.pt = enable
        else if (strEq(flag, "units.rem")) _.units.rem = enable
        else if (strEq(flag, "units.vh")) _.units.vh = enable
        else if (strEq(flag, "units.vm")) _.units.vm = enable
        else if (strEq(flag, "units.vmax")) _.units.vmax = enable
        else if (strEq(flag, "units.vmin")) _.units.vmin = enable
        else if (strEq(flag, "units.vw")) _.units.vw = enable;
    }

    pub fn isUnitSupported(unit: string): bool {
        if (eqIgnoreCase(unit, "ch")) return _.units.ch;
        if (eqIgnoreCase(unit, "in")) return _.units.inch;
        if (eqIgnoreCase(unit, "pc")) return _.units.pc;
        if (eqIgnoreCase(unit, "pt")) return _.units.pt;
        if (eqIgnoreCase(unit, "rem")) return _.units.rem;
        if (eqIgnoreCase(unit, "vh")) return _.units.vh;
        if (eqIgnoreCase(unit, "vm")) return _.units.vm;
        if (eqIgnoreCase(unit, "vmax")) return _.units.vmax;
        if (eqIgnoreCase(unit, "vmin")) return _.units.vmin;
        if (eqIgnoreCase(unit, "vw")) return _.units.vw;
        if (eqIgnoreCase(unit, "rpx")) return _.custom_units.rpx;
        return true;
    }
}

// ---------------------------------------------------------------------------
// Format options (mirrors lib/options/format.js)
// ---------------------------------------------------------------------------
pub struct FormatBreaks {
    pub after_at_rule: bool = false,
    pub after_block_begins: bool = false,
    pub after_block_ends: bool = false,
    pub after_comment: bool = false,
    pub after_property: bool = false,
    pub after_rule_begins: bool = false,
    pub after_rule_ends: bool = false,
    pub before_block_ends: bool = false,
    pub between_selectors: bool = false,

    pub static fn all(v: bool): FormatBreaks {
        return FormatBreaks{
            after_at_rule: v,
            after_block_begins: v,
            after_block_ends: v,
            after_comment: v,
            after_property: v,
            after_rule_begins: v,
            after_rule_ends: v,
            before_block_ends: v,
            between_selectors: v,
        };
    }
}

pub struct FormatSpaces {
    pub around_selector_relation: bool = false,
    pub before_block_begins: bool = false,
    pub before_value: bool = false,

    pub static fn all(v: bool): FormatSpaces {
        return FormatSpaces{
            around_selector_relation: v,
            before_block_begins: v,
            before_value: v,
        };
    }
}

pub struct FormatOptions {
    pub enabled: bool = false,
    pub breaks: FormatBreaks = FormatBreaks{},
    pub break_with: string = "\n",
    pub indent_by: usize = 0,
    pub indent_with: u8 = ' ',
    pub spaces: FormatSpaces = FormatSpaces{},
    pub wrap_at: usize = 0,
    pub semicolon_after_last_property: bool = false,

    pub static fn minified(): FormatOptions {
        return FormatOptions{ enabled: false };
    }

    pub static fn beautify(): FormatOptions {
        return FormatOptions{
            enabled: true,
            breaks: FormatBreaks.all(true),
            break_with: "\n",
            indent_by: 2,
            indent_with: ' ',
            spaces: FormatSpaces.all(true),
            wrap_at: 0,
            semicolon_after_last_property: false,
        };
    }

    pub static fn keepBreaks(): FormatOptions {
        return FormatOptions{
            enabled: true,
            breaks: FormatBreaks{
                after_at_rule: true,
                after_block_begins: true,
                after_block_ends: true,
                after_comment: true,
                after_property: false,
                after_rule_begins: false,
                after_rule_ends: true,
                before_block_ends: true,
                between_selectors: false,
            },
            break_with: "\n",
            indent_by: 0,
            indent_with: ' ',
            spaces: FormatSpaces.all(false),
            wrap_at: 0,
            semicolon_after_last_property: false,
        };
    }

    pub static fn fromString(spec: string): FormatOptions {
        let t = trim(spec);
        if (t.len == 0) return FormatOptions.minified();
        if (strEq(t, "beautify")) return FormatOptions.beautify();
        if (strEq(t, "keep-breaks")) return FormatOptions.keepBreaks();

        let fmt = FormatOptions{ enabled: true };
        let pos: usize = 0;
        while (pos < t.len) {
            let end = pos;
            while (end < t.len && t[end] != ';') {
                end += 1;
            }
            let dir = trim(t[pos..end]);
            pos = if (end < t.len) end + 1 else t.len;
            if (dir.len == 0) continue;

            let colon: usize = 0;
            while (colon < dir.len && dir[colon] != ':') {
                colon += 1;
            }
            if (colon >= dir.len) continue;
            let key = trim(dir[0..colon]);
            let val = trim(dir[(colon + 1)..]);

            if (strEq(key, "indentBy")) {
                if (n := parseU64(val)) {
                    fmt.indent_by = n as usize;
                }
            } else if (strEq(key, "wrapAt")) {
                if (n := parseU64(val)) {
                    fmt.wrap_at = n as usize;
                }
            } else if (strEq(key, "indentWith")) {
                if (strEq(val, "tab") || strEq(val, "\t")) fmt.indent_with = '\t'
                else fmt.indent_with = ' ';
            } else if (strEq(key, "breakWith")) {
                if (strEq(val, "crlf") || strEq(val, "windows") || strEq(val, "\r\n")) fmt.break_with = "\r\n"
                else fmt.break_with = "\n";
            } else if (strEq(key, "semicolonAfterLastProperty")) {
                fmt.semicolon_after_last_property = strEq(val, "true") || strEq(val, "on");
            } else if (strEq(key, "breaks")) {
                fmt.parseBreakPairs(val);
            } else if (strEq(key, "spaces")) {
                fmt.parseSpacePairs(val);
            }
        }
        return fmt;
    }

    fn parseBreakPairs(*_, val: string) {
        let pos: usize = 0;
        while (pos < val.len) {
            let end = pos;
            while (end < val.len && val[end] != ',') end += 1;
            let pair = trim(val[pos..end]);
            pos = if (end < val.len) end + 1 else val.len;
            let eq: usize = 0;
            while (eq < pair.len && pair[eq] != '=') eq += 1;
            if (eq >= pair.len) continue;
            let k = trim(pair[0..eq]);
            let v_str = trim(pair[(eq + 1)..]);
            let v = strEq(v_str, "true") || strEq(v_str, "on") || strEq(v_str, "1");
            if (strEq(k, "afterAtRule")) _.breaks.after_at_rule = v
            else if (strEq(k, "afterBlockBegins")) _.breaks.after_block_begins = v
            else if (strEq(k, "afterBlockEnds")) _.breaks.after_block_ends = v
            else if (strEq(k, "afterComment")) _.breaks.after_comment = v
            else if (strEq(k, "afterProperty")) _.breaks.after_property = v
            else if (strEq(k, "afterRuleBegins")) _.breaks.after_rule_begins = v
            else if (strEq(k, "afterRuleEnds")) _.breaks.after_rule_ends = v
            else if (strEq(k, "beforeBlockEnds")) _.breaks.before_block_ends = v
            else if (strEq(k, "betweenSelectors")) _.breaks.between_selectors = v;
        }
    }

    fn parseSpacePairs(*_, val: string) {
        let pos: usize = 0;
        while (pos < val.len) {
            let end = pos;
            while (end < val.len && val[end] != ',') end += 1;
            let pair = trim(val[pos..end]);
            pos = if (end < val.len) end + 1 else val.len;
            let eq: usize = 0;
            while (eq < pair.len && pair[eq] != '=') eq += 1;
            if (eq >= pair.len) continue;
            let k = trim(pair[0..eq]);
            let v_str = trim(pair[(eq + 1)..]);
            let v = strEq(v_str, "true") || strEq(v_str, "on") || strEq(v_str, "1");
            if (strEq(k, "aroundSelectorRelation")) _.spaces.around_selector_relation = v
            else if (strEq(k, "beforeBlockBegins")) _.spaces.before_block_begins = v
            else if (strEq(k, "beforeValue")) _.spaces.before_value = v;
        }
    }
}

// ---------------------------------------------------------------------------
// Rounding precision (mirrors lib/options/rounding-precision.js)
// ---------------------------------------------------------------------------
pub const PRECISION_OFF: i32 = -1;

pub struct RoundingPrecision {
    pub default_precision: i32 = PRECISION_OFF,
    pub px: i32 = PRECISION_OFF,
    pub em: i32 = PRECISION_OFF,
    pub rem: i32 = PRECISION_OFF,
    pub pct: i32 = PRECISION_OFF,
    pub vh: i32 = PRECISION_OFF,
    pub vw: i32 = PRECISION_OFF,
    pub vmin: i32 = PRECISION_OFF,
    pub vmax: i32 = PRECISION_OFF,
    pub cm: i32 = PRECISION_OFF,
    pub mm: i32 = PRECISION_OFF,
    pub inch: i32 = PRECISION_OFF,
    pub pt: i32 = PRECISION_OFF,
    pub pc: i32 = PRECISION_OFF,
    pub ex: i32 = PRECISION_OFF,
    pub ch: i32 = PRECISION_OFF,
    pub s: i32 = PRECISION_OFF,
    pub ms: i32 = PRECISION_OFF,
    pub deg: i32 = PRECISION_OFF,
    pub rad: i32 = PRECISION_OFF,
    pub grad: i32 = PRECISION_OFF,
    pub turn: i32 = PRECISION_OFF,

    pub static fn disabled(): RoundingPrecision {
        return RoundingPrecision{};
    }

    pub static fn all(p: i32): RoundingPrecision {
        return RoundingPrecision{
            default_precision: p,
            px: p,
            em: p,
            rem: p,
            pct: p,
            vh: p,
            vw: p,
            vmin: p,
            vmax: p,
            cm: p,
            mm: p,
            inch: p,
            pt: p,
            pc: p,
            ex: p,
            ch: p,
            s: p,
            ms: p,
            deg: p,
            rad: p,
            grad: p,
            turn: p,
        };
    }

    // Parse "all=2" or "px=2,em=3,*=1"
    pub static fn fromString(spec: string): RoundingPrecision {
        let t = trim(spec);
        if (t.len == 0 || strEq(t, "off") || strEq(t, "-1")) {
            return RoundingPrecision.disabled();
        }
        if (n := parseI64(t)) {
            return RoundingPrecision.all(n as i32);
        }
        let rp = RoundingPrecision.disabled();
        let pos: usize = 0;
        while (pos < t.len) {
            let end = pos;
            while (end < t.len && t[end] != ',') end += 1;
            let pair = trim(t[pos..end]);
            pos = if (end < t.len) end + 1 else t.len;
            let eq: usize = 0;
            while (eq < pair.len && pair[eq] != '=') eq += 1;
            if (eq >= pair.len) continue;
            let unit = trim(pair[0..eq]);
            let val_str = trim(pair[(eq + 1)..]);
            let p: i32 = if (strEq(val_str, "off")) PRECISION_OFF else (if (v := parseI64(val_str)) v as i32 else PRECISION_OFF);

            if (strEq(unit, "*") || strEq(unit, "all")) {
                rp = RoundingPrecision.all(p);
            } else {
                rp.setUnit(unit, p);
            }
        }
        return rp;
    }

    pub fn setUnit(*_, unit: string, p: i32) {
        if (eqIgnoreCase(unit, "px")) _.px = p
        else if (eqIgnoreCase(unit, "em")) _.em = p
        else if (eqIgnoreCase(unit, "rem")) _.rem = p
        else if (strEq(unit, "%")) _.pct = p
        else if (eqIgnoreCase(unit, "vh")) _.vh = p
        else if (eqIgnoreCase(unit, "vw")) _.vw = p
        else if (eqIgnoreCase(unit, "vmin")) _.vmin = p
        else if (eqIgnoreCase(unit, "vmax")) _.vmax = p
        else if (eqIgnoreCase(unit, "cm")) _.cm = p
        else if (eqIgnoreCase(unit, "mm")) _.mm = p
        else if (eqIgnoreCase(unit, "in")) _.inch = p
        else if (eqIgnoreCase(unit, "pt")) _.pt = p
        else if (eqIgnoreCase(unit, "pc")) _.pc = p
        else if (eqIgnoreCase(unit, "ex")) _.ex = p
        else if (eqIgnoreCase(unit, "ch")) _.ch = p
        else if (eqIgnoreCase(unit, "s")) _.s = p
        else if (eqIgnoreCase(unit, "ms")) _.ms = p
        else if (eqIgnoreCase(unit, "deg")) _.deg = p
        else if (eqIgnoreCase(unit, "rad")) _.rad = p
        else if (eqIgnoreCase(unit, "grad")) _.grad = p
        else if (eqIgnoreCase(unit, "turn")) _.turn = p;
    }

    pub fn forUnit(unit: string): i32 {
        if (eqIgnoreCase(unit, "px")) return _.px;
        if (eqIgnoreCase(unit, "em")) return _.em;
        if (eqIgnoreCase(unit, "rem")) return _.rem;
        if (strEq(unit, "%")) return _.pct;
        if (eqIgnoreCase(unit, "vh")) return _.vh;
        if (eqIgnoreCase(unit, "vw")) return _.vw;
        if (eqIgnoreCase(unit, "vmin")) return _.vmin;
        if (eqIgnoreCase(unit, "vmax")) return _.vmax;
        if (eqIgnoreCase(unit, "cm")) return _.cm;
        if (eqIgnoreCase(unit, "mm")) return _.mm;
        if (eqIgnoreCase(unit, "in")) return _.inch;
        if (eqIgnoreCase(unit, "pt")) return _.pt;
        if (eqIgnoreCase(unit, "pc")) return _.pc;
        if (eqIgnoreCase(unit, "ex")) return _.ex;
        if (eqIgnoreCase(unit, "ch")) return _.ch;
        if (eqIgnoreCase(unit, "s")) return _.s;
        if (eqIgnoreCase(unit, "ms")) return _.ms;
        if (eqIgnoreCase(unit, "deg")) return _.deg;
        if (eqIgnoreCase(unit, "rad")) return _.rad;
        if (eqIgnoreCase(unit, "grad")) return _.grad;
        if (eqIgnoreCase(unit, "turn")) return _.turn;
        return _.default_precision;
    }

    pub fn isEnabled(): bool {
        return _.default_precision >= 0 || _.px >= 0 || _.em >= 0 || _.rem >= 0 || _.pct >= 0
            || _.vh >= 0 || _.vw >= 0 || _.vmin >= 0 || _.vmax >= 0 || _.cm >= 0
            || _.mm >= 0 || _.inch >= 0 || _.pt >= 0 || _.pc >= 0 || _.ex >= 0
            || _.ch >= 0 || _.s >= 0 || _.ms >= 0 || _.deg >= 0 || _.rad >= 0
            || _.grad >= 0 || _.turn >= 0;
    }
}

// ---------------------------------------------------------------------------
// Optimization Level options (mirrors lib/options/optimization-level.js)
// ---------------------------------------------------------------------------
pub enum SelectorsSortingMethod {
    Standard,
    Natural,
    None,
}

pub enum SpecialCommentsMode {
    All,
    FirstOnly,
    None,
}

pub struct Level1Options {
    pub enabled: bool = true,
    pub cleanup_charsets: bool = true,
    pub normalize_urls: bool = true,
    pub optimize_background: bool = true,
    pub optimize_border_radius: bool = true,
    pub optimize_filter: bool = true,
    pub optimize_font_weight: bool = true,
    pub optimize_outline: bool = true,
    pub remove_empty: bool = true,
    pub remove_negative_paddings: bool = true,
    pub remove_quotes: bool = true,
    pub remove_whitespace: bool = true,
    pub replace_multiple_zeros: bool = true,
    pub replace_time_units: bool = true,
    pub replace_zero_units: bool = true,
    pub rounding_precision: RoundingPrecision = RoundingPrecision{},
    pub selectors_sorting_method: SelectorsSortingMethod = SelectorsSortingMethod.Standard,
    pub special_comments: SpecialCommentsMode = SpecialCommentsMode.All,
    pub tidy_at_rules: bool = true,
    pub tidy_block_scopes: bool = true,
    pub tidy_selectors: bool = true,

    pub static fn defaultEnabled(): Level1Options {
        return Level1Options{ enabled: true };
    }

    pub static fn disabled(): Level1Options {
        return Level1Options{ enabled: false };
    }

    pub static fn all(v: bool): Level1Options {
        return Level1Options{
            enabled: v,
            cleanup_charsets: v,
            normalize_urls: v,
            optimize_background: v,
            optimize_border_radius: v,
            optimize_filter: v,
            optimize_font_weight: v,
            optimize_outline: v,
            remove_empty: v,
            remove_negative_paddings: v,
            remove_quotes: v,
            remove_whitespace: v,
            replace_multiple_zeros: v,
            replace_time_units: v,
            replace_zero_units: v,
            rounding_precision: RoundingPrecision.disabled(),
            selectors_sorting_method: if (v) SelectorsSortingMethod.Standard else SelectorsSortingMethod.None,
            special_comments: SpecialCommentsMode.All,
            tidy_at_rules: v,
            tidy_block_scopes: v,
            tidy_selectors: v,
        };
    }
}

pub struct Level2Options {
    pub enabled: bool = false,
    pub merge_adjacent_rules: bool = true,
    pub merge_into_shorthands: bool = true,
    pub merge_media: bool = true,
    pub merge_non_adjacent_rules: bool = true,
    pub merge_semantically: bool = false,
    pub override_properties: bool = true,
    pub remove_empty: bool = true,
    pub reduce_non_adjacent_rules: bool = true,
    pub remove_duplicate_font_rules: bool = true,
    pub remove_duplicate_media_blocks: bool = true,
    pub remove_duplicate_rules: bool = true,
    pub remove_unused_at_rules: bool = false,
    pub restructure_rules: bool = false,
    pub skip_properties: []const string = [],

    pub static fn defaultEnabled(): Level2Options {
        return Level2Options{ enabled: true };
    }

    pub static fn disabled(): Level2Options {
        return Level2Options{ enabled: false };
    }

    pub static fn all(v: bool): Level2Options {
        return Level2Options{
            enabled: v,
            merge_adjacent_rules: v,
            merge_into_shorthands: v,
            merge_media: v,
            merge_non_adjacent_rules: v,
            merge_semantically: v,
            override_properties: v,
            remove_empty: v,
            reduce_non_adjacent_rules: v,
            remove_duplicate_font_rules: v,
            remove_duplicate_media_blocks: v,
            remove_duplicate_rules: v,
            remove_unused_at_rules: v,
            restructure_rules: v,
            skip_properties: [],
        };
    }

    pub fn isSkipped(prop_name: string): bool {
        return inStringList(prop_name, _.skip_properties);
    }
}

pub struct OptimizationLevels {
    pub level1: Level1Options = Level1Options.defaultEnabled(),
    pub level2: Level2Options = Level2Options.disabled(),

    pub static fn preset0(): OptimizationLevels {
        return OptimizationLevels{
            level1: Level1Options.disabled(),
            level2: Level2Options.disabled(),
        };
    }

    pub static fn preset1(): OptimizationLevels {
        return OptimizationLevels{
            level1: Level1Options.defaultEnabled(),
            level2: Level2Options.disabled(),
        };
    }

    pub static fn preset2(): OptimizationLevels {
        return OptimizationLevels{
            level1: Level1Options.defaultEnabled(),
            level2: Level2Options.defaultEnabled(),
        };
    }
}

// ---------------------------------------------------------------------------
// Inline & Rebase options (mirrors lib/options/inline.js, rebase.js, rebase-to.js)
// ---------------------------------------------------------------------------
pub enum InlinePolicy {
    Local,
    Remote,
    All,
    None,
}

pub struct CleanCssOptions {
    pub compatibility: Compatibility = Compatibility{},
    pub format: FormatOptions = FormatOptions{},
    pub level: OptimizationLevels = OptimizationLevels.preset1(),
    pub inline_policy: InlinePolicy = InlinePolicy.Local,
    pub inline_timeout_ms: u64 = 5000,
    pub rebase: bool = false,
    pub rebase_to: string = "",
    pub explicit_rebase_to: bool = false,
    pub source_map: bool = false,
    pub source_map_inline_sources: bool = false,

    pub static fn defaults(): CleanCssOptions {
        return CleanCssOptions{};
    }

    pub static fn withLevel(lvl: u8): CleanCssOptions {
        let opts = CleanCssOptions{};
        if (lvl == 0) opts.level = OptimizationLevels.preset0()
        else if (lvl == 1) opts.level = OptimizationLevels.preset1()
        else opts.level = OptimizationLevels.preset2();
        return opts;
    }

    pub static fn withBeautify(): CleanCssOptions {
        let opts = CleanCssOptions{};
        opts.format = FormatOptions.beautify();
        return opts;
    }
}

// ---------------------------------------------------------------------------
// Stats, Output & Context
// ---------------------------------------------------------------------------
pub struct MinifyStats {
    pub original_size: usize = 0,
    pub minified_size: usize = 0,
    pub time_spent_ms: i64 = 0,
    pub efficiency: f64 = 0.0,
}

pub struct MinifyOutput {
    pub styles: string = "",
    pub source_map: string = "",
    pub stats: MinifyStats = MinifyStats{},
    pub errors: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub warnings: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub inlined_stylesheets: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.styles.len > 0) unsafe { allocator.free(_.styles); }
        if (_.source_map.len > 0) unsafe { allocator.free(_.source_map); }
        _.styles = "";
        _.source_map = "";
        let i: usize = 0;
        while (i < _.errors.items.len) {
            unsafe { allocator.free(_.errors.items[i]); }
            i += 1;
        }
        _.errors.deinit();
        let j: usize = 0;
        while (j < _.warnings.items.len) {
            unsafe { allocator.free(_.warnings.items[j]); }
            j += 1;
        }
        _.warnings.deinit();
        let k: usize = 0;
        while (k < _.inlined_stylesheets.items.len) {
            unsafe { allocator.free(_.inlined_stylesheets.items[k]); }
            k += 1;
        }
        _.inlined_stylesheets.deinit();
    }
}

pub struct CleanCssContext {
    pub options: CleanCssOptions = CleanCssOptions{},
    pub errors: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub warnings: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub inlined_stylesheets: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub source: string = "",
    pub original_size: usize = 0,
    pub special_comment_seen: bool = false,

    pub static fn init(options: CleanCssOptions): CleanCssContext {
        return CleanCssContext{
            options: options,
            errors: ManagedVec<string>.init(std.heap.page_allocator),
            warnings: ManagedVec<string>.init(std.heap.page_allocator),
            inlined_stylesheets: ManagedVec<string>.init(std.heap.page_allocator),
            source: "",
            original_size: 0,
            special_comment_seen: false,
        };
    }

    pub fn addWarning(*_, allocator: std.mem.Allocator, msg: string)! {
        let dup = unsafe { allocator.dupe(u8, msg) }?;
        if (_.warnings.buf.len == 0) _.warnings.alloc = allocator;
        _.warnings.push(dup)?;
    }

    pub fn addError(*_, allocator: std.mem.Allocator, msg: string)! {
        let dup = unsafe { allocator.dupe(u8, msg) }?;
        if (_.errors.buf.len == 0) _.errors.alloc = allocator;
        _.errors.push(dup)?;
    }

    pub fn addInlined(*_, allocator: std.mem.Allocator, path: string)! {
        let dup = unsafe { allocator.dupe(u8, path) }?;
        if (_.inlined_stylesheets.buf.len == 0) _.inlined_stylesheets.alloc = allocator;
        _.inlined_stylesheets.push(dup)?;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.errors.items.len) {
            unsafe { allocator.free(_.errors.items[i]); }
            i += 1;
        }
        _.errors.deinit();
        let j: usize = 0;
        while (j < _.warnings.items.len) {
            unsafe { allocator.free(_.warnings.items[j]); }
            j += 1;
        }
        _.warnings.deinit();
        let k: usize = 0;
        while (k < _.inlined_stylesheets.items.len) {
            unsafe { allocator.free(_.inlined_stylesheets.items[k]); }
            k += 1;
        }
        _.inlined_stylesheets.deinit();
    }
}
