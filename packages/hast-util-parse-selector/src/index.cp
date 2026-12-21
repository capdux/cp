// Source: npm/hast-util-parse-selector@4.0.0 (https://github.com/syntax-tree/hast-util-parse-selector, MIT) | Upstream LOC: 87 -> CP LOC: 98 (112.6%)

const std = @import("std");

pub struct HastProperties {
    pub id: ([]const u8)? = null,
    pub class_name: [][]const u8 = &.{},

    pub fn hasClass(cls: []const u8): bool {
        for (c of _.class_name) {
            if (std.mem.eql(u8, c, cls)) return true;
        }
        return false;
    }

    pub fn classCount(): usize {
        return _.class_name.len;
    }
}

pub struct HastElement {
    pub type_name: []const u8 = "element",
    pub tag_name: []const u8 = "div",
    pub properties: HastProperties = HastProperties{},
    pub children: []HastElement = &.{},
    pub alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        if (_.properties.class_name.len > 0) {
            unsafe { _.alloc.free(_.properties.class_name); }
            _.properties.class_name = _.properties.class_name[0..0];
        }
    }
}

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
        const match_pos = std.mem.indexOfAnyPos(u8, value, start, "#.");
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
        if (tn.len > 0) resolved_tag = tn;
    } else if (dtn := default_tag_name) {
        if (dtn.len > 0) resolved_tag = dtn;
    }

    return HastElement{
        .type_name = "element",
        .tag_name = resolved_tag,
        .properties = props,
        .children = &.{},
        .alloc = alloc,
    };
}

pub fn parseSelectorDefault(alloc: std.mem.Allocator, selector: ([]const u8)?): HastElement! {
    return parseSelector(alloc, selector, null);
}

export { HastProperties, HastElement, parseSelector, parseSelectorDefault };
