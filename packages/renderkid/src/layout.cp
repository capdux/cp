// Block & Layout engine with line/block prependors, appendors, bullet rendering, and word wrapping
// (port of lib/Layout.js, lib/layout/Block.js, and lib/layout/block/*)
const std = @import("std");
import { strEq } from "cap:ascii";
import { SpecialString } from "./special_string.cp";
import { BulletAlign, BulletConfig } from "./declarations.cp";
import { BlockConfig } from "./style_applier.cp";
import { DEFAULT_TERMINAL_WIDTH } from "./tools.cp";

pub struct LayoutConfig {
    terminal_width: usize = DEFAULT_TERMINAL_WIDTH,
}

/// Renders left margin, padding, and first-line bullet for each line of a block.
pub struct LinePrependor {
    amount: usize = 0,
    bullet_enabled: bool = false,
    bullet_char: []const u8 = "",
    bullet_color: []const u8 = "none",
    bullet_align: BulletAlign = .Left,
    line_index: usize = 0,

    pub fn render(*_, alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);

        const is_first = (_.line_index == 0);
        _.line_index += 1;

        if (is_first and _.bullet_enabled and _.bullet_char.len > 0) {
            const b_len = _.bullet_char.len;
            const total_space = if (_.amount > b_len) _.amount else b_len;
            const pad_total = total_space - b_len;
            let pad_left: usize = 0;
            let pad_right: usize = 0;
            switch (_.bullet_align) {
                .Left => { pad_right = pad_total; },
                .Right => { pad_left = pad_total; },
                .Center => {
                    pad_left = pad_total / 2;
                    pad_right = pad_total - pad_left;
                },
            }
            for (_i of 0..pad_left) try out.append(alloc, ' ');
            const has_color = _.bullet_color.len > 0 and !strEq(_.bullet_color, "none");
            if (has_color) {
                try out.appendSlice(alloc, "<color-");
                try out.appendSlice(alloc, _.bullet_color);
                try out.append(alloc, '>');
            }
            try out.appendSlice(alloc, _.bullet_char);
            if (has_color) {
                try out.appendSlice(alloc, "</color-");
                try out.appendSlice(alloc, _.bullet_color);
                try out.append(alloc, '>');
            }
            for (_i of 0..pad_right) try out.append(alloc, ' ');
            return out.toOwnedSlice(alloc);
        }

        for (_i of 0.._.amount) try out.append(alloc, ' ');
        return out.toOwnedSlice(alloc);
    }
}

/// Renders right padding / margin spaces at the end of a line.
pub struct LineAppendor {
    amount: usize = 0,

    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        for (_i of 0.._.amount) try out.append(alloc, ' ');
        return out.toOwnedSlice(alloc);
    }
}

/// Renders top blank lines (marginTop + paddingTop) before a block begins.
pub struct BlockPrependor {
    amount: usize = 0,

    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        for (_i of 0.._.amount) try out.append(alloc, '\n');
        return out.toOwnedSlice(alloc);
    }
}

/// Renders bottom blank lines (paddingBottom + marginBottom) after a block closes.
pub struct BlockAppendor {
    amount: usize = 0,

    pub fn render(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        for (_i of 0.._.amount) try out.append(alloc, '\n');
        return out.toOwnedSlice(alloc);
    }
}

/// Word-aware line wrapper using `SpecialString` visible column widths.
pub struct LineWrapper {
    max_width: usize = DEFAULT_TERMINAL_WIDTH,

    pub fn wrap(alloc: std.mem.Allocator, text: []const u8): !std.ArrayList([]u8) {
        let lines = std.ArrayList([]u8).empty;
        errdefer {
            for (i of 0..lines.items.len) alloc.free(lines.items[i]);
            lines.deinit(alloc);
        }

        let remaining = try SpecialString.init(alloc, text);
        defer remaining.deinit(alloc);

        if (_.max_width == 0 or remaining.visibleLength() <= _.max_width) {
            const copy = try alloc.dupe(u8, remaining.str());
            try lines.append(alloc, copy);
            return lines;
        }

        while (remaining.visibleLength() > _.max_width) {
            let split = try remaining.splitAtWord(alloc, _.max_width);
            defer split.deinit(alloc);
            const left_copy = try alloc.dupe(u8, split.left.str());
            try lines.append(alloc, left_copy);
            try remaining.set(alloc, split.right.str());
            if (remaining.isEmpty()) break;
        }
        if (!remaining.isEmpty()) {
            const tail = try alloc.dupe(u8, remaining.str());
            try lines.append(alloc, tail);
        }
        return lines;
    }
}

