// clean-css/src/property_ops.cp — Property wrapping, cloning, break-up, restore & canOverride
// Mirrors wrap-for-optimizing.js, restore-from-optimizing.js, clone.js, remove-unused.js,
// configuration/break-up.js, configuration/restore.js, and configuration/can-override.js
import { strEq, eqIgnoreCase, startsWith, endsWith, trim } from "cap:ascii";
import {
    TokenKind,
    SourceMeta,
    CssToken,
    HackKind,
    deinitTokenList,
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    extractVendorPrefix,
    stripVendorPrefix,
} from "./utils.cp";
import { Validator } from "./validator.cp";
import {
    PropertyDescriptor,
    BreakUpStrategy,
    RestoreStrategy,
    OverrideStrategy,
    lookupPropertyConfig,
    isUnderstandable,
} from "./configuration.cp";
const std = @import("std");

import { ManagedVec } from "cap:col";

// ---------------------------------------------------------------------------
// WrappedProperty — internal representation used by Level 1 & Level 2
// ---------------------------------------------------------------------------
pub struct WrappedProperty {
    pub name: string = "",
    pub owns_name: bool = false,
    pub values: std.ArrayList(string) = std.ArrayList(string).empty,
    pub components: std.ArrayList(WrappedProperty) = std.ArrayList(WrappedProperty).empty,
    pub important: bool = false,
    pub dirty: bool = false,
    pub shorthand: bool = false,
    pub unused: bool = false,
    pub multiplex: bool = false,
    pub hack: HackKind = HackKind.None,
    pub token_index: usize = 0,
    pub meta: SourceMeta = SourceMeta{},

    pub static fn init(allocator: std.mem.Allocator, name: string, meta: SourceMeta): WrappedProperty! {
        let dup = unsafe { allocator.dupe(u8, name) }?;
        return WrappedProperty{
            name: dup,
            owns_name: true,
            values: std.ArrayList(string).empty,
            components: std.ArrayList(WrappedProperty).empty,
            meta: meta,
        };
    }

    pub fn addValue(*_, allocator: std.mem.Allocator, val: string)! {
        let dup = unsafe { allocator.dupe(u8, val) }?;
        _.values.append(allocator, dup)?;
    }

    pub fn setSingleValue(*_, allocator: std.mem.Allocator, val: string)! {
        let i: usize = 0;
        while (i < _.values.items.len) {
            unsafe { allocator.free(_.values.items[i]); }
            i += 1;
        }
        _.values.clearRetainingCapacity();
        let dup = unsafe { allocator.dupe(u8, val) }?;
        _.values.append(allocator, dup)?;
        _.dirty = true;
    }

    pub fn hasVariable(): bool {
        let i: usize = 0;
        while (i < _.values.items.len) {
            if (startsWithIgnoreCase(_.values.items[i], "var(--")) return true;
            i += 1;
        }
        return false;
    }

    pub fn isCustomProperty(): bool {
        return startsWith(_.name, "--");
    }

    pub fn clone(allocator: std.mem.Allocator): WrappedProperty! {
        let copy = WrappedProperty.init(allocator, _.name, _.meta)?;
        errdefer copy.deinit(allocator);
        copy.important = _.important;
        copy.dirty = _.dirty;
        copy.shorthand = _.shorthand;
        copy.unused = _.unused;
        copy.multiplex = _.multiplex;
        copy.hack = _.hack;
        copy.token_index = _.token_index;

        let i: usize = 0;
        while (i < _.values.items.len) {
            copy.addValue(allocator, _.values.items[i])?;
            i += 1;
        }
        let j: usize = 0;
        while (j < _.components.items.len) {
            let cc = _.components.items[j].clone(allocator)?;
            copy.components.append(allocator, cc)?;
            j += 1;
        }
        return copy;
    }

    pub fn cloneShallow(allocator: std.mem.Allocator): WrappedProperty! {
        let copy = WrappedProperty.init(allocator, _.name, _.meta)?;
        copy.important = _.important;
        copy.dirty = _.dirty;
        copy.shorthand = _.shorthand;
        copy.unused = _.unused;
        copy.multiplex = _.multiplex;
        copy.hack = _.hack;
        copy.token_index = _.token_index;
        return copy;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owns_name && _.name.len > 0) {
            unsafe { allocator.free(_.name); }
        }
        _.name = "";
        _.owns_name = false;
        let i: usize = 0;
        while (i < _.values.items.len) {
            unsafe { allocator.free(_.values.items[i]); }
            i += 1;
        }
        _.values.deinit(allocator);
        let j: usize = 0;
        while (j < _.components.items.len) {
            _.components.items[j].deinit(allocator);
            j += 1;
        }
        _.components.deinit(allocator);
    }
}

pub fn deinitWrappedList(allocator: std.mem.Allocator, list: *std.ArrayList(WrappedProperty)) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(allocator);
        i += 1;
    }
    list.deinit(allocator);
}

