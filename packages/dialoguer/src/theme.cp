// Theme system (`Theme`, `SimpleTheme`, `ColorfulTheme`) and `TermThemeRenderer`
// Ported from crates.io/dialoguer@0.12.1 (src/theme/{mod,simple,colorful,render}.rs)

const std = @import("std");
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { SkimMatcher } from "./fuzzy.cp";
import {
    AnsiColor,
    AnsiStyle,
    StyledText,
    Term,
    measureTextWidth,
    writeStyledChar,
    writeStyledSlice,
} from "./term.cp";

/// Page counter tuple `(current_page_1based, total_pages)` rendered beside paged prompts.
pub struct PagingInfo {
    current_page: usize,
    total_pages: usize,
}

/// The default monochrome theme (mirrors `dialoguer::theme::SimpleTheme`).
pub struct SimpleTheme {
    pub static fn new(): SimpleTheme {
        return SimpleTheme{};
    }

    pub fn formatPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try out.appendSlice(alloc, prompt);
        try out.append(alloc, ':');
    }

    pub fn formatError(alloc: std.mem.Allocator, out: *std.ArrayList(u8), err: []const u8): !void {
        try out.appendSlice(alloc, "error: ");
        try out.appendSlice(alloc, err);
    }

    pub fn formatConfirmPrompt(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        default_val: bool?,
    ): !void {
        if (prompt.len > 0) {
            try out.appendSlice(alloc, prompt);
            try out.append(alloc, ' ');
        }
        if (d := default_val) {
            if (d) {
                try out.appendSlice(alloc, "[Y/n] ");
            } else {
                try out.appendSlice(alloc, "[y/N] ");
            }
        } else {
            try out.appendSlice(alloc, "[y/n] ");
        }
    }

    pub fn formatConfirmPromptNoHint(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
    ): !void {
        if (prompt.len > 0) {
            try out.appendSlice(alloc, prompt);
            try out.append(alloc, ' ');
        }
    }

    pub fn formatConfirmPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        selection: bool?,
    ): !void {
        if (sel := selection) {
            const word: []const u8 = if (sel) "yes" else "no";
            if (prompt.len == 0) {
                try out.appendSlice(alloc, word);
            } else {
                try out.appendSlice(alloc, prompt);
                try out.append(alloc, ' ');
                try out.appendSlice(alloc, word);
            }
        } else {
            if (prompt.len > 0) {
                try out.appendSlice(alloc, prompt);
            }
        }
    }

    pub fn formatInputPrompt(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        default_val: ([]const u8)?,
    ): !void {
        if (d := default_val) {
            if (prompt.len == 0) {
                try out.append(alloc, '[');
                try out.appendSlice(alloc, d);
                try out.appendSlice(alloc, "]: ");
            } else {
                try out.appendSlice(alloc, prompt);
                try out.appendSlice(alloc, " [");
                try out.appendSlice(alloc, d);
                try out.appendSlice(alloc, "]: ");
            }
        } else {
            try out.appendSlice(alloc, prompt);
            try out.appendSlice(alloc, ": ");
        }
    }

    pub fn formatInputPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        sel: []const u8,
    ): !void {
        try out.appendSlice(alloc, prompt);
        try out.appendSlice(alloc, ": ");
        try out.appendSlice(alloc, sel);
    }

    pub fn formatPasswordPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatInputPrompt(alloc, out, prompt, null);
    }
    pub fn formatPasswordPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatInputPromptSelection(alloc, out, prompt, "[hidden]");
    }
    pub fn formatSelectPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatPrompt(alloc, out, prompt);
    }
    pub fn formatSelectPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, sel: []const u8): !void {
        try _.formatInputPromptSelection(alloc, out, prompt, sel);
    }
    pub fn formatMultiSelectPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatPrompt(alloc, out, prompt);
    }
    pub fn formatSortPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatPrompt(alloc, out, prompt);
    }

    pub fn formatMultiSelectPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        selections: []const []const u8,
    ): !void {
        try out.appendSlice(alloc, prompt);
        try out.appendSlice(alloc, ": ");
        for (idx of 0..selections.len) {
            if (idx > 0) {
                try out.appendSlice(alloc, ", ");
            }
            try out.appendSlice(alloc, selections[idx]);
        }
    }

    pub fn formatSortPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        selections: []const []const u8,
    ): !void {
        try _.formatMultiSelectPromptSelection(alloc, out, prompt, selections);
    }

    pub fn formatSelectPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        active: bool,
    ): !void {
        try out.appendSlice(alloc, if (active) "> " else "  ");
        try out.appendSlice(alloc, text);
    }

    pub fn formatMultiSelectPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        checked: bool,
        active: bool,
    ): !void {
        const prefix: []const u8 = if (checked && active)
            "> [x] "
        else if (checked && !active)
            "  [x] "
        else if (!checked && active)
            "> [ ] "
        else
            "  [ ] ";
        try out.appendSlice(alloc, prefix);
        try out.appendSlice(alloc, text);
    }

    pub fn formatSortPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        picked: bool,
        active: bool,
    ): !void {
        const prefix: []const u8 = if (picked && active)
            "> [x] "
        else if (!picked && active)
            "> [ ] "
        else
            "  [ ] ";
        try out.appendSlice(alloc, prefix);
        try out.appendSlice(alloc, text);
    }

    pub fn formatFuzzySelectPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        active: bool,
        highlight_matches: bool,
        matcher: SkimMatcher,
        search_term: []const u8,
    ): !void {
        try out.appendSlice(alloc, if (active) "> " else "  ");

        if (highlight_matches && search_term.len > 0) {
            let match_opt = try matcher.fuzzyIndices(alloc, text, search_term);
            if (match_res := match_opt) {
                let owned = match_res;
                defer owned.deinit(alloc);
                const bold_style = AnsiStyle{ bold: true };
                let byte_i: usize = 0;
                let char_idx: usize = 0;
                while (byte_i < text.len) {
                    const d = decodeCodepoint(text, byte_i);
                    const step = if (d.len > 0) d.len else 1;
                    const slice = text[byte_i .. byte_i + step];
                    if (owned.containsIndex(char_idx)) {
                        try writeStyledSlice(alloc, out, bold_style, slice);
                    } else {
                        try out.appendSlice(alloc, slice);
                    }
                    byte_i += step;
                    char_idx += 1;
                }
                return;
            }
        }

        try out.appendSlice(alloc, text);
    }

    pub fn formatFuzzySelectPrompt(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        search_term: []const u8,
        bytes_pos: usize,
    ): !void {
        if (prompt.len > 0) {
            try out.appendSlice(alloc, prompt);
            try out.append(alloc, ' ');
        }
        const split_pos = if (bytes_pos <= search_term.len) bytes_pos else search_term.len;
        try out.appendSlice(alloc, search_term[0..split_pos]);
        try out.append(alloc, '|');
        try out.appendSlice(alloc, search_term[split_pos..search_term.len]);
    }
}

