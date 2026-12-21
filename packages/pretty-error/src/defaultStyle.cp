const std = @import("std");
import { SgrColor, SgrStyle, formatStyled } from "cap:ansi";

/// Styling configuration for rendered PrettyError sections, backed by `cap:ansi` SGR styles.
pub struct PrettyStyle {
    margin_left: usize = 2,
    item_margin_left: usize = 2,
    bullet: []const u8 = "-",
    kind_style: SgrStyle,
    wrapper_style: SgrStyle,
    colon_style: SgrStyle,
    message_style: SgrStyle,
    bullet_style: SgrStyle,
    file_style: SgrStyle,
    line_style: SgrStyle,
    what_style: SgrStyle,
    addr_style: SgrStyle,
    extra_style: SgrStyle,

    pub static fn defaults(): PrettyStyle {
        let kind = SgrStyle.plain();
        kind.bg = SgrColor.ansi16(41);
        kind.fg = SgrColor.ansi16(97);

        let grey = SgrStyle.plain();
        grey.fg = SgrColor.ansi16(90);

        let bright_white = SgrStyle.plain();
        bright_white.fg = SgrColor.ansi16(97);

        let bright_yellow = SgrStyle.plain();
        bright_yellow.fg = SgrColor.ansi16(93);

        let white = SgrStyle.plain();
        white.fg = SgrColor.ansi16(37);

        return PrettyStyle {
            kind_style: kind,
            wrapper_style: grey,
            colon_style: grey,
            message_style: bright_white,
            bullet_style: grey,
            file_style: bright_yellow,
            line_style: bright_yellow,
            what_style: white,
            addr_style: grey,
            extra_style: grey,
        };
    }
}

/// Maps a pretty-error / RenderKid color name to a `cap:ansi` `SgrColor`.
pub fn parseColorName(name: []const u8, is_bg: bool): SgrColor {
    const offset: u8 = if (is_bg) 10 else 0;
    if (std.mem.eql(u8, name, "black")) return SgrColor.ansi16(30 + offset);
    if (std.mem.eql(u8, name, "red")) return SgrColor.ansi16(31 + offset);
    if (std.mem.eql(u8, name, "green")) return SgrColor.ansi16(32 + offset);
    if (std.mem.eql(u8, name, "yellow")) return SgrColor.ansi16(33 + offset);
    if (std.mem.eql(u8, name, "blue")) return SgrColor.ansi16(34 + offset);
    if (std.mem.eql(u8, name, "magenta")) return SgrColor.ansi16(35 + offset);
    if (std.mem.eql(u8, name, "cyan")) return SgrColor.ansi16(36 + offset);
    if (std.mem.eql(u8, name, "white")) return SgrColor.ansi16(37 + offset);
    if (std.mem.eql(u8, name, "grey") || std.mem.eql(u8, name, "gray")) return SgrColor.ansi16(90 + offset);
    if (std.mem.eql(u8, name, "bright-red")) return SgrColor.ansi16(91 + offset);
    if (std.mem.eql(u8, name, "bright-green")) return SgrColor.ansi16(92 + offset);
    if (std.mem.eql(u8, name, "bright-yellow")) return SgrColor.ansi16(93 + offset);
    if (std.mem.eql(u8, name, "bright-blue")) return SgrColor.ansi16(94 + offset);
    if (std.mem.eql(u8, name, "bright-magenta")) return SgrColor.ansi16(95 + offset);
    if (std.mem.eql(u8, name, "bright-cyan")) return SgrColor.ansi16(96 + offset);
    if (std.mem.eql(u8, name, "bright-white")) return SgrColor.ansi16(97 + offset);
    return SgrColor.none();
}

/// Appends `text` to `out`, wrapped in ANSI SGR escape sequences via `cap:ansi` when `use_colors` is true.
pub fn appendStyled(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    text: []const u8,
    style: SgrStyle,
    use_colors: bool,
): anyerror!void {
    if (text.len == 0) return;
    if (!use_colors) {
        try out.appendSlice(alloc, text);
        return;
    }
    const buf_len = text.len + 64;
    let buf = try unsafe { alloc.alloc(u8, buf_len) };
    defer { unsafe { alloc.free(buf); } }
    if (styled := formatStyled(text, style, buf)) {
        try out.appendSlice(alloc, styled);
    } else {
        try out.appendSlice(alloc, text);
    }
}

/// Appends `count` ASCII space characters to `out`.
pub fn appendSpaces(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), count: usize): anyerror!void {
    for (i of 0..count) {
        * = i;
        try out.append(alloc, ' ');
    }
}