// ---------------------------------------------------------------------------
// Wrap CssToken declaration list -> WrappedProperty list
// Mirrors lib/optimizer/wrap-for-optimizing.js
// ---------------------------------------------------------------------------
pub fn wrapForOptimizing(
    allocator: std.mem.Allocator,
    tokens: []const CssToken,
    include_hacks: bool,
): std.ArrayList(WrappedProperty)! {
    let out = std.ArrayList(WrappedProperty).empty;
    errdefer deinitWrappedList(allocator, *out);

    let i: usize = 0;
    while (i < tokens.len) {
        let tok = tokens[i];
        if (tok.kind == TokenKind.Property && tok.body.items.len > 0) {
            let wp = wrapSingle(allocator, tok, i, include_hacks)?;
            out.append(allocator, wp)?;
        }
        i += 1;
    }
    return out;
}

pub fn wrapSingle(
    allocator: std.mem.Allocator,
    tok: CssToken,
    token_index: usize,
    include_hacks: bool,
): WrappedProperty! {
    let raw_name = tok.body.items[0].value;
    let hack = HackKind.None;
    let clean_name = raw_name;

    if (include_hacks && raw_name.len > 1) {
        if (raw_name[0] == '*') {
            hack = HackKind.Asterisk;
            clean_name = raw_name[1..];
        } else if (raw_name[0] == '_') {
            hack = HackKind.Underscore;
            clean_name = raw_name[1..];
        }
    }

    let wp = WrappedProperty.init(allocator, clean_name, tok.meta)?;
    errdefer wp.deinit(allocator);
    wp.token_index = token_index;
    wp.hack = hack;
    wp.important = tok.is_important;

    let j: usize = 1;
    while (j < tok.body.items.len) {
        let v = tok.body.items[j].value;
        if (eqIgnoreCase(v, "!important")) {
            wp.important = true;
            j += 1;
            continue;
        }
        if (strEq(v, ",")) {
            wp.multiplex = true;
        }
        if (include_hacks && wp.hack == HackKind.None) {
            if (endsWith(v, "\\9") || endsWith(v, "\\0")) {
                wp.hack = HackKind.Backslash;
            } else if (endsWithIgnoreCase(v, "!ie")) {
                wp.hack = HackKind.Bang;
            }
        }
        wp.addValue(allocator, v)?;
        j += 1;
    }

    if (desc := lookupPropertyConfig(wp.name)) {
        wp.shorthand = desc.shorthand;
    }
    return wp;
}

// ---------------------------------------------------------------------------
// Restore WrappedProperty list back into CssToken list
// Mirrors lib/optimizer/restore-from-optimizing.js & remove-unused.js
// ---------------------------------------------------------------------------
pub fn restoreFromOptimizing(
    allocator: std.mem.Allocator,
    wrapped: []const WrappedProperty,
    out_tokens: *std.ArrayList(CssToken),
)! {
    // Clear existing property tokens and rebuild from active wrapped properties
    let i: usize = 0;
    while (i < out_tokens.items.len) {
        out_tokens.items[i].deinit(allocator);
        i += 1;
    }
    out_tokens.clearRetainingCapacity();

    let k: usize = 0;
    while (k < wrapped.len) {
        let wp = wrapped[k];
        if (wp.unused) {
            k += 1;
            continue;
        }
        if (wp.values.items.len == 0 && !wp.isCustomProperty()) {
            k += 1;
            continue;
        }

        let ptok = CssToken.initContainer(TokenKind.Property, wp.meta);
        errdefer ptok.deinit(allocator);
        ptok.is_important = wp.important;

        // Re-apply prefix hack if present
        let full_name: string = if (wp.hack == HackKind.Asterisk)
            (std.fmt.allocPrint(allocator, "*{s}", .{wp.name})?)
        else if (wp.hack == HackKind.Underscore)
            (std.fmt.allocPrint(allocator, "_{s}", .{wp.name})?)
        else
            (unsafe { allocator.dupe(u8, wp.name) }?);
        defer { unsafe { allocator.free(full_name); } }

        let name_tok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyName, full_name, wp.meta)?;
        ptok.body.append(allocator, name_tok)?;

        let v: usize = 0;
        while (v < wp.values.items.len) {
            let vtok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, wp.values.items[v], wp.meta)?;
            ptok.body.append(allocator, vtok)?;
            v += 1;
        }

        if (wp.important) {
            let itok = CssToken.initOwnedLeaf(allocator, TokenKind.PropertyValue, "!important", wp.meta)?;
            ptok.body.append(allocator, itok)?;
        }

        out_tokens.append(allocator, ptok)?;
        k += 1;
    }
}

