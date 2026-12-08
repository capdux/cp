// Core, JS, CSS, and HTML Options for js-beautify
const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { sliceInListIgnoreCase } from "./input_scanner.cp";

pub enum BraceStyle {
    Collapse,
    Expand,
    EndExpand,
    None,
}

pub enum OperatorPosition {
    BeforeNewline,
    AfterNewline,
    PreserveNewline,
}

pub enum WrapAttributes {
    Auto,
    Force,
    ForceAligned,
    ForceExpandMultiline,
    AlignedMultiple,
    Preserve,
    PreserveAligned,
}

pub enum IndentScripts {
    Normal,
    Keep,
    Separate,
}

pub struct TemplatingConfig {
    pub auto_mode: bool = true,
    pub none_mode: bool = false,
    pub angular: bool = false,
    pub django: bool = false,
    pub erb: bool = false,
    pub handlebars: bool = false,
    pub php: bool = false,
    pub smarty: bool = false,

    pub static fn auto(): TemplatingConfig {
        return TemplatingConfig{ auto_mode: true };
    }

    pub static fn none(): TemplatingConfig {
        return TemplatingConfig{ auto_mode: false, none_mode: true };
    }

    pub static fn htmlAuto(): TemplatingConfig {
        return TemplatingConfig{
            auto_mode: false,
            none_mode: false,
            angular: false,
            django: true,
            erb: true,
            handlebars: true,
            php: true,
            smarty: false,
        };
    }

    pub fn isEnabled(lang: []const u8): bool {
        if (_.none_mode) {
            return false;
        }
        if (std.mem.eql(u8, lang, "angular")) return _.angular;
        if (std.mem.eql(u8, lang, "django")) return _.django;
        if (std.mem.eql(u8, lang, "erb")) return _.erb;
        if (std.mem.eql(u8, lang, "handlebars")) return _.handlebars;
        if (std.mem.eql(u8, lang, "php")) return _.php;
        if (std.mem.eql(u8, lang, "smarty")) return _.smarty;
        return false;
    }

    pub static fn fromList(langs: []const []const u8): TemplatingConfig {
        let cfg = TemplatingConfig{ auto_mode: false, none_mode: false };
        if (langs.len == 0) {
            cfg.auto_mode = true;
            return cfg;
        }
        for (l of langs) {
            if (std.mem.eql(u8, l, "auto")) {
                cfg.auto_mode = true;
            } else if (std.mem.eql(u8, l, "none")) {
                cfg.none_mode = true;
            } else if (std.mem.eql(u8, l, "angular")) {
                cfg.angular = true;
            } else if (std.mem.eql(u8, l, "django")) {
                cfg.django = true;
            } else if (std.mem.eql(u8, l, "erb")) {
                cfg.erb = true;
            } else if (std.mem.eql(u8, l, "handlebars")) {
                cfg.handlebars = true;
            } else if (std.mem.eql(u8, l, "php")) {
                cfg.php = true;
            } else if (std.mem.eql(u8, l, "smarty")) {
                cfg.smarty = true;
            }
        }
        return cfg;
    }
}

pub struct BaseOptions {
    pub disabled: bool = false,
    pub eol: []const u8 = "auto",
    pub end_with_newline: bool = false,
    pub indent_size: usize = 4,
    pub indent_char: []const u8 = " ",
    pub indent_level: usize = 0,
    pub preserve_newlines: bool = true,
    pub max_preserve_newlines: usize = 32786,
    pub indent_with_tabs: bool = false,
    pub wrap_line_length: usize = 0,
    pub indent_empty_lines: bool = false,
    pub templating: TemplatingConfig = TemplatingConfig.auto(),

    pub fn normalize(*_) {
        if (!_.preserve_newlines) {
            _.max_preserve_newlines = 0;
        }
        if (std.mem.eql(u8, _.indent_char, "\t")) {
            _.indent_with_tabs = true;
        }
        if (_.indent_with_tabs) {
            _.indent_char = "\t";
            if (_.indent_size == 1) {
                _.indent_size = 4;
            }
        }
    }

