// Style appliers converting computed CSS declarations into color tags and BlockConfig
// (port of styleApplier/_common.js, styleApplier/inline.js, styleApplier/block.js)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import { MixedDeclarationSet, BulletConfig } from "./declarations.cp";

pub struct BlockConfig {
    margin_top: usize = 0,
    margin_right: usize = 0,
    margin_bottom: usize = 0,
    margin_left: usize = 0,
    padding_top: usize = 0,
    padding_right: usize = 0,
    padding_bottom: usize = 0,
    padding_left: usize = 0,
    width: usize? = null,
    height: usize? = null,
    bg_color: ([]u8)? = null,
    bullet: BulletConfig,

    pub static fn initDefault(alloc: std.mem.Allocator): !BlockConfig {
        return BlockConfig{
            bullet: try BulletConfig.initDefault(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (bg := _.bg_color) unsafe { alloc.free(bg); }
        _.bullet.deinit(alloc);
    }
}

pub struct AppliedStyle {
    before: []u8,
    after: []u8,
    block_config: BlockConfig,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.before); }
        unsafe { alloc.free(_.after); }
        _.block_config.deinit(alloc);
    }
}

fn buildColorWrappers(
    alloc: std.mem.Allocator,
    style: *const MixedDeclarationSet,
    before_out: *std.ArrayList(u8),
    after_out: *std.ArrayList(u8),
): !void {
    const color_opt = style.color();
    const bg_opt = style.background();

    if (c := color_opt) {
        if (c.len > 0 and !strEq(c, "inherit")) {
            try before_out.appendSlice(alloc, "<color-");
            try before_out.appendSlice(alloc, c);
            try before_out.append(alloc, '>');
        }
    }
    if (bg := bg_opt) {
        if (bg.len > 0 and !strEq(bg, "inherit")) {
            try before_out.appendSlice(alloc, "<bg-");
            try before_out.appendSlice(alloc, bg);
            try before_out.append(alloc, '>');
        }
    }

    // Close in reverse order
    if (bg := bg_opt) {
        if (bg.len > 0 and !strEq(bg, "inherit")) {
            try after_out.appendSlice(alloc, "</bg-");
            try after_out.appendSlice(alloc, bg);
            try after_out.append(alloc, '>');
        }
    }
    if (c := color_opt) {
        if (c.len > 0 and !strEq(c, "inherit")) {
            try after_out.appendSlice(alloc, "</color-");
            try after_out.appendSlice(alloc, c);
            try after_out.append(alloc, '>');
        }
    }
}

/// Apply inline styles (color, background, horizontal padding/margin via `&sp;`).
pub fn applyInlineStyle(alloc: std.mem.Allocator, style: *const MixedDeclarationSet): !AppliedStyle {
    let before = std.ArrayList(u8).empty;
    errdefer before.deinit(alloc);
    let after = std.ArrayList(u8).empty;
    errdefer after.deinit(alloc);

    const ml = style.marginLeft();
    const mr = style.marginRight();
    const pl = style.paddingLeft();
    const pr = style.paddingRight();

    for (_i of 0..ml) try before.appendSlice(alloc, "&sp;");
    try buildColorWrappers(alloc, style, &before, &after);
    for (_i of 0..pl) try before.appendSlice(alloc, "&sp;");

    let after_full = OwnedBytes.init(alloc);
    for (_i of 0..pr) try after_full.appendSlice("&sp;");
    try after_full.appendSlice(after.items);
    for (_i of 0..mr) try after_full.appendSlice("&sp;");
    after.deinit(alloc);

    return AppliedStyle{
        before: try before.toOwnedSlice(alloc),
        after: try after_full.toOwnedSlice(),
        block_config: try BlockConfig.initDefault(alloc),
    };
}

/// Apply block styles (margins, paddings, width, height, bullet, and color/bg tags).
pub fn applyBlockStyle(alloc: std.mem.Allocator, style: *const MixedDeclarationSet): !AppliedStyle {
    let before = std.ArrayList(u8).empty;
    errdefer before.deinit(alloc);
    let after = std.ArrayList(u8).empty;
    errdefer after.deinit(alloc);

    try buildColorWrappers(alloc, style, &before, &after);

    let bc = BlockConfig{
        margin_top: style.marginTop(),
        margin_right: style.marginRight(),
        margin_bottom: style.marginBottom(),
        margin_left: style.marginLeft(),
        padding_top: style.paddingTop(),
        padding_right: style.paddingRight(),
        padding_bottom: style.paddingBottom(),
        padding_left: style.paddingLeft(),
        width: style.width(),
        height: style.height(),
        bg_color: if (bg := style.background()) try unsafe { alloc.dupe(u8, bg) } else null,
        bullet: try style.bullet(alloc),
    };
    errdefer bc.deinit(alloc);

    return AppliedStyle{
        before: try before.toOwnedSlice(alloc),
        after: try after.toOwnedSlice(alloc),
        block_config: bc,
    };
}
