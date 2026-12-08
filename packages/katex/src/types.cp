// KaTeX core types and enums
// Ported from src/types/index.ts, src/types/fonts.ts, src/atoms.ts
const std = @import("std");

pub enum Mode {
    math,
    text,

    pub fn toString(): []const u8 {
        return switch (_) {
            .math => "math",
            .text => "text",
        };
    }

    pub static fn fromString(s: []const u8): Mode? {
        if (std.mem.eql(u8, s, "math")) return .math;
        if (std.mem.eql(u8, s, "text")) return .text;
        return null;
    }
}

pub enum StyleStr {
    text,
    display,
    script,
    scriptscript,

    pub fn toString(): []const u8 {
        return switch (_) {
            .text => "text",
            .display => "display",
            .script => "script",
            .scriptscript => "scriptscript",
        };
    }

    pub static fn fromString(s: []const u8): StyleStr? {
        if (std.mem.eql(u8, s, "text")) return .text;
        if (std.mem.eql(u8, s, "display")) return .display;
        if (std.mem.eql(u8, s, "script")) return .script;
        if (std.mem.eql(u8, s, "scriptscript")) return .scriptscript;
        return null;
    }
}

pub enum BreakToken {
    none,
    right_paren,
    right_bracket,
    right_brace,
    endgroup,
    dollar,
    right_cmd,
    end_cmd,
    backslash_end,
    eof,

    pub fn tokenText(): []const u8 {
        return switch (_) {
            .none => "",
            .right_paren => ")",
            .right_bracket => "]",
            .right_brace => "}",
            .endgroup => "\\endgroup",
            .dollar => "$",
            .right_cmd => "\\right",
            .end_cmd => "\\end",
            .backslash_end => "\\)",
            .eof => "EOF",
        };
    }

    pub static fn fromText(s: []const u8): BreakToken? {
        if (std.mem.eql(u8, s, ")")) return .right_paren;
        if (std.mem.eql(u8, s, "]")) return .right_bracket;
        if (std.mem.eql(u8, s, "}")) return .right_brace;
        if (std.mem.eql(u8, s, "\\endgroup")) return .endgroup;
        if (std.mem.eql(u8, s, "$")) return .dollar;
        if (std.mem.eql(u8, s, "\\right")) return .right_cmd;
        if (std.mem.eql(u8, s, "\\end")) return .end_cmd;
        if (std.mem.eql(u8, s, "\\)")) return .backslash_end;
        if (std.mem.eql(u8, s, "EOF")) return .eof;
        return null;
    }
}

pub enum ArgType {
    color,
    size,
    url,
    raw,
    original,
    hbox,
    primitive,
    math,
    text,
}

pub enum AtomGroup {
    bin,
    close,
    inner,
    open,
    punct,
    rel,

    pub fn toClassName(): []const u8 {
        return switch (_) {
            .bin => "mbin",
            .close => "mclose",
            .inner => "minner",
            .open => "mopen",
            .punct => "mpunct",
            .rel => "mrel",
        };
    }

    pub fn toString(): []const u8 {
        return switch (_) {
            .bin => "bin",
            .close => "close",
            .inner => "inner",
            .open => "open",
            .punct => "punct",
            .rel => "rel",
        };
    }
}

pub enum OutputType {
    html,
    mathml,
    htmlAndMathml,

    pub fn toString(): []const u8 {
        return switch (_) {
            .html => "html",
            .mathml => "mathml",
            .htmlAndMathml => "htmlAndMathml",
        };
    }

    pub static fn fromString(s: []const u8): OutputType? {
        if (std.mem.eql(u8, s, "html")) return .html;
        if (std.mem.eql(u8, s, "mathml")) return .mathml;
        if (std.mem.eql(u8, s, "htmlAndMathml")) return .htmlAndMathml;
        return null;
    }
}

pub enum StrictMode {
    ignore,
    warn,
    err,

    pub fn toString(): []const u8 {
        return switch (_) {
            .ignore => "ignore",
            .warn => "warn",
            .err => "error",
        };
    }
}

pub struct TrustContext {
    command: []const u8 = "",
    url: ([]const u8)? = null,
    protocol: ([]const u8)? = null,
    className: ([]const u8)? = null,
    id: ([]const u8)? = null,
    style: ([]const u8)? = null,
}

pub struct Measurement {
    number: f64 = 0.0,
    unit: []const u8 = "em",
}

pub enum DomType {
    mord,
    mop,
    mbin,
    mrel,
    mopen,
    mclose,
    mpunct,
    minner,

    pub fn toClassName(): []const u8 {
        return switch (_) {
            .mord => "mord",
            .mop => "mop",
            .mbin => "mbin",
            .mrel => "mrel",
            .mopen => "mopen",
            .mclose => "mclose",
            .mpunct => "mpunct",
            .minner => "minner",
        };
    }

    pub static fn fromClassName(s: []const u8): DomType? {
        if (std.mem.eql(u8, s, "mord")) return .mord;
        if (std.mem.eql(u8, s, "mop")) return .mop;
        if (std.mem.eql(u8, s, "mbin")) return .mbin;
        if (std.mem.eql(u8, s, "mrel")) return .mrel;
        if (std.mem.eql(u8, s, "mopen")) return .mopen;
        if (std.mem.eql(u8, s, "mclose")) return .mclose;
        if (std.mem.eql(u8, s, "mpunct")) return .mpunct;
        if (std.mem.eql(u8, s, "minner")) return .minner;
        return null;
    }
}

pub enum FontVariant {
    normal,
    bold,
    italic,
    bold_italic,
    double_struck,
    bold_fraktur,
    script,
    bold_script,
    fraktur,
    sans_serif,
    bold_sans_serif,
    sans_serif_italic,
    monospace,

    pub fn toMathMLAttr(): []const u8 {
        return switch (_) {
            .normal => "normal",
            .bold => "bold",
            .italic => "italic",
            .bold_italic => "bold-italic",
            .double_struck => "double-struck",
            .bold_fraktur => "bold-fraktur",
            .script => "script",
            .bold_script => "bold-script",
            .fraktur => "fraktur",
            .sans_serif => "sans-serif",
            .bold_sans_serif => "bold-sans-serif",
            .sans_serif_italic => "sans-serif-italic",
            .monospace => "monospace",
        };
    }
}

pub struct FontMapSpec {
    variant: FontVariant,
    fontName: []const u8,
}

pub enum DelimSizing {
    big,
    Big,
    bigg,
    Bigg,

    pub fn toSizeIndex(): u8 {
        return switch (_) {
            .big => 1,
            .Big => 2,
            .bigg => 3,
            .Bigg => 4,
        };
    }
}

pub enum ErrorCode {
    none,
    unexpected_token,
    expected_token,
    undefined_control_sequence,
    extra_close_brace,
    missing_close_brace,
    invalid_delimiter,
    invalid_unit,
    invalid_color,
    invalid_environment,
    mismatched_environment,
    double_superscript,
    double_subscript,
    max_expand_exceeded,
    strict_mode_error,
    untrusted_command,
    invalid_argument,
    out_of_memory,
}

pub const ATOMS: [6]AtomGroup = [
    .bin,
    .close,
    .inner,
    .open,
    .punct,
    .rel,
];

pub fn isAtomGroup(name: []const u8): bool {
    return std.mem.eql(u8, name, "bin") ||
        std.mem.eql(u8, name, "close") ||
        std.mem.eql(u8, name, "inner") ||
        std.mem.eql(u8, name, "open") ||
        std.mem.eql(u8, name, "punct") ||
        std.mem.eql(u8, name, "rel");
}