    pub fn normalized(): BaseOptions {
        let copy = BaseOptions{
            disabled: _.disabled,
            eol: _.eol,
            end_with_newline: _.end_with_newline,
            indent_size: _.indent_size,
            indent_char: _.indent_char,
            indent_level: _.indent_level,
            preserve_newlines: _.preserve_newlines,
            max_preserve_newlines: _.max_preserve_newlines,
            indent_with_tabs: _.indent_with_tabs,
            wrap_line_length: _.wrap_line_length,
            indent_empty_lines: _.indent_empty_lines,
            templating: _.templating,
        };
        copy.normalize();
        return copy;
    }
}

pub struct JsOptions {
    pub base: BaseOptions = BaseOptions{},
    pub brace_style: BraceStyle = .Collapse,
    pub brace_preserve_inline: bool = false,
    pub unindent_chained_methods: bool = false,
    pub break_chained_methods: bool = false,
    pub space_in_paren: bool = false,
    pub space_in_empty_paren: bool = false,
    pub jslint_happy: bool = false,
    pub space_after_anon_function: bool = false,
    pub space_after_named_function: bool = false,
    pub keep_array_indentation: bool = false,
    pub space_before_conditional: bool = true,
    pub unescape_strings: bool = false,
    pub e4x: bool = false,
    pub comma_first: bool = false,
    pub operator_position: OperatorPosition = .BeforeNewline,
    pub test_output_raw: bool = false,

    pub static fn default(): JsOptions {
        let opts = JsOptions{};
        opts.normalize();
        return opts;
    }

    pub fn normalize(*_) {
        _.base.normalize();
        if (_.jslint_happy) {
            _.space_after_anon_function = true;
        }
    }

    pub fn normalized(): JsOptions {
        let copy = JsOptions{
            base: _.base.normalized(),
            brace_style: _.brace_style,
            brace_preserve_inline: _.brace_preserve_inline,
            unindent_chained_methods: _.unindent_chained_methods,
            break_chained_methods: _.break_chained_methods,
            space_in_paren: _.space_in_paren,
            space_in_empty_paren: _.space_in_empty_paren,
            jslint_happy: _.jslint_happy,
            space_after_anon_function: _.space_after_anon_function,
            space_after_named_function: _.space_after_named_function,
            keep_array_indentation: _.keep_array_indentation,
            space_before_conditional: _.space_before_conditional,
            unescape_strings: _.unescape_strings,
            e4x: _.e4x,
            comma_first: _.comma_first,
            operator_position: _.operator_position,
            test_output_raw: _.test_output_raw,
        };
        copy.normalize();
        return copy;
    }

    pub fn setBraceStyleString(*_, raw: []const u8) {
        if (std.mem.eql(u8, raw, "expand-strict")) {
            _.brace_style = .Expand;
            _.brace_preserve_inline = false;
            return;
        }
        if (std.mem.eql(u8, raw, "collapse-preserve-inline")) {
            _.brace_style = .Collapse;
            _.brace_preserve_inline = true;
            return;
        }
        _.brace_preserve_inline = false;
        _.brace_style = .Collapse;
        let it = std.mem.splitAny(u8, raw, ", ");
        while (part := it.next()) {
            if (part.len == 0) {
                continue;
            }
            if (std.mem.eql(u8, part, "preserve-inline")) {
                _.brace_preserve_inline = true;
            } else if (std.mem.eql(u8, part, "collapse")) {
                _.brace_style = .Collapse;
            } else if (std.mem.eql(u8, part, "expand")) {
                _.brace_style = .Expand;
            } else if (std.mem.eql(u8, part, "end-expand")) {
                _.brace_style = .EndExpand;
            } else if (std.mem.eql(u8, part, "none")) {
                _.brace_style = .None;
            }
        }
    }

    pub fn setOperatorPositionString(*_, raw: []const u8) {
        if (std.mem.eql(u8, raw, "after-newline")) {
            _.operator_position = .AfterNewline;
        } else if (std.mem.eql(u8, raw, "preserve-newline")) {
            _.operator_position = .PreserveNewline;
        } else {
            _.operator_position = .BeforeNewline;
        }
    }
}

pub struct CssOptions {
    pub base: BaseOptions = BaseOptions{},
    pub selector_separator_newline: bool = true,
    pub newline_between_rules: bool = true,
    pub space_around_selector_separator: bool = false,
    pub space_around_combinator: bool = false,
    pub brace_style: BraceStyle = .Collapse,

    pub static fn default(): CssOptions {
        let opts = CssOptions{};
        opts.normalize();
        return opts;
    }

