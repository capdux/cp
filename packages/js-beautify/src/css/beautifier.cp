// CSS Beautifier for js-beautify
const std = @import("std");
import { isSpace } from "cap:ascii";
import { InputScanner, sliceInList, rtrimAscii, leadingHorizontalWhitespace } from "../core/input_scanner.cp";
import { CssOptions, BraceStyle } from "../core/options.cp";
import { Output } from "../core/output.cp";
import { Directives } from "../core/directives.cp";
import { containsLineBreak, detectFirstLineBreak, normalizeAsciiLineBreaks } from "../javascript/acorn.cp";

const CSS_NESTED_AT_RULES: [6][]const u8 = [
    "page", "font-face", "keyframes", "media", "supports", "document",
];

const CSS_CONDITIONAL_GROUP_RULES: [3][]const u8 = [
    "media", "supports", "document",
];

const CSS_NON_SEMICOLON_NEWLINE_PROPERTIES: [2][]const u8 = [
    "grid-template-areas", "grid-template",
];

const CSS_VAR_DELIM_BYTES: []const u8 = ": ,;{}()[]/='\"";

pub struct CssBeautifier {
    pub source_text: []const u8,
    pub options: CssOptions,
    pub output: Output = undefined,
    pub output_initialized: bool = false,
    pub input: InputScanner = InputScanner.init(""),
    pub directives: Directives = Directives.init("/*", "*/"),
    pub indent_level: isize = 0,
    pub nested_level: isize = 0,
    pub ch: []const u8 = "",

    pub static fn init(source_text: []const u8, options: CssOptions): CssBeautifier {
        const opts = options.normalized();
        return CssBeautifier{
            source_text: source_text,
            options: opts,
            directives: Directives.init("/*", "*/"),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.output_initialized) {
            _.output.deinit(allocator);
            _.output_initialized = false;
        }
    }

    fn eatString(*_, allocator: std.mem.Allocator, end_chars: []const u8): ([]const u8)! {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);

