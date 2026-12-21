// clean-css/src/level2_props.cp — Level 2 property override, component population & shorthand merging
// Mirrors lib/optimizer/level-2/properties/*.js
import { strEq, eqIgnoreCase, startsWith } from "cap:ascii";
import {
    TokenKind,
    CssToken,
    HackKind,
    inStringList,
    stripVendorPrefix,
    extractVendorPrefix,
} from "./utils.cp";
import { CleanCssContext, CleanCssOptions } from "./options.cp";
import { Validator } from "./validator.cp";
import {
    PropertyDescriptor,
    OverrideStrategy,
    lookupPropertyConfig,
    findParentShorthand,
    isShorthandProperty,
} from "./configuration.cp";
import {
    WrappedProperty,
    deinitWrappedList,
    wrapForOptimizing,
    restoreFromOptimizing,
    canOverrideValue,
    breakUpShorthand,
    restoreShorthandValues,
} from "./property_ops.cp";
const std = @import("std");

// ---------------------------------------------------------------------------
// Property helper predicates (mirrors properties/has-*.js, is-*.js, find-*.js)
// ---------------------------------------------------------------------------
pub fn hasInherit(prop: WrappedProperty): bool {
    let i: usize = 0;
    while (i < prop.values.items.len) {
        if (eqIgnoreCase(prop.values.items[i], "inherit")) return true;
        i += 1;
    }
    return false;
}

pub fn hasUnset(prop: WrappedProperty): bool {
    let i: usize = 0;
    while (i < prop.values.items.len) {
        if (eqIgnoreCase(prop.values.items[i], "unset")) return true;
        i += 1;
    }
    return false;
}

pub fn hasSameValues(a: WrappedProperty, b: WrappedProperty): bool {
    if (a.values.items.len != b.values.items.len) return false;
    let i: usize = 0;
    while (i < a.values.items.len) {
        if (!strEq(a.values.items[i], b.values.items[i])) return false;
        i += 1;
    }
    return true;
}

pub fn isComponentOf(shorthand_name: string, candidate_name: string, deep: bool): bool {
    let desc = lookupPropertyConfig(shorthand_name) ?? return false;
    if (!desc.shorthand) return false;
    let i: usize = 0;
    while (i < desc.components.len) {
        if (strEq(desc.components[i], candidate_name)) return true;
        if (deep && isComponentOf(desc.components[i], candidate_name, true)) return true;
        i += 1;
    }
    return false;
}

pub fn isMergeableShorthand(prop: WrappedProperty, options: CleanCssOptions): bool {
    if (prop.unused || prop.multiplex || prop.hasVariable()) return false;
    if (prop.hack != HackKind.None) return false;
    if (options.level.level2.isSkipped(prop.name)) return false;
    return true;
}

pub fn overridesNonComponentShorthand(prop_name: string, other_name: string): bool {
    if (strEq(prop_name, "border") && startsWith(other_name, "border-")) {
        if (strEq(other_name, "border-radius") || startsWith(other_name, "border-top-left-radius")
            || startsWith(other_name, "border-top-right-radius")
            || startsWith(other_name, "border-bottom-right-radius")
            || startsWith(other_name, "border-bottom-left-radius")
            || strEq(other_name, "border-collapse") || strEq(other_name, "border-spacing"))
        {
            return false;
        }
        return true;
    }
    return false;
}

pub fn findComponentIndex(shorthand: WrappedProperty, comp_name: string): usize? {
    let i: usize = 0;
    while (i < shorthand.components.items.len) {
        if (strEq(shorthand.components.items[i].name, comp_name)) {
            return i;
        }
        i += 1;
    }
    return null;
}

