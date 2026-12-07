// Stylesheet and default ANSI SGR styles for annotate-snippets.
// Reuses `cap:ansi` SgrStyle and SgrColor primitives.

const std = @import("std");
import { SgrColor, SgrColorKind, SgrStyle } from "cap:ansi";

/// ANSI 16-color palette codes matching anstyle::AnsiColor.
pub const ANSI_COLOR_BLACK: u8 = 0;
pub const ANSI_COLOR_RED: u8 = 1;
pub const ANSI_COLOR_GREEN: u8 = 2;
pub const ANSI_COLOR_YELLOW: u8 = 3;
pub const ANSI_COLOR_BLUE: u8 = 4;
pub const ANSI_COLOR_MAGENTA: u8 = 5;
pub const ANSI_COLOR_CYAN: u8 = 6;
pub const ANSI_COLOR_WHITE: u8 = 7;
pub const ANSI_COLOR_BRIGHT_BLACK: u8 = 8;
pub const ANSI_COLOR_BRIGHT_RED: u8 = 9;
pub const ANSI_COLOR_BRIGHT_GREEN: u8 = 10;
pub const ANSI_COLOR_BRIGHT_YELLOW: u8 = 11;
pub const ANSI_COLOR_BRIGHT_BLUE: u8 = 12;
pub const ANSI_COLOR_BRIGHT_MAGENTA: u8 = 13;
pub const ANSI_COLOR_BRIGHT_CYAN: u8 = 14;
pub const ANSI_COLOR_BRIGHT_WHITE: u8 = 15;

/// Construct a bold foreground 16-color SgrStyle.
pub fn makeBoldFgStyle(color_code: u8): SgrStyle {
    return SgrStyle {
        bold: true,
        dim: false,
        italic: false,
        underline: false,
        inverse: false,
        strikethrough: false,
        fg: SgrColor.ansi16(color_code),
        bg: SgrColor.none(),
    };
}

/// Construct a non-bold foreground 16-color SgrStyle.
pub fn makeFgStyle(color_code: u8): SgrStyle {
    return SgrStyle {
        bold: false,
        dim: false,
        italic: false,
        underline: false,
        inverse: false,
        strikethrough: false,
        fg: SgrColor.ansi16(color_code),
        bg: SgrColor.none(),
    };
}

/// Construct a bold-only SgrStyle with no foreground/background color.
pub fn makeBoldStyle(): SgrStyle {
    return SgrStyle {
        bold: true,
        dim: false,
        italic: false,
        underline: false,
        inverse: false,
        strikethrough: false,
        fg: SgrColor.none(),
        bg: SgrColor.none(),
    };
}

/// Default style for error level (BrightRed + Bold).
pub const DEFAULT_ERROR_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_RED, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for warning level (Yellow + Bold).
pub const DEFAULT_WARNING_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_YELLOW, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for info level (BrightBlue + Bold).
pub const DEFAULT_INFO_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_BLUE, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for note level (BrightGreen + Bold).
pub const DEFAULT_NOTE_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_GREEN, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for help level (BrightCyan + Bold).
pub const DEFAULT_HELP_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_CYAN, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for gutter line numbers (BrightBlue + Bold).
pub const DEFAULT_LINE_NUM_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_BLUE, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for emphasis on primary titles (Bold).
pub const DEFAULT_EMPHASIS_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default plain unstyled text.
pub const DEFAULT_NONE_STYLE: SgrStyle = SgrStyle {
    bold: false,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for context annotations (BrightBlue + Bold).
pub const DEFAULT_CONTEXT_STYLE: SgrStyle = SgrStyle {
    bold: true,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_BLUE, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for patch additions (BrightGreen).
pub const DEFAULT_ADDITION_STYLE: SgrStyle = SgrStyle {
    bold: false,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_GREEN, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Default style for patch removals (BrightRed).
pub const DEFAULT_REMOVAL_STYLE: SgrStyle = SgrStyle {
    bold: false,
    dim: false,
    italic: false,
    underline: false,
    inverse: false,
    strikethrough: false,
    fg: SgrColor { kind: SgrColorKind.ansi16, code: ANSI_COLOR_BRIGHT_RED, r: 0, g: 0, b: 0 },
    bg: SgrColor { kind: SgrColorKind.none, code: 0, r: 0, g: 0, b: 0 },
};

/// Check equality of two SgrStyle instances across all flags and colors.
pub fn stylesEqual(a: SgrStyle, b: SgrStyle): bool {
    return a.bold == b.bold &&
        a.dim == b.dim &&
        a.italic == b.italic &&
        a.underline == b.underline &&
        a.inverse == b.inverse &&
        a.strikethrough == b.strikethrough &&
        a.fg.equals(b.fg) &&
        a.bg.equals(b.bg);
}

/// Append the ANSI SGR opening escape sequence for `style` to `out` (no-op if plain).
pub fn appendStyleOpen(alloc: std.mem.Allocator, out: *std.ArrayList(u8), style: SgrStyle): void! {
    if (style.isPlain()) return;
    let tmp: [64]u8 = undefined;
    const opened = style.formatOpen(&tmp);
    if (seq := opened) {
        try out.appendSlice(alloc, seq);
    }
}

/// Append the ANSI SGR reset escape sequence (`\x1b[0m`) to `out` if `style` is non-plain.
pub fn appendStyleReset(alloc: std.mem.Allocator, out: *std.ArrayList(u8), style: SgrStyle): void! {
    if (style.isPlain()) return;
    try out.appendSlice(alloc, "\x1b[0m");
}

/// Complete stylesheet mapping diagnostic elements to SGR terminal styles.
pub struct Stylesheet {
    pub err_style: SgrStyle,
    pub warning: SgrStyle,
    pub info: SgrStyle,
    pub note: SgrStyle,
    pub help: SgrStyle,
    pub line_num: SgrStyle,
    pub emphasis: SgrStyle,
    pub none: SgrStyle,
    pub context: SgrStyle,
    pub addition: SgrStyle,
    pub removal: SgrStyle,

    /// Create an unstyled plain stylesheet.
    pub static fn plain(): Stylesheet {
        return Stylesheet {
            err_style: DEFAULT_NONE_STYLE,
            warning: DEFAULT_NONE_STYLE,
            info: DEFAULT_NONE_STYLE,
            note: DEFAULT_NONE_STYLE,
            help: DEFAULT_NONE_STYLE,
            line_num: DEFAULT_NONE_STYLE,
            emphasis: DEFAULT_NONE_STYLE,
            none: DEFAULT_NONE_STYLE,
            context: DEFAULT_NONE_STYLE,
            addition: DEFAULT_NONE_STYLE,
            removal: DEFAULT_NONE_STYLE,
        };
    }

    /// Create the default ANSI-colored stylesheet matching `Renderer::styled`.
    pub static fn styled(): Stylesheet {
        return Stylesheet {
            err_style: DEFAULT_ERROR_STYLE,
            warning: DEFAULT_WARNING_STYLE,
            info: DEFAULT_INFO_STYLE,
            note: DEFAULT_NOTE_STYLE,
            help: DEFAULT_HELP_STYLE,
            line_num: DEFAULT_LINE_NUM_STYLE,
            emphasis: DEFAULT_EMPHASIS_STYLE,
            none: DEFAULT_NONE_STYLE,
            context: DEFAULT_CONTEXT_STYLE,
            addition: DEFAULT_ADDITION_STYLE,
            removal: DEFAULT_REMOVAL_STYLE,
        };
    }

    /// Default stylesheet is plain (no ANSI codes).
    pub static fn defaultStylesheet(): Stylesheet {
        return Stylesheet.plain();
    }
}