/// A colorful ANSI theme (mirrors `dialoguer::theme::ColorfulTheme`).
pub struct ColorfulTheme {
    defaults_style: AnsiStyle,
    prompt_style: AnsiStyle,
    prompt_prefix: StyledText,
    prompt_suffix: StyledText,
    success_prefix: StyledText,
    success_suffix: StyledText,
    error_prefix: StyledText,
    error_style: AnsiStyle,
    hint_style: AnsiStyle,
    values_style: AnsiStyle,
    active_item_style: AnsiStyle,
    inactive_item_style: AnsiStyle,
    active_item_prefix: StyledText,
    inactive_item_prefix: StyledText,
    checked_item_prefix: StyledText,
    unchecked_item_prefix: StyledText,
    picked_item_prefix: StyledText,
    unpicked_item_prefix: StyledText,
    fuzzy_cursor_style: AnsiStyle,
    fuzzy_match_highlight_style: AnsiStyle,

    pub static fn default(): ColorfulTheme {
        return ColorfulTheme{
            defaults_style: AnsiStyle{ fg: .cyan },
            prompt_style: AnsiStyle{ bold: true },
            prompt_prefix: StyledText.styled("?", AnsiStyle{ fg: .yellow }),
            prompt_suffix: StyledText.styled("›", AnsiStyle{ fg: .bright_black }),
            success_prefix: StyledText.styled("✔", AnsiStyle{ fg: .green }),
            success_suffix: StyledText.styled("·", AnsiStyle{ fg: .bright_black }),
            error_prefix: StyledText.styled("✘", AnsiStyle{ fg: .red }),
            error_style: AnsiStyle{ fg: .red },
            hint_style: AnsiStyle{ fg: .bright_black },
            values_style: AnsiStyle{ fg: .green },
            active_item_style: AnsiStyle{ fg: .cyan },
            inactive_item_style: AnsiStyle{},
            active_item_prefix: StyledText.styled("❯", AnsiStyle{ fg: .green }),
            inactive_item_prefix: StyledText.plain(" "),
            checked_item_prefix: StyledText.styled("✔", AnsiStyle{ fg: .green }),
            unchecked_item_prefix: StyledText.styled("⬚", AnsiStyle{ fg: .magenta }),
            picked_item_prefix: StyledText.styled("❯", AnsiStyle{ fg: .green }),
            unpicked_item_prefix: StyledText.plain(" "),
            fuzzy_cursor_style: AnsiStyle{ fg: .black, bg: .white },
            fuzzy_match_highlight_style: AnsiStyle{ bold: true },
        };
    }

