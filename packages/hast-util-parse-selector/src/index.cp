// Source: npm/hast-util-parse-selector@4.0.0 (https://github.com/syntax-tree/hast-util-parse-selector, MIT) | Upstream LOC: 87 -> CP LOC: 149 (171.3%)
//
// Create a HAST element from a simple CSS selector (`tag#id.class1.class2`).
// 1:1 port of upstream `hast-util-parse-selector@4.0.0`:
// - Extracts optional tag name (defaults to `defaultTagName` or `"div"`).
// - Extracts optional `id` (`#baz`); if multiple IDs are present, the last one wins.
// - Extracts zero or more CSS classes (`.foo.bar`) into `properties.class_name`.
// - Produces a HAST `Element` node with `type_name = "element"` and empty `children`.

const std = @import("std");

/// Properties map of a HAST Element produced by `parseSelector`.
pub struct HastProperties {
    /// Element `id` attribute if `#id` was present (last `#id` wins).
    pub id: ([]const u8)? = null,
    /// Element `className` list if one or more `.class` segments were present.
    pub class_name: [][]const u8 = &.{},

    /// Returns true if `class_name` contains `cls`.
    pub fn hasClass(cls: []const u8): bool {
        for (c of _.class_name) {
            if (std.mem.eql(u8, c, cls)) return true;
        }
        return false;
    }

    /// Returns the number of parsed CSS classes.
    pub fn classCount(): usize {
        return _.class_name.len;
    }
}

/// HAST `Element` node returned by `parseSelector`.
pub struct HastElement {
    /// Always `"element"` per the HAST specification.
    pub type_name: []const u8 = "element",
    /// Parsed tag name, or `defaultTagName`, or `"div"`.
    pub tag_name: []const u8 = "div",
    /// Parsed element properties (`id` and `class_name`).
    pub properties: HastProperties = HastProperties{},
    /// Child nodes (always empty for freshly parsed selector elements).
    pub children: []HastElement = &.{},
    /// Allocator that owns `properties.class_name` slice.
    pub alloc: std.mem.Allocator,

    /// Frees the `properties.class_name` slice (slices inside borrow from input selector).
    pub fn deinit(*_) {
        if (_.properties.class_name.len > 0) {
            _.alloc.free(_.properties.class_name);
            _.properties.class_name = _.properties.class_name[0..0];
        }
    }
}

/// Finds the next index of `#` or `.` in `value` starting at `start`, mirroring `/[#.]/g`.
fn findNextDelimiter(value: []const u8, start: usize): usize? {
    let i = start;
    while (i < value.len) : (i += 1) {
        const ch = value[i];
        if (ch == '#' or ch == '.') {
            return i;
        }
    }
    return null;
}

/// Create a HAST element from a simple CSS selector.
///
/// - `selector`: Simple CSS selector (optional). Can contain a tag name (`foo`),
///   classes (`.bar`), and an ID (`#baz`). Multiple classes are allowed.
///   Uses the last ID if multiple IDs are found.
/// - `default_tag_name`: Tag name to use if `selector` does not specify one (default: `"div"`).
///
/// Returned string slices (`tag_name`, `properties.id`, elements of `properties.class_name`)
/// borrow directly from `selector` / `default_tag_name` with zero string copies.
/// Call `elem.deinit()` to free the `class_name` slice array.
pub fn parseSelector(
    alloc: std.mem.Allocator,
    selector: ([]const u8)?,
    default_tag_name: ([]const u8)?,
): HastElement! {
    const value = selector ?? "";
    let props = HastProperties{};
    let classes: std.ArrayList([]const u8) = .empty;
    errdefer classes.deinit(alloc);

    let start: usize = 0;
    let previous: u8 = 0;
    let tag_name: ([]const u8)? = null;

    while (start < value.len) {
        const match_pos = findNextDelimiter(value, start);
        const end = match_pos ?? value.len;
        const subvalue = value[start..end];

        if (subvalue.len > 0) {
            if (previous == 0) {
                tag_name = subvalue;
            } else if (previous == '#') {
                props.id = subvalue;
            } else {
                try classes.append(alloc, subvalue);
            }
            start += subvalue.len;
        }

        if (mp := match_pos) {
            previous = value[mp];
            start += 1;
        }
    }

    if (classes.items.len > 0) {
        props.class_name = try classes.toOwnedSlice(alloc);
    } else {
        classes.deinit(alloc);
    }

    let resolved_tag: []const u8 = "div";
    if (tn := tag_name) {
        if (tn.len > 0) {
            resolved_tag = tn;
        }
    } else if (dtn := default_tag_name) {
        if (dtn.len > 0) {
            resolved_tag = dtn;
        }
    }

    return HastElement{
        .type_name = "element",
        .tag_name = resolved_tag,
        .properties = props,
        .children = &.{},
        .alloc = alloc,
    };
}

/// Convenience helper for `parseSelector(alloc, selector, null)` using default `"div"`.
pub fn parseSelectorDefault(alloc: std.mem.Allocator, selector: ([]const u8)?): HastElement! {
    return parseSelector(alloc, selector, null);
}

export {
    HastProperties,
    HastElement,
    parseSelector,
    parseSelectorDefault,
};
