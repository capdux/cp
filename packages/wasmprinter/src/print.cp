// WAT output printer abstraction with ANSI syntax coloring, indentation, string/name escaping,
// IEEE-754 float formatting, and byte-offset annotations.
// Ported 1:1 from crates.io/wasmprinter@0.264.0 src/print.rs.

const std = @import("std");

/// Syntax highlighting category matching `wasmprinter::Print`.
pub enum ColorKind {
    None,
    Name,
    Literal,
    Keyword,
    Type,
    Comment,
}

/// Output style controlling whether ANSI terminal escapes are emitted.
pub enum PrintStyle {
    Plain,
    AnsiColor,
}

/// Dynamic WAT output buffer supporting indentation, ANSI coloring, offset comments, and string escaping.
pub struct PrintBuffer {
    pub allocator: std.mem.Allocator,
    pub buf: std.ArrayListUnmanaged(u8),
    pub style: PrintStyle,
    pub indent_level: usize,
    pub indent_text: []const u8,
    pub line_start: usize,
    pub print_offsets: bool,
    pub current_color: ColorKind,

    pub static fn init(allocator: std.mem.Allocator): PrintBuffer {
        return PrintBuffer {
            allocator: allocator,
            buf: std.ArrayListUnmanaged(u8).empty,
            style: PrintStyle.Plain,
            indent_level: 0,
            indent_text: "  ",
            line_start: 0,
            print_offsets: false,
            current_color: ColorKind.None,
        };
    }

    pub static fn initColored(allocator: std.mem.Allocator): PrintBuffer {
        let p = PrintBuffer.init(allocator);
        p.style = PrintStyle.AnsiColor;
        return p;
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn clear(*_) {
        _.buf.clearRetainingCapacity();
        _.indent_level = 0;
        _.line_start = 0;
        _.current_color = ColorKind.None;
    }

    pub fn asSlice(): []const u8 {
        return _.buf.items;
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.buf.toOwnedSlice(_.allocator);
    }

    pub fn writeStr(*_, s: []const u8): !void {
        try _.buf.appendSlice(_.allocator, s);
    }

    pub fn writeChar(*_, ch: u8): !void {
        try _.buf.append(_.allocator, ch);
    }

    pub fn writeSpace(*_): !void {
        try _.buf.append(_.allocator, ' ');
    }

    pub fn indent(*_) {
        _.indent_level += 1;
    }

    pub fn dedent(*_) {
        if (_.indent_level > 0) _.indent_level -= 1;
    }

    pub fn writeIndent(*_): !void {
        let i: usize = 0;
        while (i < _.indent_level) {
            try _.buf.appendSlice(_.allocator, _.indent_text);
            i += 1;
        }
    }

    pub fn newline(*_): !void {
        try _.resetColor();
        try _.buf.append(_.allocator, '\n');
        _.line_start = _.buf.items.len;
    }

    pub fn newlineAndIndent(*_): !void {
        try _.newline();
        try _.writeIndent();
    }

    pub fn newlineWithOffset(*_, offset: usize): !void {
        if (_.print_offsets) {
            const cur_col = _.buf.items.len - _.line_start;
            const target_col: usize = 48;
            if (cur_col < target_col) {
                let pad = target_col - cur_col;
                while (pad > 0) {
                    try _.buf.append(_.allocator, ' ');
                    pad -= 1;
                }
            } else {
                try _.buf.append(_.allocator, ' ');
            }
            try _.startComment();
            try _.writeStr(";; @");
            try _.writeHexU32(@truncate(offset));
            try _.resetColor();
        }
        try _.newline();
    }

    pub fn startColor(*_, kind: ColorKind): !void {
        if (_.style != PrintStyle.AnsiColor) return;
        if (_.current_color == kind) return;
        _.current_color = kind;
        switch (kind) {
            ColorKind.None => try _.buf.appendSlice(_.allocator, "\x1b[0m"),
            ColorKind.Name => try _.buf.appendSlice(_.allocator, "\x1b[36m"),
            ColorKind.Literal => try _.buf.appendSlice(_.allocator, "\x1b[32m"),
            ColorKind.Keyword => try _.buf.appendSlice(_.allocator, "\x1b[1;34m"),
            ColorKind.Type => try _.buf.appendSlice(_.allocator, "\x1b[33m"),
            ColorKind.Comment => try _.buf.appendSlice(_.allocator, "\x1b[90m"),
        }
    }

    pub fn startName(*_): !void { try _.startColor(ColorKind.Name); }
    pub fn startLiteral(*_): !void { try _.startColor(ColorKind.Literal); }
    pub fn startKeyword(*_): !void { try _.startColor(ColorKind.Keyword); }
    pub fn startType(*_): !void { try _.startColor(ColorKind.Type); }
    pub fn startComment(*_): !void { try _.startColor(ColorKind.Comment); }
    pub fn resetColor(*_): !void { try _.startColor(ColorKind.None); }

    pub fn writeKeyword(*_, kw: []const u8): !void {
        try _.startKeyword();
        try _.writeStr(kw);
        try _.resetColor();
    }

    pub fn writeType(*_, ty: []const u8): !void {
        try _.startType();
        try _.writeStr(ty);
        try _.resetColor();
    }

    pub fn writeName(*_, name: []const u8): !void {
        try _.startName();
        try _.writeChar('$');
        if (isValidWatIdent(name)) {
            try _.writeStr(name);
        } else {
            try _.writeQuotedRaw(name);
        }
        try _.resetColor();
    }

    pub fn writeComment(*_, text: []const u8): !void {
        try _.startComment();
        try _.writeStr("(;");
        try _.writeStr(text);
        try _.writeStr(";)");
        try _.resetColor();
    }

    pub fn writeU32(*_, val: u32): !void {
        try _.startLiteral();
        let tmp: [16]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return error.FormatFailed;
        try _.writeStr(s);
        try _.resetColor();
    }

    pub fn writeU64(*_, val: u64): !void {
        try _.startLiteral();
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return error.FormatFailed;
        try _.writeStr(s);
        try _.resetColor();
    }

    pub fn writeI32(*_, val: i32): !void {
        try _.startLiteral();
        let tmp: [16]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return error.FormatFailed;
        try _.writeStr(s);
        try _.resetColor();
    }

    pub fn writeI64(*_, val: i64): !void {
        try _.startLiteral();
        let tmp: [32]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return error.FormatFailed;
        try _.writeStr(s);
        try _.resetColor();
    }

    pub fn writeHexU32(*_, val: u32): !void {
        let tmp: [16]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{x}", .{val}) catch return error.FormatFailed;
        try _.writeStr(s);
    }

    pub fn writeHexU64(*_, val: u64): !void {
        let tmp: [24]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{x}", .{val}) catch return error.FormatFailed;
        try _.writeStr(s);
    }

    pub fn writeF32(*_, bits: u32): !void {
        try _.startLiteral();
        const sign = (bits >> 31) != 0;
        const exp = (bits >> 23) & 0xff;
        const frac = bits & 0x7fffff;
        if (exp == 0xff) {
            if (sign) try _.writeChar('-');
            if (frac == 0) {
                try _.writeStr("inf");
            } else if (frac == 0x400000) {
                try _.writeStr("nan");
            } else {
                try _.writeStr("nan:0x");
                try _.writeHexU32(frac);
            }
            try _.resetColor();
            return;
        }
        const f: f32 = @bitCast(bits);
        let tmp: [64]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{f}) catch return error.FormatFailed;
        try _.writeStr(s);
        try _.resetColor();
    }