    pub fn normalize(*_) {
        _.base.normalize();
        if (_.space_around_selector_separator) {
            _.space_around_combinator = true;
        }
        if (_.brace_style != .Expand) {
            _.brace_style = .Collapse;
        }
    }

    pub fn normalized(): CssOptions {
        let copy = CssOptions{
            base: _.base.normalized(),
            selector_separator_newline: _.selector_separator_newline,
            newline_between_rules: _.newline_between_rules,
            space_around_selector_separator: _.space_around_selector_separator,
            space_around_combinator: _.space_around_combinator,
            brace_style: _.brace_style,
        };
        copy.normalize();
        return copy;
    }
}

pub const DEFAULT_HTML_EXTRA_LINERS: [3][]const u8 = [
    "head", "body", "/html",
];

pub const DEFAULT_HTML_INLINE_TAGS: [51][]const u8 = [
    "a", "abbr", "area", "audio", "b", "bdi", "bdo", "br", "button", "canvas", "cite",
    "code", "data", "datalist", "del", "dfn", "em", "embed", "i", "iframe", "img",
    "input", "ins", "kbd", "keygen", "label", "map", "mark", "math", "meter", "noscript",
    "object", "output", "progress", "q", "ruby", "s", "samp", "select", "small",
    "span", "strong", "sub", "sup", "svg", "template", "textarea", "time", "u", "var",
    "video",
];

pub const DEFAULT_HTML_INLINE_EXTRA: [6][]const u8 = [
    "wbr", "text", "acronym", "big", "strike", "tt",
];

pub const DEFAULT_HTML_VOID_ELEMENTS: [20][]const u8 = [
    "area", "base", "br", "col", "embed", "hr", "img", "input", "keygen",
    "link", "menuitem", "meta", "param", "source", "track", "wbr",
    "!doctype", "?xml", "basefont", "isindex",
];

pub const DEFAULT_HTML_CONTENT_UNFORMATTED: [2][]const u8 = [
    "pre", "textarea",
];

pub const DEFAULT_HTML_UNFORMATTED: [0][]const u8 = [];

pub struct HtmlOptions {
    pub base: BaseOptions = BaseOptions{},
    pub indent_inner_html: bool = false,
    pub indent_body_inner_html: bool = true,
    pub indent_head_inner_html: bool = true,
    pub indent_handlebars: bool = true,
    pub wrap_attributes: WrapAttributes = .Auto,
    pub wrap_attributes_min_attrs: usize = 2,
    pub wrap_attributes_indent_size: usize = 0,
    pub has_wrap_attributes_indent_size: bool = false,
    pub extra_liners: []const []const u8 = &DEFAULT_HTML_EXTRA_LINERS,
    pub inline_tags: []const []const u8 = &DEFAULT_HTML_INLINE_TAGS,
    pub use_default_inline_extra: bool = true,
    pub inline_custom_elements: bool = true,
    pub void_elements: []const []const u8 = &DEFAULT_HTML_VOID_ELEMENTS,
    pub unformatted: []const []const u8 = &DEFAULT_HTML_UNFORMATTED,
    pub content_unformatted: []const []const u8 = &DEFAULT_HTML_CONTENT_UNFORMATTED,
    pub unformatted_content_delimiter: []const u8 = "",
    pub indent_scripts: IndentScripts = .Normal,
    pub js: JsOptions = JsOptions{},
    pub css: CssOptions = CssOptions{},

    pub static fn default(): HtmlOptions {
        let opts = HtmlOptions{};
        opts.normalize();
        return opts;
    }