// ---------------------------------------------------------------------------
// Can-Override predicate (mirrors lib/optimizer/configuration/can-override.js)
// ---------------------------------------------------------------------------
pub fn canOverrideValue(
    validator: Validator,
    strategy: OverrideStrategy,
    val1: string,
    val2: string,
): bool {
    if (eqIgnoreCase(val1, val2)) return true;
    if (validator.isGlobal(val2)) return true;
    if (validator.isVariable(val1) || validator.isVariable(val2)) return false;

    switch (strategy) {
        .Always => { return true; }
        .Unused => { return false; }
        .SameValue => {
            return eqIgnoreCase(val1, val2) || (!validator.isPrefixed(val1) && !validator.isPrefixed(val2));
        }
        .SameFunctionOrValue => {
            if (validator.isFunction(val1) && validator.isFunction(val2)) {
                return validator.areSameFunction(val1, val2);
            }
            return !validator.isFunction(val1) && !validator.isFunction(val2);
        }
        .Color => {
            if (!validator.compatibility.colors.opacity) {
                if (startsWithIgnoreCase(val2, "rgba(") || startsWithIgnoreCase(val2, "hsla(")) {
                    return false;
                }
            }
            return validator.isColor(val2);
        }
        .Image => {
            if (eqIgnoreCase(val2, "none")) return true;
            if (validator.isPrefixed(val1) != validator.isPrefixed(val2)) return false;
            return validator.isImage(val2);
        }
        .Unit => {
            if (validator.isDynamicUnit(val2)) return false;
            return validator.isUnit(val2) || eqIgnoreCase(val2, "auto") || eqIgnoreCase(val2, "none");
        }
        .UnitOrKeyword => {
            return validator.isUnit(val2) || validator.isFontSize(val2) || eqIgnoreCase(val2, "auto");
        }
        .Time => {
            return validator.isTime(val2);
        }
        .Style => {
            return validator.isStyle(val2);
        }
        .ZIndex => {
            return validator.isZIndex(val2);
        }
        .TextShadow => {
            return eqIgnoreCase(val2, "none") || !validator.isVariable(val2);
        }
        .Property => {
            return isUnderstandable(validator, val1, val2, 0, true);
        }
        .AnimationDirection => { return validator.isAnimationDirection(val2); }
        .AnimationFillMode => { return validator.isAnimationFillMode(val2); }
        .AnimationIterationCount => { return validator.isAnimationIterationCount(val2); }
        .AnimationName => { return validator.isAnimationName(val2); }
        .AnimationPlayState => { return validator.isAnimationPlayState(val2); }
        .TimingFunction => { return validator.isTimingFunction(val2); }
        .BackgroundAttachment => { return validator.isBackgroundAttachment(val2); }
        .BackgroundClip => { return validator.isBackgroundClip(val2); }
        .BackgroundOrigin => { return validator.isBackgroundOrigin(val2); }
        .BackgroundPosition => { return validator.isBackgroundPosition(val2); }
        .BackgroundRepeat => { return validator.isBackgroundRepeat(val2); }
        .BackgroundSize => { return validator.isBackgroundSize(val2); }
        .FontStretch => { return validator.isFontStretch(val2); }
        .FontStyle => { return validator.isFontStyle(val2); }
        .FontVariant => { return validator.isFontVariant(val2); }
        .FontWeight => { return validator.isFontWeight(val2); }
        .LineHeight => { return validator.isLineHeight(val2); }
        .ListStylePosition => { return validator.isListStylePosition(val2); }
        .ListStyleType => { return validator.isListStyleType(val2); }
        .OutlineColor => { return validator.isOutlineColor(val2); }
    }
}

// ---------------------------------------------------------------------------
// Break-Up Shorthands into Component Longhands (mirrors configuration/break-up.js)
// ---------------------------------------------------------------------------
pub fn breakUpShorthand(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    validator: Validator,
): bool! {
    if (prop.multiplex || prop.hasVariable()) return false;
    let desc = lookupPropertyConfig(prop.name) ?? return false;
    if (!desc.shorthand || desc.components.len == 0) return false;

    // Clear any existing components
    let c: usize = 0;
    while (c < prop.components.items.len) {
        prop.components.items[c].deinit(allocator);
        c += 1;
    }
    prop.components.clearRetainingCapacity();

    // Handle single global value (inherit / initial / unset)
    if (prop.values.items.len == 1 && validator.isGlobal(prop.values.items[0])) {
        let gv = prop.values.items[0];
        let i: usize = 0;
        while (i < desc.components.len) {
            let comp = WrappedProperty.init(allocator, desc.components[i], prop.meta)?;
            errdefer comp.deinit(allocator);
            comp.important = prop.important;
            comp.addValue(allocator, gv)?;
            prop.components.append(allocator, comp)?;
            i += 1;
        }
        return true;
    }

    switch (desc.break_up) {
        .FourValues => {
            return breakUpFourValues(allocator, prop, desc);
        }
        .TwoValues => {
            return breakUpTwoValues(allocator, prop, desc);
        }
        .Border => {
            return breakUpBorder(allocator, prop, desc, validator);
        }
        .BorderRadius => {
            return breakUpBorderRadius(allocator, prop, desc);
        }
        .Background => {
            return breakUpBackground(allocator, prop, desc, validator);
        }
        .Outline => {
            return breakUpOutline(allocator, prop, desc, validator);
        }
        .ListStyle => {
            return breakUpListStyle(allocator, prop, desc, validator);
        }
        .Font => {
            return breakUpFont(allocator, prop, desc, validator);
        }
        .Animation => {
            return breakUpAnimation(allocator, prop, desc, validator);
        }
        .Transition => {
            return breakUpTransition(allocator, prop, desc, validator);
        }
        else => { return false; }
    }
}