    pub fn formatPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (prompt.len > 0) {
            try _.prompt_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
        }
        try _.prompt_suffix.writeTo(alloc, out);
    }

    pub fn formatError(alloc: std.mem.Allocator, out: *std.ArrayList(u8), err: []const u8): !void {
        try _.error_prefix.writeTo(alloc, out);
        try out.append(alloc, ' ');
        try writeStyledSlice(alloc, out, _.error_style, err);
    }

    pub fn formatInputPrompt(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        default_val: ([]const u8)?,
    ): !void {
        if (prompt.len > 0) {
            try _.prompt_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
        }
        if (d := default_val) {
            let hint_buf = std.ArrayList(u8).empty;
            defer hint_buf.deinit(alloc);
            try hint_buf.append(alloc, '(');
            try hint_buf.appendSlice(alloc, d);
            try hint_buf.append(alloc, ')');
            try writeStyledSlice(alloc, out, _.hint_style, hint_buf.items);
            try out.append(alloc, ' ');
            try _.prompt_suffix.writeTo(alloc, out);
            try out.append(alloc, ' ');
        } else {
            try _.prompt_suffix.writeTo(alloc, out);
            try out.append(alloc, ' ');
        }
    }

    pub fn formatConfirmPrompt(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        default_val: bool?,
    ): !void {
        if (prompt.len > 0) {
            try _.prompt_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
        }
        try writeStyledSlice(alloc, out, _.hint_style, "(y/n)");
        try out.append(alloc, ' ');
        try _.prompt_suffix.writeTo(alloc, out);
        if (d := default_val) {
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.defaults_style, if (d) "yes" else "no");
        }
    }

    pub fn formatConfirmPromptNoHint(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
    ): !void {
        if (prompt.len > 0) {
            try _.prompt_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
            try _.prompt_suffix.writeTo(alloc, out);
        }
    }

    pub fn formatConfirmPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        selection: bool?,
    ): !void {
        if (prompt.len > 0) {
            try _.success_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
        }
        try _.success_suffix.writeTo(alloc, out);
        if (sel := selection) {
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.values_style, if (sel) "yes" else "no");
        }
    }

    pub fn formatInputPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        sel: []const u8,
    ): !void {
        if (prompt.len > 0) {
            try _.success_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
        }
        try _.success_suffix.writeTo(alloc, out);
        try out.append(alloc, ' ');
        try writeStyledSlice(alloc, out, _.values_style, sel);
    }

    pub fn formatPasswordPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatInputPrompt(alloc, out, prompt, null);
    }
    pub fn formatPasswordPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatInputPromptSelection(alloc, out, prompt, "********");
    }
    pub fn formatSelectPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatPrompt(alloc, out, prompt);
    }
    pub fn formatSelectPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, sel: []const u8): !void {
        try _.formatInputPromptSelection(alloc, out, prompt, sel);
    }
    pub fn formatMultiSelectPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatPrompt(alloc, out, prompt);
    }
    pub fn formatSortPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        try _.formatPrompt(alloc, out, prompt);
    }

    pub fn formatMultiSelectPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        selections: []const []const u8,
    ): !void {
        if (prompt.len > 0) {
            try _.success_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
        }
        try _.success_suffix.writeTo(alloc, out);
        try out.append(alloc, ' ');
        for (idx of 0..selections.len) {
            if (idx > 0) {
                try out.appendSlice(alloc, ", ");
            }
            try writeStyledSlice(alloc, out, _.values_style, selections[idx]);
        }
    }

    pub fn formatSortPromptSelection(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        selections: []const []const u8,
    ): !void {
        try _.formatMultiSelectPromptSelection(alloc, out, prompt, selections);
    }

    pub fn formatSelectPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        active: bool,
    ): !void {
        if (active) {
            try _.active_item_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.active_item_style, text);
        } else {
            try _.inactive_item_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.inactive_item_style, text);
        }
    }

    pub fn formatMultiSelectPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        checked: bool,
        active: bool,
    ): !void {
        if (checked) {
            try _.checked_item_prefix.writeTo(alloc, out);
        } else {
            try _.unchecked_item_prefix.writeTo(alloc, out);
        }
        try out.append(alloc, ' ');
        if (active) {
            try writeStyledSlice(alloc, out, _.active_item_style, text);
        } else {
            try writeStyledSlice(alloc, out, _.inactive_item_style, text);
        }
    }

    pub fn formatSortPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        picked: bool,
        active: bool,
    ): !void {
        if (picked && active) {
            try _.picked_item_prefix.writeTo(alloc, out);
        } else {
            try _.unpicked_item_prefix.writeTo(alloc, out);
        }
        try out.append(alloc, ' ');
        if (active) {
            try writeStyledSlice(alloc, out, _.active_item_style, text);
        } else {
            try writeStyledSlice(alloc, out, _.inactive_item_style, text);
        }
    }

    pub fn formatFuzzySelectPromptItem(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        text: []const u8,
        active: bool,
        highlight_matches: bool,
        matcher: SkimMatcher,
        search_term: []const u8,
    ): !void {
        if (active) {
            try _.active_item_prefix.writeTo(alloc, out);
        } else {
            try _.inactive_item_prefix.writeTo(alloc, out);
        }
        try out.append(alloc, ' ');

        if (highlight_matches && search_term.len > 0) {
            let match_opt = try matcher.fuzzyIndices(alloc, text, search_term);
            if (match_res := match_opt) {
                let owned = match_res;
                defer owned.deinit(alloc);

                let combined = _.active_item_style;
                if (_.fuzzy_match_highlight_style.bold) combined.bold = true;
                if (_.fuzzy_match_highlight_style.underline) combined.underline = true;
                if (fg := _.fuzzy_match_highlight_style.fg) combined.fg = fg;
                if (bg := _.fuzzy_match_highlight_style.bg) combined.bg = bg;

                let byte_i: usize = 0;
                let char_idx: usize = 0;
                while (byte_i < text.len) {
                    const d = decodeCodepoint(text, byte_i);
                    const step = if (d.len > 0) d.len else 1;
                    const slice = text[byte_i .. byte_i + step];
                    if (owned.containsIndex(char_idx)) {
                        if (active) {
                            try writeStyledSlice(alloc, out, combined, slice);
                        } else {
                            try writeStyledSlice(alloc, out, _.fuzzy_match_highlight_style, slice);
                        }
                    } else if (active) {
                        try writeStyledSlice(alloc, out, _.active_item_style, slice);
                    } else {
                        try out.appendSlice(alloc, slice);
                    }
                    byte_i += step;
                    char_idx += 1;
                }
                return;
            }
        }

        if (active) {
            try writeStyledSlice(alloc, out, _.active_item_style, text);
        } else {
            try out.appendSlice(alloc, text);
        }
    }

    pub fn formatFuzzySelectPrompt(
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        prompt: []const u8,
        search_term: []const u8,
        bytes_pos: usize,
    ): !void {
        if (prompt.len > 0) {
            try _.prompt_prefix.writeTo(alloc, out);
            try out.append(alloc, ' ');
            try writeStyledSlice(alloc, out, _.prompt_style, prompt);
            try out.append(alloc, ' ');
        }

        const split_pos = if (bytes_pos <= search_term.len) bytes_pos else search_term.len;
        const st_head = search_term[0..split_pos];
        const remaining = search_term[split_pos..search_term.len];

        try _.prompt_suffix.writeTo(alloc, out);
        try out.append(alloc, ' ');
        try out.appendSlice(alloc, st_head);

        if (remaining.len == 0) {
            try writeStyledChar(alloc, out, _.fuzzy_cursor_style, ' ');
        } else {
            const d = decodeCodepoint(remaining, 0);
            const step = if (d.len > 0) d.len else 1;
            try writeStyledSlice(alloc, out, _.fuzzy_cursor_style, remaining[0..step]);
            try out.appendSlice(alloc, remaining[step..remaining.len]);
        }
    }
}

