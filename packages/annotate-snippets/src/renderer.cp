// Public `Renderer` struct, `DEFAULT_TERM_WIDTH`, and builder API.
// Ported 1:1 from annotate-snippets/src/renderer/mod.rs.

const std = @import("std");
import { SgrStyle } from "cap:ansi";
import { Stylesheet } from "./stylesheet.cp";
import { Report } from "./snippet.cp";
import { DecorStyle } from "./graphics_types.cp";
import { RenderConfig } from "./graphics_draw.cp";
import { render as renderGraphics } from "./graphics.cp";
import { renderNoGraphics } from "./no_graphics.cp";

/// Default terminal width used for horizontal line windowing (140 columns).
pub const DEFAULT_TERM_WIDTH: usize = 140;

/// The diagnostic `Renderer` for formatting a `Report`.
///
/// Supports plain and ANSI-styled output, ASCII and Unicode box-drawing decor,
/// configurable terminal width, anonymized line numbers, short-message mode,
/// and text-only `no_graphics` accessibility mode.
pub struct Renderer {
    pub config: RenderConfig,

    /// Construct a `Renderer` with no ANSI terminal styling and ASCII decor.
    pub static fn plain(): Renderer {
        return Renderer {
            config: RenderConfig {
                anonymized_origin_line_numbers: false,
                anonymized_snippet_line_numbers: false,
                term_width: DEFAULT_TERM_WIDTH,
                decor_style: DecorStyle.Ascii,
                stylesheet: Stylesheet.plain(),
                hyperlink: false,
                short_message: false,
                no_graphics: false,
            },
        };
    }

    /// Construct a `Renderer` with default ANSI terminal styling and hyperlinks enabled.
    pub static fn styled(): Renderer {
        return Renderer {
            config: RenderConfig {
                anonymized_origin_line_numbers: false,
                anonymized_snippet_line_numbers: false,
                term_width: DEFAULT_TERM_WIDTH,
                decor_style: DecorStyle.Ascii,
                stylesheet: Stylesheet.styled(),
                hyperlink: true,
                short_message: false,
                no_graphics: false,
            },
        };
    }

    /// Enable or disable text-only `no_graphics` rendering mode.
    pub fn noGraphics(yes: bool): Renderer {
        let res = Renderer { config: _.config };
        res.config.no_graphics = yes;
        return res;
    }

    /// Enable or disable abbreviated single-line `short_message` mode.
    pub fn shortMessage(yes: bool): Renderer {
        let res = Renderer { config: _.config };
        res.config.short_message = yes;
        return res;
    }

    /// Set the target terminal width for snippet horizontal windowing.
    pub fn termWidth(width: usize): Renderer {
        let res = Renderer { config: _.config };
        res.config.term_width = width;
        return res;
    }

    /// Set the decor character set (`DecorStyle.Ascii` or `DecorStyle.Unicode`).
    pub fn decorStyle(style: DecorStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.decor_style = style;
        return res;
    }

    /// Anonymize snippet gutter line numbers (replaces digits with `LL`).
    pub fn anonymizedSnippetLineNumbers(yes: bool): Renderer {
        let res = Renderer { config: _.config };
        res.config.anonymized_snippet_line_numbers = yes;
        return res;
    }

    /// Alias for `anonymizedSnippetLineNumbers` (deprecated upstream, kept for compatibility).
    pub fn anonymizedLineNumbers(yes: bool): Renderer {
        let res = Renderer { config: _.config };
        res.config.anonymized_snippet_line_numbers = yes;
        return res;
    }

    /// Anonymize origin header line numbers (replaces digits with `LL`).
    pub fn anonymizedOriginLineNumbers(yes: bool): Renderer {
        let res = Renderer { config: _.config };
        res.config.anonymized_origin_line_numbers = yes;
        return res;
    }

    /// Override whether OSC 8 hyperlinks are emitted for diagnostic IDs with URLs.
    pub fn hyperlink(yes: bool): Renderer {
        let res = Renderer { config: _.config };
        res.config.hyperlink = yes;
        return res;
    }

    /// Override the SGR style for `Level.ERROR`.
    pub fn errStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.err_style = style;
        return res;
    }

    /// Override the SGR style for `Level.WARNING`.
    pub fn warningStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.warning = style;
        return res;
    }

    /// Override the SGR style for `Level.INFO`.
    pub fn infoStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.info = style;
        return res;
    }

    /// Override the SGR style for `Level.NOTE`.
    pub fn noteStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.note = style;
        return res;
    }

    /// Override the SGR style for `Level.HELP`.
    pub fn helpStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.help = style;
        return res;
    }

    /// Override the SGR style for gutter line numbers.
    pub fn lineNumStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.line_num = style;
        return res;
    }

    /// Override the SGR style for primary title emphasis.
    pub fn emphasisStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.emphasis = style;
        return res;
    }

    /// Override the SGR style for `AnnotationKind.Context` underlines and labels.
    pub fn contextStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.context = style;
        return res;
    }

    /// Override the SGR style for `Patch` additions.
    pub fn additionStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.addition = style;
        return res;
    }

    /// Override the SGR style for `Patch` removals.
    pub fn removalStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.removal = style;
        return res;
    }

    /// Override the SGR style for unstyled text.
    pub fn noneStyle(style: SgrStyle): Renderer {
        let res = Renderer { config: _.config };
        res.config.stylesheet.none = style;
        return res;
    }

    /// Render a diagnostic `Report` into a newly allocated UTF-8 byte slice owned by `alloc`.
    pub fn render(alloc: std.mem.Allocator, groups: Report): []u8! {
        if (_.config.no_graphics) {
            return renderNoGraphics(
                alloc,
                _.config.stylesheet,
                _.config.hyperlink,
                _.config.anonymized_origin_line_numbers,
                groups,
            );
        }
        return renderGraphics(alloc, _.config, groups);
    }
}