    pub fn normalize(*_) {
        _.base.normalize();
        if (_.base.templating.auto_mode) {
            _.base.templating = TemplatingConfig.htmlAuto();
        }
        if (!_.has_wrap_attributes_indent_size) {
            _.wrap_attributes_indent_size = _.base.indent_size;
        }
        _.js.base.indent_size = _.base.indent_size;
        _.js.base.indent_char = _.base.indent_char;
        _.js.base.indent_with_tabs = _.base.indent_with_tabs;
        _.js.base.preserve_newlines = _.base.preserve_newlines;
        _.js.base.max_preserve_newlines = _.base.max_preserve_newlines;
        _.js.base.wrap_line_length = _.base.wrap_line_length;
        _.js.base.indent_empty_lines = _.base.indent_empty_lines;
        _.js.base.templating = _.base.templating;
        _.js.base.eol = "\n";
        _.js.normalize();

        _.css.base.indent_size = _.base.indent_size;
        _.css.base.indent_char = _.base.indent_char;
        _.css.base.indent_with_tabs = _.base.indent_with_tabs;
        _.css.base.preserve_newlines = _.base.preserve_newlines;
        _.css.base.max_preserve_newlines = _.base.max_preserve_newlines;
        _.css.base.wrap_line_length = _.base.wrap_line_length;
        _.css.base.indent_empty_lines = _.base.indent_empty_lines;
        _.css.base.templating = _.base.templating;
        _.css.base.eol = "\n";
        _.css.normalize();
    }

    pub fn normalized(): HtmlOptions {
        let copy = HtmlOptions{
            base: _.base.normalized(),
            indent_inner_html: _.indent_inner_html,
            indent_body_inner_html: _.indent_body_inner_html,
            indent_head_inner_html: _.indent_head_inner_html,
            indent_handlebars: _.indent_handlebars,
            wrap_attributes: _.wrap_attributes,
            wrap_attributes_min_attrs: _.wrap_attributes_min_attrs,
            wrap_attributes_indent_size: _.wrap_attributes_indent_size,
            has_wrap_attributes_indent_size: _.has_wrap_attributes_indent_size,
            extra_liners: _.extra_liners,
            inline_tags: _.inline_tags,
            use_default_inline_extra: _.use_default_inline_extra,
            inline_custom_elements: _.inline_custom_elements,
            void_elements: _.void_elements,
            unformatted: _.unformatted,
            content_unformatted: _.content_unformatted,
            unformatted_content_delimiter: _.unformatted_content_delimiter,
            indent_scripts: _.indent_scripts,
            js: _.js.normalized(),
            css: _.css.normalized(),
        };
        copy.normalize();
        return copy;
    }

    pub fn isInlineTag(tag_name: []const u8): bool {
        if (sliceInListIgnoreCase(tag_name, _.inline_tags)) {
            return true;
        }
        if (_.use_default_inline_extra and sliceInListIgnoreCase(tag_name, &DEFAULT_HTML_INLINE_EXTRA)) {
            return true;
        }
        if (_.inline_custom_elements and std.mem.indexOfScalar(u8, tag_name, '-') != null) {
            return true;
        }
        return false;
    }

    pub fn isVoidElement(tag_check: []const u8): bool {
        return sliceInListIgnoreCase(tag_check, _.void_elements);
    }

    pub fn isUnformatted(tag_check: []const u8): bool {
        return sliceInListIgnoreCase(tag_check, _.unformatted);
    }

    pub fn isContentUnformatted(tag_check: []const u8): bool {
        return sliceInListIgnoreCase(tag_check, _.content_unformatted);
    }

    pub fn isExtraLiner(tag_check: []const u8): bool {
        return sliceInListIgnoreCase(tag_check, _.extra_liners);
    }

    pub fn setWrapAttributesString(*_, raw: []const u8) {
        if (std.mem.eql(u8, raw, "force")) {
            _.wrap_attributes = .Force;
        } else if (std.mem.eql(u8, raw, "force-aligned")) {
            _.wrap_attributes = .ForceAligned;
        } else if (std.mem.eql(u8, raw, "force-expand-multiline")) {
            _.wrap_attributes = .ForceExpandMultiline;
        } else if (std.mem.eql(u8, raw, "aligned-multiple")) {
            _.wrap_attributes = .AlignedMultiple;
        } else if (std.mem.eql(u8, raw, "preserve")) {
            _.wrap_attributes = .Preserve;
        } else if (std.mem.eql(u8, raw, "preserve-aligned")) {
            _.wrap_attributes = .PreserveAligned;
        } else {
            _.wrap_attributes = .Auto;
        }
    }

    pub fn setIndentScriptsString(*_, raw: []const u8) {
        if (std.mem.eql(u8, raw, "keep")) {
            _.indent_scripts = .Keep;
        } else if (std.mem.eql(u8, raw, "separate")) {
            _.indent_scripts = .Separate;
        } else {
            _.indent_scripts = .Normal;
        }
    }
}

pub fn eqIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    return eqIgnoreCase(a, b);
}