/// Discriminator for built-in `Theme` implementations.
pub enum ThemeKind {
    simple,
    colorful,
}

/// Value-polymorphic Theme wrapper accepted by all dialoguer prompts.
pub struct Theme {
    kind: ThemeKind = .simple,
    simple_theme: SimpleTheme = SimpleTheme{},
    colorful_theme: ColorfulTheme = ColorfulTheme.default(),

    pub static fn simple(): Theme { return Theme{ kind: .simple }; }
    pub static fn colorful(ct: ColorfulTheme): Theme { return Theme{ kind: .colorful, colorful_theme: ct }; }
    pub static fn defaultColorful(): Theme { return Theme{ kind: .colorful, colorful_theme: ColorfulTheme.default() }; }

    pub fn formatPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatPrompt(alloc, out, prompt); } else { try _.colorful_theme.formatPrompt(alloc, out, prompt); }
    }
    pub fn formatError(alloc: std.mem.Allocator, out: *std.ArrayList(u8), err: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatError(alloc, out, err); } else { try _.colorful_theme.formatError(alloc, out, err); }
    }
    pub fn formatConfirmPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, default_val: bool?): !void {
        if (_.kind == .simple) { try _.simple_theme.formatConfirmPrompt(alloc, out, prompt, default_val); } else { try _.colorful_theme.formatConfirmPrompt(alloc, out, prompt, default_val); }
    }
    pub fn formatConfirmPromptNoHint(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatConfirmPromptNoHint(alloc, out, prompt); } else { try _.colorful_theme.formatConfirmPromptNoHint(alloc, out, prompt); }
    }
    pub fn formatConfirmPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, selection: bool?): !void {
        if (_.kind == .simple) { try _.simple_theme.formatConfirmPromptSelection(alloc, out, prompt, selection); } else { try _.colorful_theme.formatConfirmPromptSelection(alloc, out, prompt, selection); }
    }
    pub fn formatInputPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, default_val: ([]const u8)?): !void {
        if (_.kind == .simple) { try _.simple_theme.formatInputPrompt(alloc, out, prompt, default_val); } else { try _.colorful_theme.formatInputPrompt(alloc, out, prompt, default_val); }
    }
    pub fn formatInputPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, sel: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatInputPromptSelection(alloc, out, prompt, sel); } else { try _.colorful_theme.formatInputPromptSelection(alloc, out, prompt, sel); }
    }
    pub fn formatPasswordPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatPasswordPrompt(alloc, out, prompt); } else { try _.colorful_theme.formatPasswordPrompt(alloc, out, prompt); }
    }
    pub fn formatPasswordPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatPasswordPromptSelection(alloc, out, prompt); } else { try _.colorful_theme.formatPasswordPromptSelection(alloc, out, prompt); }
    }
    pub fn formatSelectPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatSelectPrompt(alloc, out, prompt); } else { try _.colorful_theme.formatSelectPrompt(alloc, out, prompt); }
    }
    pub fn formatSelectPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, sel: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatSelectPromptSelection(alloc, out, prompt, sel); } else { try _.colorful_theme.formatSelectPromptSelection(alloc, out, prompt, sel); }
    }
    pub fn formatMultiSelectPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatMultiSelectPrompt(alloc, out, prompt); } else { try _.colorful_theme.formatMultiSelectPrompt(alloc, out, prompt); }
    }
    pub fn formatSortPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatSortPrompt(alloc, out, prompt); } else { try _.colorful_theme.formatSortPrompt(alloc, out, prompt); }
    }
    pub fn formatMultiSelectPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, selections: []const []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatMultiSelectPromptSelection(alloc, out, prompt, selections); } else { try _.colorful_theme.formatMultiSelectPromptSelection(alloc, out, prompt, selections); }
    }
    pub fn formatSortPromptSelection(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, selections: []const []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatSortPromptSelection(alloc, out, prompt, selections); } else { try _.colorful_theme.formatSortPromptSelection(alloc, out, prompt, selections); }
    }
    pub fn formatSelectPromptItem(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, active: bool): !void {
        if (_.kind == .simple) { try _.simple_theme.formatSelectPromptItem(alloc, out, text, active); } else { try _.colorful_theme.formatSelectPromptItem(alloc, out, text, active); }
    }
    pub fn formatMultiSelectPromptItem(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, checked: bool, active: bool): !void {
        if (_.kind == .simple) { try _.simple_theme.formatMultiSelectPromptItem(alloc, out, text, checked, active); } else { try _.colorful_theme.formatMultiSelectPromptItem(alloc, out, text, checked, active); }
    }
    pub fn formatSortPromptItem(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, picked: bool, active: bool): !void {
        if (_.kind == .simple) { try _.simple_theme.formatSortPromptItem(alloc, out, text, picked, active); } else { try _.colorful_theme.formatSortPromptItem(alloc, out, text, picked, active); }
    }
    pub fn formatFuzzySelectPromptItem(alloc: std.mem.Allocator, out: *std.ArrayList(u8), text: []const u8, active: bool, highlight_matches: bool, matcher: SkimMatcher, search_term: []const u8): !void {
        if (_.kind == .simple) { try _.simple_theme.formatFuzzySelectPromptItem(alloc, out, text, active, highlight_matches, matcher, search_term); } else { try _.colorful_theme.formatFuzzySelectPromptItem(alloc, out, text, active, highlight_matches, matcher, search_term); }
    }
    pub fn formatFuzzySelectPrompt(alloc: std.mem.Allocator, out: *std.ArrayList(u8), prompt: []const u8, search_term: []const u8, bytes_pos: usize): !void {
        if (_.kind == .simple) { try _.simple_theme.formatFuzzySelectPrompt(alloc, out, prompt, search_term, bytes_pos); } else { try _.colorful_theme.formatFuzzySelectPrompt(alloc, out, prompt, search_term, bytes_pos); }
    }
}