fn breakUpFourValues(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
): bool! {
    let n = prop.values.items.len;
    if (n < 1 || n > 4 || desc.components.len != 4) return false;

    let v0 = prop.values.items[0];
    let v1 = if (n >= 2) prop.values.items[1] else v0;
    let v2 = if (n >= 3) prop.values.items[2] else v0;
    let v3 = if (n == 4) prop.values.items[3] else v1;
    let vals: [4]string = [v0, v1, v2, v3];

    let i: usize = 0;
    while (i < 4) {
        let comp = WrappedProperty.init(allocator, desc.components[i], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, vals[i])?;
        prop.components.append(allocator, comp)?;
        i += 1;
    }
    return true;
}

fn breakUpTwoValues(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
): bool! {
    let n = prop.values.items.len;
    if (n < 1 || n > 2 || desc.components.len != 2) return false;

    let v0 = prop.values.items[0];
    let v1 = if (n == 2) prop.values.items[1] else v0;
    let vals: [2]string = [v0, v1];

    let i: usize = 0;
    while (i < 2) {
        let comp = WrappedProperty.init(allocator, desc.components[i], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, vals[i])?;
        prop.components.append(allocator, comp)?;
        i += 1;
    }
    return true;
}

fn breakUpBorder(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
    validator: Validator,
): bool! {
    if (desc.components.len != 3) return false;

    let width_val: string = "medium";
    let style_val: string = "none";
    let color_val: string = "none";
    let width_set = false;
    let style_set = false;
    let color_set = false;

    let i: usize = 0;
    while (i < prop.values.items.len) {
        let v = prop.values.items[i];
        if (!width_set && validator.isBorderWidth(v)) {
            width_val = v;
            width_set = true;
        } else if (!style_set && validator.isStyle(v)) {
            style_val = v;
            style_set = true;
        } else if (!color_set && validator.isColor(v)) {
            color_val = v;
            color_set = true;
        } else {
            return false;
        }
        i += 1;
    }

    let vals: [3]string = [width_val, style_val, color_val];
    let k: usize = 0;
    while (k < 3) {
        let comp = WrappedProperty.init(allocator, desc.components[k], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, vals[k])?;
        prop.components.append(allocator, comp)?;
        k += 1;
    }
    return true;
}

fn breakUpBorderRadius(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
): bool! {
    // Check if there's a '/' separator for elliptical radii
    let slash_idx: usize? = null;
    let i: usize = 0;
    while (i < prop.values.items.len) {
        if (strEq(prop.values.items[i], "/")) {
            slash_idx = i;
            break;
        }
        i += 1;
    }

    if (slash_idx == null) {
        return breakUpFourValues(allocator, prop, desc);
    }

    let s = slash_idx.?;
    let h_slice = prop.values.items[0..s];
    let v_slice = prop.values.items[(s + 1)..];
    if (h_slice.len < 1 || h_slice.len > 4 || v_slice.len < 1 || v_slice.len > 4) {
        return false;
    }

    let h: [4]string = [
        h_slice[0],
        if (h_slice.len >= 2) h_slice[1] else h_slice[0],
        if (h_slice.len >= 3) h_slice[2] else h_slice[0],
        if (h_slice.len == 4) h_slice[3] else (if (h_slice.len >= 2) h_slice[1] else h_slice[0]),
    ];
    let v: [4]string = [
        v_slice[0],
        if (v_slice.len >= 2) v_slice[1] else v_slice[0],
        if (v_slice.len >= 3) v_slice[2] else v_slice[0],
        if (v_slice.len == 4) v_slice[3] else (if (v_slice.len >= 2) v_slice[1] else v_slice[0]),
    ];

    let k: usize = 0;
    while (k < 4) {
        let comp = WrappedProperty.init(allocator, desc.components[k], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, h[k])?;
        if (!strEq(h[k], v[k])) {
            comp.addValue(allocator, v[k])?;
        }
        prop.components.append(allocator, comp)?;
        k += 1;
    }
    return true;
}