    pub fn writeF64(*_, bits: u64): !void {
        try _.startLiteral();
        const sign = (bits >> 63) != 0;
        const exp = (bits >> 52) & 0x7ff;
        const frac = bits & 0x000fffffffffffff;
        if (exp == 0x7ff) {
            if (sign) try _.writeChar('-');
            if (frac == 0) {
                try _.writeStr("inf");
            } else if (frac == 0x0008000000000000) {
                try _.writeStr("nan");
            } else {
                try _.writeStr("nan:0x");
                try _.writeHexU64(frac);
            }
            try _.resetColor();
            return;
        }
        const f: f64 = @bitCast(bits);
        let tmp: [64]u8 = undefined;
        const s = std.fmt.bufPrint(tmp[0..], "{d}", .{f}) catch return error.FormatFailed;
        try _.writeStr(s);
        try _.resetColor();
    }

    /// Write a WAT double-quoted UTF-8 string literal with standard escapes.
    pub fn writeEscapedString(*_, s: []const u8): !void {
        try _.startLiteral();
        try _.writeQuotedRaw(s);
        try _.resetColor();
    }

    /// Write a WAT double-quoted raw byte sequence (used for `data` segments).
    pub fn writeEscapedBytes(*_, data: []const u8): !void {
        try _.startLiteral();
        try _.writeChar('"');
        for (b of data) {
            if (b == '\\') {
                try _.writeStr("\\\\");
            } else if (b == '"') {
                try _.writeStr("\\\"");
            } else if (b == '\n') {
                try _.writeStr("\\n");
            } else if (b == '\r') {
                try _.writeStr("\\r");
            } else if (b == '\t') {
                try _.writeStr("\\t");
            } else if (b >= 0x20 and b <= 0x7e) {
                try _.writeChar(b);
            } else {
                const hex = "0123456789abcdef";
                try _.writeChar('\\');
                try _.writeChar(hex[(b >> 4) & 0x0f]);
                try _.writeChar(hex[b & 0x0f]);
            }
        }
        try _.writeChar('"');
        try _.resetColor();
    }

    fn writeQuotedRaw(*_, s: []const u8): !void {
        try _.writeChar('"');
        for (b of s) {
            if (b == '\\') {
                try _.writeStr("\\\\");
            } else if (b == '"') {
                try _.writeStr("\\\"");
            } else if (b == '\n') {
                try _.writeStr("\\n");
            } else if (b == '\r') {
                try _.writeStr("\\r");
            } else if (b == '\t') {
                try _.writeStr("\\t");
            } else if (b < 0x20 or b == 0x7f) {
                const hex = "0123456789abcdef";
                try _.writeChar('\\');
                try _.writeChar(hex[(b >> 4) & 0x0f]);
                try _.writeChar(hex[b & 0x0f]);
            } else {
                try _.writeChar(b);
            }
        }
        try _.writeChar('"');
    }
}

/// Check whether `s` is a valid unquoted WAT identifier (`$id`).
pub fn isValidWatIdent(s: []const u8): bool {
    if (s.len == 0) return false;
    for (b of s) {
        const ok = (b >= 'a' and b <= 'z') or
            (b >= 'A' and b <= 'Z') or
            (b >= '0' and b <= '9') or
            b == '!' or b == '#' or b == '$' or b == '%' or b == '&' or
            b == '\'' or b == '*' or b == '+' or b == '-' or b == '.' or
            b == '/' or b == ':' or b == '<' or b == '=' or b == '>' or
            b == '?' or b == '@' or b == '\\' or b == '^' or b == '_' or
            b == '`' or b == '|' or b == '~';
        if (!ok) return false;
    }
    return true;
}