/// Number of extra visual lines taken up by items that wrap because they are wider than
/// the terminal. `size_vec` holds the display width of each rendered item, and every item
/// is prefixed by `prefix_width` columns.
pub fn overflowLines(size_vec: []const usize, term_width: usize, prefix_width: usize): usize {
    if (term_width == 0) return 0;
    let total_overflow: usize = 0;
    for (i of 0..size_vec.len) {
        const total = size_vec[i] +| prefix_width;
        const lines = (total + term_width - 1) / term_width;
        if (lines > 1) {
            total_overflow += lines - 1;
        }
    }
    return total_overflow;
}

fn countNewlines(s: []const u8): usize {
    let count: usize = 0;
    for (i of 0..s.len) {
        if (s[i] == '\n') count += 1;
    }
    return count;
}

fn lastLineSlice(s: []const u8): []const u8 {
    let i: usize = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == '\n') return s[i + 1 .. s.len];
    }
    return s;
}

fn appendPagingInfo(alloc: std.mem.Allocator, out: *std.ArrayList(u8), info: PagingInfo): !void {
    let tmp: [64]u8 = undefined;
    const text = std.fmt.bufPrint(&tmp, " [Page {d}/{d}] ", .{ info.current_page, info.total_pages }) catch return error.FormatError;
    try out.appendSlice(alloc, text);
}