fn breakUpOutline(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
    validator: Validator,
): bool! {
    if (desc.components.len != 3) return false;
    let color_val: string = "invert";
    let style_val: string = "none";
    let width_val: string = "medium";
    let color_set = false;
    let style_set = false;
    let width_set = false;

    let i: usize = 0;
    while (i < prop.values.items.len) {
        let v = prop.values.items[i];
        if (!width_set && validator.isBorderWidth(v)) {
            width_val = v;
            width_set = true;
        } else if (!style_set && validator.isStyle(v)) {
            style_val = v;
            style_set = true;
        } else if (!color_set && validator.isOutlineColor(v)) {
            color_val = v;
            color_set = true;
        } else {
            return false;
        }
        i += 1;
    }

    let vals: [3]string = [color_val, style_val, width_val];
    let k: usize = 0;
    while (k < 3) {
        let comp = WrappedProperty.init(allocator, desc.components[k], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, vals[k])?;
        prop.components.append(allocator, comp)?;
        k += 1;
    }
    return true;
}

fn breakUpListStyle(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
    validator: Validator,
): bool! {
    if (desc.components.len != 3) return false;
    let type_val: string = "disc";
    let pos_val: string = "outside";
    let img_val: string = "none";
    let type_set = false;
    let pos_set = false;
    let img_set = false;

    let i: usize = 0;
    while (i < prop.values.items.len) {
        let v = prop.values.items[i];
        if (!pos_set && validator.isListStylePosition(v)) {
            pos_val = v;
            pos_set = true;
        } else if (!type_set && validator.isListStyleType(v)) {
            type_val = v;
            type_set = true;
        } else if (!img_set && validator.isImage(v)) {
            img_val = v;
            img_set = true;
        } else {
            return false;
        }
        i += 1;
    }

    let vals: [3]string = [type_val, pos_val, img_val];
    let k: usize = 0;
    while (k < 3) {
        let comp = WrappedProperty.init(allocator, desc.components[k], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, vals[k])?;
        prop.components.append(allocator, comp)?;
        k += 1;
    }
    return true;
}

fn breakUpBackground(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
    validator: Validator,
): bool! {
    if (desc.components.len != 8) return false;

    let image = WrappedProperty.init(allocator, "background-image", prop.meta)?;
    errdefer image.deinit(allocator);
    let position = WrappedProperty.init(allocator, "background-position", prop.meta)?;
    errdefer position.deinit(allocator);
    let size = WrappedProperty.init(allocator, "background-size", prop.meta)?;
    errdefer size.deinit(allocator);
    let repeat = WrappedProperty.init(allocator, "background-repeat", prop.meta)?;
    errdefer repeat.deinit(allocator);
    let attachment = WrappedProperty.init(allocator, "background-attachment", prop.meta)?;
    errdefer attachment.deinit(allocator);
    let origin = WrappedProperty.init(allocator, "background-origin", prop.meta)?;
    errdefer origin.deinit(allocator);
    let clip = WrappedProperty.init(allocator, "background-clip", prop.meta)?;
    errdefer clip.deinit(allocator);
    let color = WrappedProperty.init(allocator, "background-color", prop.meta)?;
    errdefer color.deinit(allocator);

    let after_slash = false;
    let origin_set = false;
    let i: usize = 0;
    while (i < prop.values.items.len) {
        let v = prop.values.items[i];
        if (strEq(v, "/")) {
            after_slash = true;
            i += 1;
            continue;
        }
        if (after_slash) {
            if (validator.isBackgroundSize(v)) {
                size.addValue(allocator, v)?;
                i += 1;
                continue;
            }
            after_slash = false;
        }
        if (validator.isImage(v) && image.values.items.len == 0) {
            image.addValue(allocator, v)?;
        } else if (validator.isBackgroundRepeat(v)) {
            repeat.addValue(allocator, v)?;
        } else if (validator.isBackgroundAttachment(v) && attachment.values.items.len == 0) {
            attachment.addValue(allocator, v)?;
        } else if (validator.isBackgroundOrigin(v) && !origin_set) {
            origin.addValue(allocator, v)?;
            origin_set = true;
        } else if (validator.isBackgroundClip(v)) {
            clip.addValue(allocator, v)?;
        } else if (validator.isBackgroundPosition(v)) {
            position.addValue(allocator, v)?;
        } else if (validator.isColor(v) && color.values.items.len == 0) {
            color.addValue(allocator, v)?;
        } else {
            return false;
        }
        i += 1;
    }

    if (image.values.items.len == 0) image.addValue(allocator, "none")?;
    if (position.values.items.len == 0) {
        position.addValue(allocator, "0")?;
        position.addValue(allocator, "0")?;
    }
    if (size.values.items.len == 0) size.addValue(allocator, "auto")?;
    if (repeat.values.items.len == 0) repeat.addValue(allocator, "repeat")?;
    if (attachment.values.items.len == 0) attachment.addValue(allocator, "scroll")?;
    if (origin.values.items.len == 0) origin.addValue(allocator, "padding-box")?;
    if (clip.values.items.len == 0) clip.addValue(allocator, "border-box")?;
    if (color.values.items.len == 0) color.addValue(allocator, "transparent")?;

    image.important = prop.important;
    position.important = prop.important;
    size.important = prop.important;
    repeat.important = prop.important;
    attachment.important = prop.important;
    origin.important = prop.important;
    clip.important = prop.important;
    color.important = prop.important;

    prop.components.append(allocator, image)?;
    prop.components.append(allocator, position)?;
    prop.components.append(allocator, size)?;
    prop.components.append(allocator, repeat)?;
    prop.components.append(allocator, attachment)?;
    prop.components.append(allocator, origin)?;
    prop.components.append(allocator, clip)?;
    prop.components.append(allocator, color)?;
    return true;
}