        _.ch = _.input.nextSlice();
        while (_.ch.len > 0) {
            try buf.appendSlice(allocator, _.ch);
            if (std.mem.eql(u8, _.ch, "\\")) {
                const next_s = _.input.nextSlice();
                if (next_s.len > 0) {
                    try buf.appendSlice(allocator, next_s);
                }
            } else if (_.ch.len == 1 and (std.mem.indexOfScalar(u8, end_chars, _.ch[0]) != null or _.ch[0] == '\n')) {
                break;
            }
            _.ch = _.input.nextSlice();
        }
        return try _.output.ownSlice(allocator, try buf.toOwnedSlice(allocator));
    }

    fn eatWhitespace(*_, allocator: std.mem.Allocator, allow_at_least_one_newline: bool): bool! {
        const first_b = _.input.peek0() ?? return false;
        const result = isSpace(first_b);
        let newline_count: usize = 0;

        while (b := _.input.peek0()) {
            if (!isSpace(b)) {
                break;
            }
            _.ch = _.input.nextSlice();
            if (allow_at_least_one_newline and b == '\n') {
                if (newline_count == 0 or newline_count < _.options.base.max_preserve_newlines) {
                    newline_count += 1;
                    * = try _.output.addNewLine(allocator, true);
                }
            }
        }
        return result;
    }

    fn foundNestedPseudoClass(): bool {
        let open_paren: usize = 0;
        let i: isize = 1;
        while (b := _.input.peekByte(i)) {
            if (b == '{') {
                return true;
            } else if (b == '(') {
                open_paren += 1;
            } else if (b == ')') {
                if (open_paren == 0) {
                    return false;
                }
                open_paren -= 1;
            } else if (b == ';' or b == '}') {
                return false;
            }
            i += 1;
        }
        return false;
    }

    fn printString(*_, allocator: std.mem.Allocator, output_string: []const u8)! {
        * = _.output.setIndent(_.indent_level, 0);
        _.output.non_breaking_space = true;
        try _.output.addToken(allocator, output_string);
    }

    fn preserveSingleSpace(*_, is_after_space: bool) {
        if (is_after_space) {
            _.output.space_before_token = true;
        }
    }

    fn indent(*_) {
        _.indent_level += 1;
    }

    fn outdent(*_) {
        if (_.indent_level > 0) {
            _.indent_level -= 1;
        }
    }

    fn concatOwned(*_, allocator: std.mem.Allocator, a: []const u8, b: []const u8): ([]const u8)! {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        try buf.appendSlice(allocator, a);
        try buf.appendSlice(allocator, b);
        return try _.output.ownSlice(allocator, try buf.toOwnedSlice(allocator));
    }

    pub fn beautify(*_, allocator: std.mem.Allocator): ([]u8)! {
        if (_.options.base.disabled) {
            return try allocator.dupe(u8, _.source_text);
        }

        let eol = _.options.base.eol;
        if (std.mem.eql(u8, eol, "auto")) {
            eol = "\n";
            if (_.source_text.len > 0 and containsLineBreak(_.source_text)) {
                eol = detectFirstLineBreak(_.source_text);
            }
        }

        const norm_src = try normalizeAsciiLineBreaks(allocator, _.source_text);
        defer allocator.free(norm_src);

        const base_indent = leadingHorizontalWhitespace(norm_src);
        _.output = try Output.init(allocator, _.options.base, base_indent);
        _.output_initialized = true;

        _.input = InputScanner.init(norm_src);
        _.indent_level = 0;
        _.nested_level = 0;
        _.ch = "";

        let paren_level: usize = 0;
        let inside_rule = false;
        let inside_property_value = false;
        let entering_conditional_group = false;
        let inside_non_nested_at_rule = false;
        let inside_scss_map = false;
        let top_character: []const u8 = "";
        let inside_non_semicolon_values = false;

        while (true) {
            const whitespace = _.input.readAsciiWhitespace();
            const is_after_space = whitespace.len > 0;
            const previous_ch = top_character;

            _.ch = _.input.nextSlice();
            if (std.mem.eql(u8, _.ch, "\\") and _.input.hasNext()) {
                const next_s = _.input.nextSlice();
                _.ch = try _.concatOwned(allocator, _.ch, next_s);
            }
            top_character = _.ch;

            if (_.ch.len == 0) {
                break;
            } else if (std.mem.eql(u8, _.ch, "/") and (_.input.peek0() ?? 0) == '*') {
                * = try _.output.addNewLine(allocator, false);
                _.input.back();

                const comment_start = _.input.position;
                _.input.position += 2;
                * = _.input.readUntilLiteral("*/", true);
                let comment = _.input.input[comment_start.._.input.position];

                const dirs = _.directives.getDirectives(comment);
                if (dirs.has_directives and std.mem.eql(u8, dirs.ignore, "start")) {
                    * = _.directives.readIgnored(&_.input);
                    comment = _.input.input[comment_start.._.input.position];
                }

                try _.printString(allocator, comment);
                * = try _.eatWhitespace(allocator, true);
                * = try _.output.addNewLine(allocator, false);
            } else if (std.mem.eql(u8, _.ch, "/") and (_.input.peek0() ?? 0) == '/') {
                _.output.space_before_token = true;
                _.input.back();
                const cmt_start = _.input.position;
                * = _.input.readUntilNewline();
                try _.printString(allocator, _.input.input[cmt_start.._.input.position]);
                * = try _.eatWhitespace(allocator, true);
            } else if (std.mem.eql(u8, _.ch, "$")) {
                _.preserveSingleSpace(is_after_space);
                try _.printString(allocator, _.ch);

                const variable = _.input.peekUntilAfterAnyByte(CSS_VAR_DELIM_BYTES);
                let has_colon = std.mem.indexOfScalar(u8, variable, ':') != null;
                if (variable.len > 0 and (variable[variable.len - 1] == ' ' or variable[variable.len - 1] == ':')) {
                    const eaten = rtrimAscii(try _.eatString(allocator, ": "));
                    try _.printString(allocator, eaten);
                    _.output.space_before_token = true;
                    has_colon = std.mem.indexOfScalar(u8, eaten, ':') != null;
                }

                if (paren_level == 0 and has_colon) {
                    inside_property_value = true;
                    _.indent();
                }
            } else if (std.mem.eql(u8, _.ch, "@")) {
                _.preserveSingleSpace(is_after_space);
                if ((_.input.peek0() ?? 0) == '{') {
                    const eaten = try _.eatString(allocator, "}");
                    const combined = try _.concatOwned(allocator, _.ch, eaten);
                    try _.printString(allocator, combined);
                } else {
                    try _.printString(allocator, _.ch);
                    const var_or_rule = _.input.peekUntilAfterAnyByte(CSS_VAR_DELIM_BYTES);
                    let has_colon = std.mem.indexOfScalar(u8, var_or_rule, ':') != null;
                    let is_nested_rule = sliceInList(var_or_rule, &CSS_NESTED_AT_RULES);
                    let is_cond_group = sliceInList(var_or_rule, &CSS_CONDITIONAL_GROUP_RULES);
                    if (var_or_rule.len > 0 and (var_or_rule[var_or_rule.len - 1] == ' ' or var_or_rule[var_or_rule.len - 1] == ':')) {
                        const eaten = rtrimAscii(try _.eatString(allocator, ": "));
                        try _.printString(allocator, eaten);
                        _.output.space_before_token = true;
                        has_colon = std.mem.indexOfScalar(u8, eaten, ':') != null;
                        is_nested_rule = sliceInList(eaten, &CSS_NESTED_AT_RULES);
                        is_cond_group = sliceInList(eaten, &CSS_CONDITIONAL_GROUP_RULES);
                    }

                    if (paren_level == 0 and has_colon) {
                        inside_property_value = true;
                        _.indent();
                    } else if (is_nested_rule) {
                        _.nested_level += 1;
                        if (is_cond_group) {
                            entering_conditional_group = true;
                        }
                    } else if (paren_level == 0 and !inside_property_value) {
                        inside_non_nested_at_rule = true;
                    }
                }
            } else if (std.mem.eql(u8, _.ch, "#") and (_.input.peek0() ?? 0) == '{') {
                _.preserveSingleSpace(is_after_space);
                const eaten = try _.eatString(allocator, "}");
                const combined = try _.concatOwned(allocator, _.ch, eaten);
                try _.printString(allocator, combined);
            } else if (std.mem.eql(u8, _.ch, "{")) {
                if (inside_property_value) {
                    inside_property_value = false;
                    _.outdent();
                }
                inside_non_nested_at_rule = false;

                if (entering_conditional_group) {
                    entering_conditional_group = false;
                    inside_rule = _.indent_level >= _.nested_level;
                } else {
                    inside_rule = _.indent_level >= _.nested_level - 1;
                }

                if (_.options.newline_between_rules and inside_rule) {
                    if (prev_line := _.output.previousLine()) {
                        const prev_last = prev_line.item(-1) ?? "";
                        if (!std.mem.eql(u8, prev_last, "{")) {
                            try _.output.ensureEmptyLineAbove(allocator, "/", ",");
                        }
                    }
                }

                _.output.space_before_token = true;
                if (_.options.brace_style == .Expand) {
                    * = try _.output.addNewLine(allocator, false);
                    try _.printString(allocator, _.ch);
                    _.indent();
                    * = _.output.setIndent(_.indent_level, 0);
                } else {
                    if (std.mem.eql(u8, previous_ch, "(")) {
                        _.output.space_before_token = false;
                    } else if (!std.mem.eql(u8, previous_ch, ",")) {
                        _.indent();
                    }
                    try _.printString(allocator, _.ch);
                }

                * = try _.eatWhitespace(allocator, true);
                * = try _.output.addNewLine(allocator, false);
            } else if (std.mem.eql(u8, _.ch, "}")) {
                _.outdent();
                * = try _.output.addNewLine(allocator, false);
                if (std.mem.eql(u8, previous_ch, "{")) {
                    _.output.trim(allocator, true);
                }
                if (inside_property_value) {
                    _.outdent();
                    inside_property_value = false;
                }
                try _.printString(allocator, _.ch);
                inside_rule = false;
                if (_.nested_level > 0) {
                    _.nested_level -= 1;
                }

                * = try _.eatWhitespace(allocator, true);
                * = try _.output.addNewLine(allocator, false);

                if (_.options.newline_between_rules and !_.output.justAddedBlankline()) {
                    if ((_.input.peek0() ?? 0) != '}') {
                        * = try _.output.addNewLine(allocator, true);
                    }
                }
                if ((_.input.peek0() ?? 0) == ')') {
                    _.output.trim(allocator, true);
                    if (_.options.brace_style == .Expand) {
                        * = try _.output.addNewLine(allocator, true);
                    }
                }
            } else if (std.mem.eql(u8, _.ch, ":")) {
                for (prop of CSS_NON_SEMICOLON_NEWLINE_PROPERTIES) {
                    if (_.input.lookBack(prop)) {
                        inside_non_semicolon_values = true;
                        break;
                    }
                }

                if ((inside_rule or entering_conditional_group) and
                    !(_.input.lookBack("&") or _.foundNestedPseudoClass()) and
                    !_.input.lookBack("(") and !inside_non_nested_at_rule and paren_level == 0) {
                    try _.printString(allocator, ":");
                    if (!inside_property_value) {
                        inside_property_value = true;
                        _.output.space_before_token = true;
                        * = try _.eatWhitespace(allocator, true);
                        _.indent();
                    }
                } else {
                    if (_.input.lookBack(" ")) {
                        _.output.space_before_token = true;
                    }
                    if ((_.input.peek0() ?? 0) == ':') {
                        _.ch = _.input.nextSlice();
                        try _.printString(allocator, "::");
                    } else {
                        try _.printString(allocator, ":");
                    }
                }
            } else if (std.mem.eql(u8, _.ch, "\"") or std.mem.eql(u8, _.ch, "'")) {
                const preserve_quote_space = std.mem.eql(u8, previous_ch, "\"") or std.mem.eql(u8, previous_ch, "'");
                _.preserveSingleSpace(preserve_quote_space or is_after_space);
                const quote = _.ch;
                const eaten = try _.eatString(allocator, quote);
                const combined = try _.concatOwned(allocator, quote, eaten);
                try _.printString(allocator, combined);
                * = try _.eatWhitespace(allocator, true);
            } else if (std.mem.eql(u8, _.ch, ";")) {
                inside_non_semicolon_values = false;
                if (paren_level == 0) {
                    if (inside_property_value) {
                        _.outdent();
                        inside_property_value = false;
                    }
                    inside_non_nested_at_rule = false;
                    try _.printString(allocator, _.ch);
                    * = try _.eatWhitespace(allocator, true);
                    if ((_.input.peek0() ?? 0) != '/') {
                        * = try _.output.addNewLine(allocator, false);
                    }
                } else {
                    try _.printString(allocator, _.ch);
                    * = try _.eatWhitespace(allocator, true);
                    _.output.space_before_token = true;
                }
            } else if (std.mem.eql(u8, _.ch, "(")) {
                if (_.input.lookBack("url")) {
                    try _.printString(allocator, _.ch);
                    * = try _.eatWhitespace(allocator, false);
                    paren_level += 1;
                    _.indent();
                    _.ch = _.input.nextSlice();
                    if (std.mem.eql(u8, _.ch, ")") or std.mem.eql(u8, _.ch, "\"") or std.mem.eql(u8, _.ch, "'")) {
                        _.input.back();
                    } else if (_.ch.len > 0) {
                        const first_c = _.ch;
                        const eaten = try _.eatString(allocator, ")");
                        const combined = try _.concatOwned(allocator, first_c, eaten);
                        try _.printString(allocator, combined);
                        if (paren_level > 0) {
                            paren_level -= 1;
                            _.outdent();
                        }
                    }
                } else {
                    const space_needed = _.input.lookBack("with");
                    _.preserveSingleSpace(is_after_space or space_needed);
                    try _.printString(allocator, _.ch);

                    if (inside_property_value and std.mem.eql(u8, previous_ch, "$") and _.options.selector_separator_newline) {
                        * = try _.output.addNewLine(allocator, false);
                        inside_scss_map = true;
                    } else {
                        * = try _.eatWhitespace(allocator, false);
                        paren_level += 1;
                        _.indent();
                    }
                }
            } else if (std.mem.eql(u8, _.ch, ")")) {
                if (paren_level > 0) {
                    paren_level -= 1;
                    _.outdent();
                }
                if (inside_scss_map and (_.input.peek0() ?? 0) == ';' and _.options.selector_separator_newline) {
                    inside_scss_map = false;
                    _.outdent();
                    * = try _.output.addNewLine(allocator, false);
                }
                try _.printString(allocator, _.ch);
            } else if (std.mem.eql(u8, _.ch, ",")) {
                try _.printString(allocator, _.ch);
                * = try _.eatWhitespace(allocator, true);
                if (_.options.selector_separator_newline and (!inside_property_value or inside_scss_map) and paren_level == 0 and !inside_non_nested_at_rule) {
                    * = try _.output.addNewLine(allocator, false);
                } else {
                    _.output.space_before_token = true;
                }
            } else if ((std.mem.eql(u8, _.ch, ">") or std.mem.eql(u8, _.ch, "+") or std.mem.eql(u8, _.ch, "~")) and
                !inside_property_value and paren_level == 0) {
                if (_.options.space_around_combinator) {
                    _.output.space_before_token = true;
                    try _.printString(allocator, _.ch);
                    _.output.space_before_token = true;
                } else {
                    try _.printString(allocator, _.ch);
                    * = try _.eatWhitespace(allocator, false);
                    if (_.ch.len == 1 and isSpace(_.ch[0])) {
                        _.ch = "";
                    }
                }
            } else if (std.mem.eql(u8, _.ch, "]")) {
                try _.printString(allocator, _.ch);
            } else if (std.mem.eql(u8, _.ch, "[")) {
                _.preserveSingleSpace(is_after_space);
                try _.printString(allocator, _.ch);
            } else if (std.mem.eql(u8, _.ch, "=")) {
                * = try _.eatWhitespace(allocator, false);
                try _.printString(allocator, "=");
                if (_.ch.len == 1 and isSpace(_.ch[0])) {
                    _.ch = "";
                }
            } else if (std.mem.eql(u8, _.ch, "!") and !_.input.lookBack("\\")) {
                _.output.space_before_token = true;
                try _.printString(allocator, _.ch);
            } else {
                const preserve_after_space = std.mem.eql(u8, previous_ch, "\"") or std.mem.eql(u8, previous_ch, "'");
                _.preserveSingleSpace(preserve_after_space or is_after_space);
                try _.printString(allocator, _.ch);

                if (!_.output.justAddedNewline() and (_.input.peek0() ?? 0) == '\n' and inside_non_semicolon_values) {
                    * = try _.output.addNewLine(allocator, false);
                }
            }
        }

        return try _.output.getCode(allocator, eol);
    }
}

pub fn cssBeautify(allocator: std.mem.Allocator, source_text: []const u8, options: CssOptions): ([]u8)! {
    let b = CssBeautifier.init(source_text, options);
    defer b.deinit(allocator);
    return try b.beautify(allocator);
}

pub fn defaultCssOptions(): CssOptions {
    return CssOptions.default();
}