/// Helper struct to render themed prompts onto a `Term` while tracking rendered line heights
/// for accurate screen clearing (mirrors `dialoguer::theme::render::TermThemeRenderer`).
pub struct TermThemeRenderer {
    term: *Term,
    theme: Theme,
    height: usize = 0,
    prompt_height: usize = 0,
    prompts_reset_height: bool = true,

    pub static fn new(term: *Term, theme: Theme): TermThemeRenderer {
        return TermThemeRenderer{
            term: term,
            theme: theme,
            height: 0,
            prompt_height: 0,
            prompts_reset_height: true,
        };
    }

    pub fn setPromptsResetHeight(*_, val: bool) {
        _.prompts_reset_height = val;
    }

    pub fn addLine(*_) {
        _.height += 1;
    }

    pub fn currentHeight(): usize {
        return _.height;
    }

    pub fn currentPromptHeight(): usize {
        return _.prompt_height;
    }

    fn emitFormattedStr(*_, buf: []const u8): !usize {
        _.height += countNewlines(buf);
        try _.term.writeStr(buf);
        return measureTextWidth(lastLineSlice(buf));
    }

    fn emitFormattedLine(*_, buf: []const u8): !void {
        _.height += countNewlines(buf) + 1;
        try _.term.writeLine(buf);
    }

    fn emitFormattedPrompt(*_, buf: []const u8): !void {
        try _.emitFormattedLine(buf);
        if (_.prompts_reset_height) {
            _.prompt_height = _.height;
            _.height = 0;
        }
    }