fn breakUpFont(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
    validator: Validator,
): bool! {
    if (desc.components.len != 7 || prop.values.items.len < 2) return false;

    let style_val: string = "normal";
    let variant_val: string = "normal";
    let weight_val: string = "normal";
    let stretch_val: string = "normal";
    let size_val: string = "";
    let lh_val: string = "normal";

    let i: usize = 0;
    while (i < prop.values.items.len) {
        let v = prop.values.items[i];
        if (validator.isFontStyle(v) && strEq(style_val, "normal")) {
            style_val = v;
        } else if (validator.isFontVariant(v) && strEq(variant_val, "normal")) {
            variant_val = v;
        } else if (validator.isFontWeight(v) && strEq(weight_val, "normal")) {
            weight_val = v;
        } else if (validator.isFontStretch(v) && strEq(stretch_val, "normal")) {
            stretch_val = v;
        } else if (validator.isFontSize(v)) {
            size_val = v;
            i += 1;
            if (i < prop.values.items.len && strEq(prop.values.items[i], "/")) {
                i += 1;
                if (i < prop.values.items.len) {
                    lh_val = prop.values.items[i];
                    i += 1;
                }
            }
            break;
        } else {
            return false;
        }
        i += 1;
    }

    if (size_val.len == 0 || i >= prop.values.items.len) return false;

    let fixed_vals: [6]string = [style_val, variant_val, weight_val, stretch_val, size_val, lh_val];
    let k: usize = 0;
    while (k < 6) {
        let comp = WrappedProperty.init(allocator, desc.components[k], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, fixed_vals[k])?;
        prop.components.append(allocator, comp)?;
        k += 1;
    }

    let family = WrappedProperty.init(allocator, "font-family", prop.meta)?;
    errdefer family.deinit(allocator);
    family.important = prop.important;
    while (i < prop.values.items.len) {
        family.addValue(allocator, prop.values.items[i])?;
        i += 1;
    }
    prop.components.append(allocator, family)?;
    return true;
}

fn breakUpAnimation(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
    validator: Validator,
): bool! {
    if (desc.components.len != 8) return false;
    let name_val: string = "none";
    let dur_val: string = "0s";
    let timing_val: string = "ease";
    let delay_val: string = "0s";
    let iter_val: string = "1";
    let dir_val: string = "normal";
    let fill_val: string = "none";
    let play_val: string = "running";
    let dur_set = false;
    let delay_set = false;

    let i: usize = 0;
    while (i < prop.values.items.len) {
        let v = prop.values.items[i];
        if (validator.isTime(v)) {
            if (!dur_set) {
                dur_val = v;
                dur_set = true;
            } else if (!delay_set) {
                delay_val = v;
                delay_set = true;
            } else {
                return false;
            }
        } else if (validator.isTimingFunction(v)) {
            timing_val = v;
        } else if (validator.isAnimationDirection(v)) {
            dir_val = v;
        } else if (validator.isAnimationFillMode(v)) {
            fill_val = v;
        } else if (validator.isAnimationPlayState(v)) {
            play_val = v;
        } else if (validator.isAnimationIterationCount(v)) {
            iter_val = v;
        } else if (validator.isAnimationName(v)) {
            name_val = v;
        } else {
            return false;
        }
        i += 1;
    }

    let vals: [8]string = [name_val, dur_val, timing_val, delay_val, iter_val, dir_val, fill_val, play_val];
    let k: usize = 0;
    while (k < 8) {
        let comp = WrappedProperty.init(allocator, desc.components[k], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, vals[k])?;
        prop.components.append(allocator, comp)?;
        k += 1;
    }
    return true;
}