/// Active block in the RenderKid layout hierarchy.
pub struct Block {
    alloc: std.mem.Allocator,
    layout: *Layout,
    parent: (*Block)? = null,
    name: []const u8 = "",
    left_indent: usize = 0,
    right_indent: usize = 0,
    content_width: usize = DEFAULT_TERMINAL_WIDTH,
    margin_top: usize = 0,
    margin_bottom: usize = 0,
    padding_top: usize = 0,
    padding_bottom: usize = 0,
    line_prependor: LinePrependor = .{},
    line_appendor: LineAppendor = .{},
    block_prependor: BlockPrependor = .{},
    block_appendor: BlockAppendor = .{},
    line_wrapper: LineWrapper = .{},
    buffer: SpecialString = SpecialString.empty(),
    is_open: bool = false,
    has_written_lines: bool = false,

    pub static fn init(
        alloc: std.mem.Allocator,
        layout: *Layout,
        parent: (*Block)?,
        cfg: *const BlockConfig,
        name: []const u8,
    ): !*Block {
        const parent_left = if (p := parent) p.left_indent else 0;
        const parent_right = if (p := parent) p.right_indent else 0;
        const own_left = cfg.margin_left + cfg.padding_left;
        const own_right = cfg.margin_right + cfg.padding_right;
        const total_left = parent_left + own_left;
        const total_right = parent_right + own_right;

        const term_w = layout.config.terminal_width;
        let avail_w = if (term_w > total_left + total_right) term_w - total_left - total_right else 1;
        if (explicit_w := cfg.width) {
            if (explicit_w > 0 and explicit_w < avail_w) avail_w = explicit_w;
        }

        let b = try alloc.create(Block);
        errdefer alloc.destroy(b);
        b.* = Block{
            alloc: alloc,
            layout: layout,
            parent: parent,
            name: name,
            left_indent: total_left,
            right_indent: total_right,
            content_width: avail_w,
            margin_top: cfg.margin_top,
            margin_bottom: cfg.margin_bottom,
            padding_top: cfg.padding_top,
            padding_bottom: cfg.padding_bottom,
            line_prependor: LinePrependor{
                amount: total_left,
                bullet_enabled: cfg.bullet.enabled,
                bullet_char: cfg.bullet.char_str,
                bullet_color: cfg.bullet.color,
                bullet_align: cfg.bullet.alignment,
            },
            line_appendor: LineAppendor{ amount: own_right },
            block_prependor: BlockPrependor{ amount: cfg.margin_top + cfg.padding_top },
            block_appendor: BlockAppendor{ amount: cfg.padding_bottom + cfg.margin_bottom },
            line_wrapper: LineWrapper{ max_width: avail_w },
            buffer: SpecialString.empty(),
            is_open: false,
        };
        return b;
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.alloc);
        _.alloc.destroy(_);
    }

    pub fn open(*_): !void {
        if (_.is_open) return;
        _.is_open = true;
        if (p := _.parent) {
            try p.flushBuffer();
        }
        const top_lines = _.block_prependor.amount;
        for (_i of 0..top_lines) {
            try _.layout.appendLine("");
        }
        _.layout.active_block = _;
    }

    /// Write inline text or markup into this block (splitting on explicit `\n` newlines).
    pub fn write(*_, text: []const u8): !void {
        if (text.len == 0) return;
        let start: usize = 0;
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            if (text[i] == '\n') {
                if (i > start) {
                    try _.buffer.append(_.alloc, text[start..i]);
                }
                try _.flushLineForced();
                start = i + 1;
            }
        }
        if (start < text.len) {
            try _.buffer.append(_.alloc, text[start..]);
        }
    }

    fn flushLineForced(*_): !void {
        const raw = try _.alloc.dupe(u8, _.buffer.str());
        defer _.alloc.free(raw);
        _.buffer.reset();
        try _.emitWrappedLines(raw);
    }

    pub fn flushBuffer(*_): !void {
        if (_.buffer.isEmpty()) return;
        const raw = try _.alloc.dupe(u8, _.buffer.str());
        defer _.alloc.free(raw);
        _.buffer.reset();
        try _.emitWrappedLines(raw);
    }

    fn emitWrappedLines(*_, raw: []const u8): !void {
        let wrapped = try _.line_wrapper.wrap(_.alloc, raw);
        defer {
            for (i of 0..wrapped.items.len) _.alloc.free(wrapped.items[i]);
            wrapped.deinit(_.alloc);
        }

        for (i of 0..wrapped.items.len) {
            const prefix = try _.line_prependor.render(_.alloc);
            defer _.alloc.free(prefix);
            const suffix = try _.line_appendor.render(_.alloc);
            defer _.alloc.free(suffix);

            let line = std.ArrayList(u8).empty;
            defer line.deinit(_.alloc);
            try line.appendSlice(_.alloc, prefix);
            try line.appendSlice(_.alloc, wrapped.items[i]);
            try line.appendSlice(_.alloc, suffix);
            try _.layout.appendLine(line.items);
            _.has_written_lines = true;
        }
    }

    /// Open a nested child block inside this block.
    pub fn openBlock(*_, cfg: *const BlockConfig, name: []const u8): !*Block {
        try _.flushBuffer();
        const child = try Block.init(_.alloc, _.layout, _, cfg, name);
        try child.open();
        return child;
    }

    /// Close this block, flushing buffered content and emitting bottom spacing.
    pub fn close(*_): !void {
        if (!_.is_open) return;
        try _.flushBuffer();
        const bot_lines = _.block_appendor.amount;
        for (_i of 0..bot_lines) {
            try _.layout.appendLine("");
        }
        _.is_open = false;
        _.layout.active_block = _.parent;
    }
}