    pub fn renderError(*_, err: []const u8): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatError(alloc, &buf, err);
        try _.emitFormattedLine(buf.items);
    }

    pub fn confirmPrompt(*_, prompt: []const u8, default_val: bool?): !usize {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatConfirmPrompt(alloc, &buf, prompt, default_val);
        return _.emitFormattedStr(buf.items);
    }

    pub fn confirmPromptNoHint(*_, prompt: []const u8): !usize {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatConfirmPromptNoHint(alloc, &buf, prompt);
        return _.emitFormattedStr(buf.items);
    }

    pub fn confirmPromptSelection(*_, prompt: []const u8, sel: bool?): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatConfirmPromptSelection(alloc, &buf, prompt, sel);
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn fuzzySelectPrompt(*_, prompt: []const u8, search_term: []const u8, cursor_pos: usize): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatFuzzySelectPrompt(alloc, &buf, prompt, search_term, cursor_pos);
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn inputPrompt(*_, prompt: []const u8, default_val: ([]const u8)?): !usize {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatInputPrompt(alloc, &buf, prompt, default_val);
        return _.emitFormattedStr(buf.items);
    }

    pub fn inputPromptSelection(*_, prompt: []const u8, sel: []const u8): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatInputPromptSelection(alloc, &buf, prompt, sel);
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn passwordPrompt(*_, prompt: []const u8): !usize {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try buf.append(alloc, '\r');
        try _.theme.formatPasswordPrompt(alloc, &buf, prompt);
        return _.emitFormattedStr(buf.items);
    }

    pub fn passwordPromptSelection(*_, prompt: []const u8): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatPasswordPromptSelection(alloc, &buf, prompt);
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn selectPrompt(*_, prompt: []const u8, paging_info: PagingInfo?): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatSelectPrompt(alloc, &buf, prompt);
        if (info := paging_info) {
            try appendPagingInfo(alloc, &buf, info);
        }
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn selectPromptSelection(*_, prompt: []const u8, sel: []const u8): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatSelectPromptSelection(alloc, &buf, prompt, sel);
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn selectPromptItem(*_, text: []const u8, active: bool): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatSelectPromptItem(alloc, &buf, text, active);
        try _.emitFormattedLine(buf.items);
    }

    pub fn fuzzySelectPromptItem(
        *_,
        text: []const u8,
        active: bool,
        highlight: bool,
        matcher: SkimMatcher,
        search_term: []const u8,
    ): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatFuzzySelectPromptItem(alloc, &buf, text, active, highlight, matcher, search_term);
        try _.emitFormattedLine(buf.items);
    }

    pub fn multiSelectPrompt(*_, prompt: []const u8, paging_info: PagingInfo?): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatMultiSelectPrompt(alloc, &buf, prompt);
        if (info := paging_info) {
            try appendPagingInfo(alloc, &buf, info);
        }
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn multiSelectPromptSelection(*_, prompt: []const u8, sel: []const []const u8): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatMultiSelectPromptSelection(alloc, &buf, prompt, sel);
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn multiSelectPromptItem(*_, text: []const u8, checked: bool, active: bool): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatMultiSelectPromptItem(alloc, &buf, text, checked, active);
        try _.emitFormattedLine(buf.items);
    }

    pub fn sortPrompt(*_, prompt: []const u8, paging_info: PagingInfo?): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatSortPrompt(alloc, &buf, prompt);
        if (info := paging_info) {
            try appendPagingInfo(alloc, &buf, info);
        }
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn sortPromptSelection(*_, prompt: []const u8, sel: []const []const u8): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatSortPromptSelection(alloc, &buf, prompt, sel);
        try _.emitFormattedPrompt(buf.items);
    }

    pub fn sortPromptItem(*_, text: []const u8, picked: bool, active: bool): !void {
        const alloc = _.term.allocator();
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(alloc);
        try _.theme.formatSortPromptItem(alloc, &buf, text, picked, active);
        try _.emitFormattedLine(buf.items);
    }

    pub fn clear(*_): !void {
        try _.term.clearLastLines(_.height + _.prompt_height);
        _.height = 0;
        _.prompt_height = 0;
    }

    pub fn clearPreservePrompt(*_, size_vec: []const usize): !void {
        const prefix_width: usize = 2;
        const term_width = usize(_.term.size().cols);
        const new_height = _.height + overflowLines(size_vec, term_width, prefix_width);
        try _.term.clearLastLines(new_height);
        _.height = 0;
    }
}