fn breakUpTransition(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    desc: PropertyDescriptor,
    validator: Validator,
): bool! {
    if (desc.components.len != 4) return false;
    let prop_val: string = "all";
    let dur_val: string = "0s";
    let timing_val: string = "ease";
    let delay_val: string = "0s";
    let dur_set = false;
    let delay_set = false;

    let i: usize = 0;
    while (i < prop.values.items.len) {
        let v = prop.values.items[i];
        if (validator.isTime(v)) {
            if (!dur_set) {
                dur_val = v;
                dur_set = true;
            } else if (!delay_set) {
                delay_val = v;
                delay_set = true;
            } else {
                return false;
            }
        } else if (validator.isTimingFunction(v)) {
            timing_val = v;
        } else if (validator.isTransitionProperty(v)) {
            prop_val = v;
        } else {
            return false;
        }
        i += 1;
    }

    let vals: [4]string = [prop_val, dur_val, timing_val, delay_val];
    let k: usize = 0;
    while (k < 4) {
        let comp = WrappedProperty.init(allocator, desc.components[k], prop.meta)?;
        errdefer comp.deinit(allocator);
        comp.important = prop.important;
        comp.addValue(allocator, vals[k])?;
        prop.components.append(allocator, comp)?;
        k += 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Restore Shorthand Values from Components (mirrors configuration/restore.js)
// ---------------------------------------------------------------------------
pub fn restoreShorthandValues(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
): bool! {
    if (prop.components.items.len == 0) return false;
    let desc = lookupPropertyConfig(prop.name) ?? return false;

    let new_vals = ManagedVec<string>.init(allocator);
    errdefer {
        let idx: usize = 0;
        while (idx < new_vals.items.len) {
            unsafe { allocator.free(new_vals.items[idx]); }
            idx += 1;
        }
        new_vals.deinit();
    }

    switch (desc.restore) {
        .FourValues => {
            restoreFourValues(allocator, prop.components.items, *new_vals)?;
        }
        .TwoValues => {
            restoreTwoValues(allocator, prop.components.items, *new_vals)?;
        }
        .BorderRadius => {
            restoreFourValues(allocator, prop.components.items, *new_vals)?;
        }
        .WithoutDefaults => {
            restoreWithoutDefaults(allocator, prop.components.items, desc, *new_vals)?;
        }
        .Background => {
            restoreBackground(allocator, prop.components.items, *new_vals)?;
        }
        .Font => {
            restoreFont(allocator, prop.components.items, *new_vals)?;
        }
        .Animation => {
            restoreWithoutDefaults(allocator, prop.components.items, desc, *new_vals)?;
        }
        else => { return false; }
    }

    if (new_vals.items.len == 0) return false;

    // Replace prop.values with new_vals
    let i: usize = 0;
    while (i < prop.values.items.len) {
        unsafe { allocator.free(prop.values.items[i]); }
        i += 1;
    }
    prop.values.deinit(allocator);
    prop.values = new_vals;
    prop.dirty = true;
    return true;
}

pub fn restoreFourValues(
    allocator: std.mem.Allocator,
    comps: []const WrappedProperty,
    out: *std.ArrayList(string),
)! {
    if (comps.len != 4) return;
    let v0 = if (comps[0].values.items.len > 0) comps[0].values.items[0] else "0";
    let v1 = if (comps[1].values.items.len > 0) comps[1].values.items[0] else "0";
    let v2 = if (comps[2].values.items.len > 0) comps[2].values.items[0] else "0";
    let v3 = if (comps[3].values.items.len > 0) comps[3].values.items[0] else "0";

    if (strEq(v0, v1) && strEq(v1, v2) && strEq(v2, v3)) {
        out.append(allocator, unsafe { allocator.dupe(u8, v0) }?)?;
    } else if (strEq(v0, v2) && strEq(v1, v3)) {
        out.append(allocator, unsafe { allocator.dupe(u8, v0) }?)?;
        out.append(allocator, unsafe { allocator.dupe(u8, v1) }?)?;
    } else if (strEq(v1, v3)) {
        out.append(allocator, unsafe { allocator.dupe(u8, v0) }?)?;
        out.append(allocator, unsafe { allocator.dupe(u8, v1) }?)?;
        out.append(allocator, unsafe { allocator.dupe(u8, v2) }?)?;
    } else {
        out.append(allocator, unsafe { allocator.dupe(u8, v0) }?)?;
        out.append(allocator, unsafe { allocator.dupe(u8, v1) }?)?;
        out.append(allocator, unsafe { allocator.dupe(u8, v2) }?)?;
        out.append(allocator, unsafe { allocator.dupe(u8, v3) }?)?;
    }
}

pub fn restoreTwoValues(
    allocator: std.mem.Allocator,
    comps: []const WrappedProperty,
    out: *std.ArrayList(string),
)! {
    if (comps.len != 2) return;
    let v0 = if (comps[0].values.items.len > 0) comps[0].values.items[0] else "0";
    let v1 = if (comps[1].values.items.len > 0) comps[1].values.items[0] else "0";

    out.append(allocator, unsafe { allocator.dupe(u8, v0) }?)?;
    if (!strEq(v0, v1)) {
        out.append(allocator, unsafe { allocator.dupe(u8, v1) }?)?;
    }
}

fn restoreWithoutDefaults(
    allocator: std.mem.Allocator,
    comps: []const WrappedProperty,
    desc: PropertyDescriptor,
    out: *std.ArrayList(string),
)! {
    let i: usize = 0;
    while (i < comps.len) {
        let comp = comps[i];
        let cdesc = lookupPropertyConfig(comp.name);
        let def_val: string = if (cd := cdesc) cd.default_value else "";
        let is_default = comp.values.items.len == 1 && strEq(comp.values.items[0], def_val);
        if (!is_default) {
            let j: usize = 0;
            while (j < comp.values.items.len) {
                out.append(allocator, unsafe { allocator.dupe(u8, comp.values.items[j]) }?)?;
                j += 1;
            }
        }
        i += 1;
    }

    if (out.items.len == 0) {
        let fallback = if (desc.shortest_value.len > 0) desc.shortest_value else desc.default_value;
        if (fallback.len > 0) {
            out.append(allocator, unsafe { allocator.dupe(u8, fallback) }?)?;
        }
    }
}

fn restoreBackground(
    allocator: std.mem.Allocator,
    comps: []const WrappedProperty,
    out: *std.ArrayList(string),
)! {
    if (comps.len != 8) return;
    // Order: color, image, position (/ size), repeat, attachment, origin, clip
    let image = comps[0];
    let position = comps[1];
    let size = comps[2];
    let repeat = comps[3];
    let attachment = comps[4];
    let origin = comps[5];
    let clip = comps[6];
    let color = comps[7];

    // Color
    if (color.values.items.len > 0 && !eqIgnoreCase(color.values.items[0], "transparent")) {
        out.append(allocator, unsafe { allocator.dupe(u8, color.values.items[0]) }?)?;
    }
    // Image
    if (image.values.items.len > 0 && !eqIgnoreCase(image.values.items[0], "none")) {
        out.append(allocator, unsafe { allocator.dupe(u8, image.values.items[0]) }?)?;
    }
    // Position & Size
    let has_size = size.values.items.len > 0 && !eqIgnoreCase(size.values.items[0], "auto");
    let pos_is_default = (position.values.items.len == 2 && strEq(position.values.items[0], "0") && strEq(position.values.items[1], "0"))
        || (position.values.items.len == 1 && strEq(position.values.items[0], "0"));

    if (!pos_is_default || has_size) {
        let p: usize = 0;
        while (p < position.values.items.len) {
            out.append(allocator, unsafe { allocator.dupe(u8, position.values.items[p]) }?)?;
            p += 1;
        }
        if (has_size) {
            out.append(allocator, unsafe { allocator.dupe(u8, "/") }?)?;
            let s: usize = 0;
            while (s < size.values.items.len) {
                out.append(allocator, unsafe { allocator.dupe(u8, size.values.items[s]) }?)?;
                s += 1;
            }
        }
    }
    // Repeat
    if (repeat.values.items.len > 0 && !(repeat.values.items.len == 1 && eqIgnoreCase(repeat.values.items[0], "repeat"))) {
        let r: usize = 0;
        while (r < repeat.values.items.len) {
            out.append(allocator, unsafe { allocator.dupe(u8, repeat.values.items[r]) }?)?;
            r += 1;
        }
    }
    // Attachment
    if (attachment.values.items.len > 0 && !eqIgnoreCase(attachment.values.items[0], "scroll")) {
        out.append(allocator, unsafe { allocator.dupe(u8, attachment.values.items[0]) }?)?;
    }
    // Origin & Clip
    let orig_def = origin.values.items.len == 1 && eqIgnoreCase(origin.values.items[0], "padding-box");
    let clip_def = clip.values.items.len == 1 && eqIgnoreCase(clip.values.items[0], "border-box");
    if (!orig_def || !clip_def) {
        if (origin.values.items.len > 0) {
            out.append(allocator, unsafe { allocator.dupe(u8, origin.values.items[0]) }?)?;
        }
        if (clip.values.items.len > 0 && (origin.values.items.len == 0 || !eqIgnoreCase(clip.values.items[0], origin.values.items[0]))) {
            out.append(allocator, unsafe { allocator.dupe(u8, clip.values.items[0]) }?)?;
        }
    }

    if (out.items.len == 0) {
        out.append(allocator, unsafe { allocator.dupe(u8, "0 0") }?)?;
    }
}

fn restoreFont(
    allocator: std.mem.Allocator,
    comps: []const WrappedProperty,
    out: *std.ArrayList(string),
)! {
    if (comps.len != 7) return;
    // style, variant, weight, stretch
    let i: usize = 0;
    while (i < 4) {
        if (comps[i].values.items.len > 0 && !eqIgnoreCase(comps[i].values.items[0], "normal")) {
            out.append(allocator, unsafe { allocator.dupe(u8, comps[i].values.items[0]) }?)?;
        }
        i += 1;
    }
    // size (/ line-height)
    if (comps[4].values.items.len > 0) {
        out.append(allocator, unsafe { allocator.dupe(u8, comps[4].values.items[0]) }?)?;
    }
    if (comps[5].values.items.len > 0 && !eqIgnoreCase(comps[5].values.items[0], "normal")) {
        out.append(allocator, unsafe { allocator.dupe(u8, "/") }?)?;
        out.append(allocator, unsafe { allocator.dupe(u8, comps[5].values.items[0]) }?)?;
    }
    // family
    let f: usize = 0;
    while (f < comps[6].values.items.len) {
        out.append(allocator, unsafe { allocator.dupe(u8, comps[6].values.items[f]) }?)?;
        f += 1;
    }
}