/// Top-level Layout accumulator managing the root block and rendered line output.
pub struct Layout {
    alloc: std.mem.Allocator,
    config: LayoutConfig,
    written: std.ArrayList([]u8),
    root: (*Block)? = null,
    active_block: (*Block)? = null,

    pub static fn init(alloc: std.mem.Allocator, config: LayoutConfig): !*Layout {
        let lay = try alloc.create(Layout);
        errdefer alloc.destroy(lay);
        lay.* = Layout{
            alloc: alloc,
            config: config,
            written: std.ArrayList([]u8).empty,
        };
        let root_cfg = try BlockConfig.initDefault(alloc);
        defer root_cfg.deinit(alloc);
        const root_block = try Block.init(alloc, lay, null, &root_cfg, "__root");
        lay.root = root_block;
        try lay.root.?.open();
        return lay;
    }

    pub fn deinit(*_) {
        const alloc = _.alloc;
        if (r := _.root) {
            r.deinit();
            _.root = null;
        }
        for (i of 0.._.written.items.len) {
            alloc.free(_.written.items[i]);
        }
        _.written.deinit(alloc);
        alloc.destroy(_);
    }

    pub fn getRootBlock(): *Block {
        return _.root.?;
    }

    pub fn append(*_, text: []const u8): !void {
        const copy = try _.alloc.dupe(u8, text);
        try _.written.append(_.alloc, copy);
    }

    pub fn appendLine(*_, text: []const u8): !void {
        try _.append(text);
        let ss = try SpecialString.init(_.alloc, text);
        defer ss.deinit(_.alloc);
        if (ss.visibleLength() < _.config.terminal_width) {
            try _.append("<none>\n</none>");
        }
    }

    /// Finalize the root block and return the joined markup string ready for `AnsiPainter.paint`.
    pub fn get(*_, alloc: std.mem.Allocator): ![]u8 {
        if (r := _.root) {
            if (r.is_open) try r.close();
        }
        if (_.written.items.len > 0) {
            const last = _.written.items[_.written.items.len - 1];
            if (strEq(last, "<none>\n</none>")) {
                const popped = _.written.pop().?;
                _.alloc.free(popped);
            }
        }
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        for (i of 0.._.written.items.len) {
            try out.appendSlice(alloc, _.written.items[i]);
        }
        return out.toOwnedSlice(alloc);
    }
}