pub fn everyValuesPair(
    validator: Validator,
    strategy: OverrideStrategy,
    left: WrappedProperty,
    right: WrappedProperty,
): bool {
    if (left.values.items.len == 0 || right.values.items.len == 0) return false;
    let max_len = if (left.values.items.len > right.values.items.len) left.values.items.len else right.values.items.len;
    let i: usize = 0;
    while (i < max_len) {
        let lv = left.values.items[if (i < left.values.items.len) i else left.values.items.len - 1];
        let rv = right.values.items[if (i < right.values.items.len) i else right.values.items.len - 1];
        if (!canOverrideValue(validator, strategy, lv, rv)) {
            return false;
        }
        i += 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Populate components for all shorthand properties (mirrors populate-components.js)
// ---------------------------------------------------------------------------
pub fn populateComponents(
    allocator: std.mem.Allocator,
    properties: *std.ArrayList(WrappedProperty),
    validator: Validator,
    options: CleanCssOptions,
)! {
    let i: usize = 0;
    while (i < properties.items.len) {
        let prop = *properties.items[i];
        if (!prop.unused && prop.shorthand && !options.level.level2.isSkipped(prop.name)) {
            * = breakUpShorthand(allocator, prop, validator)?;
        }
        i += 1;
    }
}

// ---------------------------------------------------------------------------
// Override duplicate / shadowed properties (mirrors override-properties.js)
// ---------------------------------------------------------------------------
pub fn overrideProperties(
    allocator: std.mem.Allocator,
    properties: *std.ArrayList(WrappedProperty),
    validator: Validator,
    options: CleanCssOptions,
)! {
    if (!options.level.level2.override_properties) return;
    if (properties.items.len <= 1) return;

    let i: usize = 0;
    while (i < properties.items.len) {
        let left = *properties.items[i];
        if (left.unused || options.level.level2.isSkipped(left.name)) {
            i += 1;
            continue;
        }

        let j = i + 1;
        while (j < properties.items.len) {
            let right = *properties.items[j];
            if (right.unused || options.level.level2.isSkipped(right.name)) {
                j += 1;
                continue;
            }

            // Hacks must match to override each other
            if (left.hack != right.hack) {
                j += 1;
                continue;
            }

            // Case 1: Exact same property name
            if (strEq(left.name, right.name)) {
                if (left.important && !right.important) {
                    // Left !important wins over later non-important
                    right.unused = true;
                } else if (canPropertyOverride(validator, left.*, right.*)) {
                    // Right overrides left
                    left.unused = true;
                    break;
                }
                j += 1;
                continue;
            }

            // Case 2: Later shorthand completely overrides earlier longhand component
            if (right.shorthand && (isComponentOf(right.name, left.name, true)
                || overridesNonComponentShorthand(right.name, left.name)))
            {
                if (!left.important || right.important) {
                    if (!hasInherit(right.*) && !hasUnset(right.*) && !right.hasVariable()) {
                        left.unused = true;
                        break;
                    }
                }
                j += 1;
                continue;
            }

            // Case 3: Earlier shorthand has a component overridden by later longhand
            // If both have same importance and shorthand was broken up, update component
            if (left.shorthand && left.components.items.len > 0 && isComponentOf(left.name, right.name, false)) {
                if (left.important == right.important && !right.hasVariable() && !hasInherit(right.*) && !hasUnset(right.*)) {
                    if (cidx := findComponentIndex(left.*, right.name)) {
                        // Only fold if no intervening property depends on it
                        let can_fold = !hasInterveningConflict(properties.items, i, j, left.name);
                        if (can_fold) {
                            let comp = *left.components.items[cidx];
                            // Replace component values with right's values
                            let k: usize = 0;
                            while (k < comp.values.items.len) {
                                unsafe { allocator.free(comp.values.items[k]); }
                                k += 1;
                            }
                            comp.values.clearRetainingCapacity();
                            let v: usize = 0;
                            while (v < right.values.items.len) {
                                comp.addValue(allocator, right.values.items[v])?;
                                v += 1;
                            }
                            if (restoreShorthandValues(allocator, left)?) {
                                right.unused = true;
                            }
                        }
                    }
                }
            }

            j += 1;
        }
        i += 1;
    }
}

fn canPropertyOverride(validator: Validator, left: WrappedProperty, right: WrappedProperty): bool {
    if (hasSameValues(left, right)) return true;
    if (left.isCustomProperty() || right.isCustomProperty()) return true;
    if (left.hasVariable() || right.hasVariable()) return false;
    if (left.multiplex != right.multiplex) return false;

    if (desc := lookupPropertyConfig(left.name)) {
        return everyValuesPair(validator, desc.can_override, left, right);
    }

    // Fallback for unconfigured properties: allow override if neither is prefixed/function fallback
    if (left.values.items.len == 1 && right.values.items.len == 1) {
        let lv = left.values.items[0];
        let rv = right.values.items[0];
        if (validator.isPrefixed(lv) != validator.isPrefixed(rv)) return false;
        if (validator.isFunction(lv) != validator.isFunction(rv)) return false;
        return true;
    }
    return true;
}

fn hasInterveningConflict(props: []const WrappedProperty, start_idx: usize, end_idx: usize, shorthand_name: string): bool {
    let k = start_idx + 1;
    while (k < end_idx) {
        let p = props[k];
        if (!p.unused) {
            if (strEq(p.name, shorthand_name) || isComponentOf(shorthand_name, p.name, true)) {
                return true;
            }
        }
        k += 1;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Merge longhand components into shorthand (mirrors merge-into-shorthands.js)
// ---------------------------------------------------------------------------
pub fn mergeIntoShorthands(
    allocator: std.mem.Allocator,
    properties: *std.ArrayList(WrappedProperty),
    validator: Validator,
    options: CleanCssOptions,
)! {
    if (!options.level.level2.merge_into_shorthands || !options.compatibility.properties.merging) {
        return;
    }
    * = validator;

    let candidates: [12]string = [
        "margin",
        "padding",
        "border-width",
        "border-style",
        "border-color",
        "border-radius",
        "border-top",
        "border-right",
        "border-bottom",
        "border-left",
        "overflow",
        "gap",
    ];

    let c: usize = 0;
    while (c < candidates.len) {
        let sh_name = candidates[c];
        if (!options.level.level2.isSkipped(sh_name)) {
            tryMergeShorthandGroup(allocator, properties, sh_name, options)?;
        }
        c += 1;
    }

    // Also try merging border-width + border-style + border-color -> border
    if (!options.level.level2.isSkipped("border")) {
        tryMergeShorthandGroup(allocator, properties, "border", options)?;
    }

    // Also try merging outline-color + outline-style + outline-width -> outline
    if (!options.level.level2.isSkipped("outline")) {
        tryMergeShorthandGroup(allocator, properties, "outline", options)?;
    }

    // Also try merging list-style-type + list-style-position + list-style-image -> list-style
    if (!options.level.level2.isSkipped("list-style")) {
        tryMergeShorthandGroup(allocator, properties, "list-style", options)?;
    }
}

fn tryMergeShorthandGroup(
    allocator: std.mem.Allocator,
    properties: *std.ArrayList(WrappedProperty),
    shorthand_name: string,
    options: CleanCssOptions,
)! {
    let desc = lookupPropertyConfig(shorthand_name) ?? return;
    let comp_count = desc.components.len;
    if (comp_count == 0 || comp_count > 8) return;

    // Locate the last active occurrence of each component
    let indices: [8]usize = [0; 8];
    let found: [8]bool = [false; 8];
    let found_count: usize = 0;
    let expected_important: bool = false;
    let importance_set = false;
    let last_pos: usize = 0;

    let i: usize = 0;
    while (i < properties.items.len) {
        let p = properties.items[i];
        if (!isMergeableShorthand(p, options)) {
            i += 1;
            continue;
        }
        let k: usize = 0;
        while (k < comp_count) {
            if (strEq(p.name, desc.components[k])) {
                if (!importance_set) {
                    expected_important = p.important;
                    importance_set = true;
                } else if (p.important != expected_important) {
                    return;
                }
                if (hasInherit(p) || hasUnset(p)) return;
                if (!found[k]) {
                    found[k] = true;
                    found_count += 1;
                }
                indices[k] = i;
                if (i > last_pos) last_pos = i;
                break;
            }
            k += 1;
        }
        i += 1;
    }

    // All components must be present to safely merge into shorthand
    if (found_count != comp_count) return;

    // Calculate original serialized length of the longhands
    let orig_len: usize = 0;
    let m: usize = 0;
    while (m < comp_count) {
        orig_len += estimatePropertyLen(properties.items[indices[m]]);
        m += 1;
    }

    // Build candidate shorthand WrappedProperty
    let merged = WrappedProperty.init(allocator, shorthand_name, properties.items[last_pos].meta)?;
    errdefer merged.deinit(allocator);
    merged.shorthand = true;
    merged.important = expected_important;

    let n: usize = 0;
    while (n < comp_count) {
        let comp_clone = properties.items[indices[n]].clone(allocator)?;
        merged.components.append(allocator, comp_clone)?;
        n += 1;
    }

    let ok = restoreShorthandValues(allocator, *merged)?;
    if (!ok) {
        merged.deinit(allocator);
        return;
    }

    let merged_len = estimatePropertyLen(merged);
    if (merged_len > orig_len) {
        merged.deinit(allocator);
        return;
    }

    // Mark old longhands unused and replace the last component slot with the shorthand
    let u: usize = 0;
    while (u < comp_count) {
        properties.items[indices[u]].unused = true;
        u += 1;
    }
    properties.append(allocator, merged)?;
}

fn estimatePropertyLen(prop: WrappedProperty): usize {
    let total = prop.name.len + 2; // name + ":" + ";"
    let i: usize = 0;
    while (i < prop.values.items.len) {
        if (i > 0) total += 1;
        total += prop.values.items[i].len;
        i += 1;
    }
    if (prop.important) total += 10;
    return total;
}

// ---------------------------------------------------------------------------
// Top-level Level 2 property optimization entry point (mirrors properties/optimize.js)
// ---------------------------------------------------------------------------
pub fn optimizeLevel2Properties(
    allocator: std.mem.Allocator,
    body: *std.ArrayList(CssToken),
    context: *CleanCssContext,
    validator: Validator,
)! {
    if (body.items.len == 0) return;

    // Skip rules that contain non-property tokens (e.g. raw blocks, special comments, margin boxes)
    let p: usize = 0;
    while (p < body.items.len) {
        if (body.items[p].kind != TokenKind.Property) return;
        p += 1;
    }

    let include_hacks = context.options.compatibility.properties.ie_prefix_hack
        || context.options.compatibility.properties.ie_suffix_hack
        || context.options.compatibility.properties.ie_bang_hack;

    let wrapped = wrapForOptimizing(allocator, body.items, include_hacks)?;
    defer deinitWrappedList(allocator, *wrapped);

    populateComponents(allocator, *wrapped, validator, context.options)?;
    overrideProperties(allocator, *wrapped, validator, context.options)?;
    mergeIntoShorthands(allocator, *wrapped, validator, context.options)?;

    restoreFromOptimizing(allocator, wrapped.items, body)?;
}
