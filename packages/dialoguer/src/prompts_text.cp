// Text-oriented interactive prompts: `Confirm`, `Input`, and `Password`
// Ported from crates.io/dialoguer@0.12.1 (src/prompts/{confirm,input,password}.rs)

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isSpace, strEq } from "cap:ascii";
import { decodeCodepoint, encodeCodepoint } from "cap:utf8";
import { Key, KeyKind } from "./error.cp";
import {
    BasicHistory,
    Completion,
    History,
    PasswordValidator,
    PrefixCompletion,
    Validator,
} from "./support.cp";
import { Term } from "./term.cp";
import { TermThemeRenderer, Theme } from "./theme.cp";

// ============================================================================
// Confirm Prompt (src/prompts/confirm.rs)
// ============================================================================

/// Renders a yes/no confirmation prompt (mirrors `dialoguer::Confirm`).
pub struct Confirm {
    prompt_text: []const u8 = "",
    report_flag: bool = true,
    default_val: bool? = null,
    show_default_flag: bool = true,
    wait_for_newline_flag: bool = false,
    theme: Theme = Theme.simple(),
    show_hint_flag: bool = true,

    pub static fn new(): Confirm {
        return Confirm.withTheme(Theme.simple());
    }

    pub static fn withTheme(theme: Theme): Confirm {
        return Confirm{
            prompt_text: "",
            report_flag: true,
            default_val: null,
            show_default_flag: true,
            wait_for_newline_flag: false,
            theme: theme,
            show_hint_flag: true,
        };
    }

    pub fn withPrompt(prompt: []const u8): Confirm { let copy = _.*; copy.prompt_text = prompt; return copy; }
    pub fn report(val: bool): Confirm { let copy = _.*; copy.report_flag = val; return copy; }
    pub fn waitForNewline(wait: bool): Confirm { let copy = _.*; copy.wait_for_newline_flag = wait; return copy; }
    pub fn default(val: bool): Confirm { let copy = _.*; copy.default_val = val; return copy; }
    pub fn showDefault(val: bool): Confirm { let copy = _.*; copy.show_default_flag = val; return copy; }
    pub fn showHint(val: bool): Confirm { let copy = _.*; copy.show_hint_flag = val; return copy; }

    pub fn interact(alloc: std.mem.Allocator): !bool {
        let term = Term.stderr(alloc);
        defer term.deinit();
        return _.interactOn(&term);
    }

    pub fn interactOpt(alloc: std.mem.Allocator): !bool? {
        let term = Term.stderr(alloc);
        defer term.deinit();
        return _.interactOnOpt(&term);
    }

    pub fn interactOn(term: *Term): !bool {
        if (val := try _.interactOnImpl(term, false)) {
            return val;
        }
        return error.QuitNotAllowed;
    }

    pub fn interactOnOpt(term: *Term): !bool? {
        return _.interactOnImpl(term, true);
    }

    fn interactOnImpl(term: *Term, allow_quit: bool): !bool? {
        if (!term.isTerm()) {
            return error.NotATerminal;
        }

        let render = TermThemeRenderer.new(term, _.theme);
        const default_if_show: bool? = if (_.show_default_flag) _.default_val else null;

        if (_.show_hint_flag) {
            * = try render.confirmPrompt(_.prompt_text, default_if_show);
        } else {
            * = try render.confirmPromptNoHint(_.prompt_text);
        }

        try term.hideCursor();
        try term.flush();

        let rv: bool? = null;

        if (_.wait_for_newline_flag) {
            let value: bool? = default_if_show;
            while (true) {
                const input = try term.readKey();
                let handled = false;
                if (input.isChar('y') || input.isChar('Y')) {
                    value = true;
                    handled = true;
                } else if (input.isChar('n') || input.isChar('N')) {
                    value = false;
                    handled = true;
                } else if (input.kind == .enter) {
                    if (!allow_quit && value == null) {
                        value = _.default_val;
                    }
                    if (value != null || allow_quit) {
                        rv = value;
                        break;
                    }
                    continue;
                } else if (allow_quit && (input.kind == .escape || input.isChar('q'))) {
                    value = null;
                    handled = true;
                }

                if (!handled) continue;

                try term.clearLine();
                * = try render.confirmPrompt(_.prompt_text, value);
                try term.flush();
            }
        } else {
            while (true) {
                const input = try term.readKey();
                if (input.isChar('y') || input.isChar('Y')) {
                    rv = true;
                    break;
                } else if (input.isChar('n') || input.isChar('N')) {
                    rv = false;
                    break;
                } else if (input.kind == .enter) {
                    if (def := _.default_val) {
                        rv = def;
                        break;
                    }
                } else if (allow_quit && (input.kind == .escape || input.isChar('q'))) {
                    rv = null;
                    break;
                }
            }
        }

        try term.clearLine();
        if (_.report_flag) {
            try render.confirmPromptSelection(_.prompt_text, rv);
        }
        try term.showCursor();
        try term.flush();

        return rv;
    }
}

// ============================================================================
// Input Prompt (src/prompts/input.rs)
// ============================================================================

fn encodeCharsToString(alloc: std.mem.Allocator, chars: []const u32): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let buf: [4]u8 = undefined;
    for (i of 0..chars.len) {
        const n = encodeCodepoint(chars[i], &buf);
        if (n > 0) {
            try out.appendSlice(buf[0..n]);
        }
    }
    return out.toOwnedSlice();
}

fn appendDecodedChars(alloc: std.mem.Allocator, chars: *std.ArrayList(u32), text: []const u8): !void {
    let i: usize = 0;
    while (i < text.len) {
        const d = decodeCodepoint(text, i);
        if (d.valid && d.len > 0) {
            try chars.append(alloc, d.codepoint);
            i += d.len;
        } else {
            i += 1;
        }
    }
}

fn isCodepointWhitespace(cp: u32): bool {
    if (cp <= 0x7F) return isSpace(u8(cp));
    return cp == 0x00A0 || cp == 0x2000 || cp == 0x3000;
}

/// Renders an interactive text input prompt supporting defaults, initial text, history,
/// tab completion, word-motion shortcuts, and chained validators (mirrors `dialoguer::Input`).
pub struct Input {
    prompt_text: []const u8 = "",
    post_completion_text: ([]const u8)? = null,
    report_flag: bool = true,
    default_val: ([]const u8)? = null,
    show_default_flag: bool = true,
    initial_text: ([]const u8)? = null,
    theme: Theme = Theme.simple(),
    permit_empty: bool = false,
    validators: [8]Validator = undefined,
    validator_count: usize = 0,
    history: History? = null,
    completion: Completion? = null,

    pub static fn new(): Input {
        return Input.withTheme(Theme.simple());
    }

    pub static fn withTheme(theme: Theme): Input {
        return Input{
            prompt_text: "",
            post_completion_text: null,
            report_flag: true,
            default_val: null,
            show_default_flag: true,
            initial_text: null,
            theme: theme,
            permit_empty: false,
            validator_count: 0,
            history: null,
            completion: null,
        };
    }

    pub fn withPrompt(prompt: []const u8): Input {
        let copy = _.*;
        copy.prompt_text = prompt;
        return copy;
    }

    pub fn withPostCompletionText(text: []const u8): Input {
        let copy = _.*;
        copy.post_completion_text = text;
        return copy;
    }

    pub fn completionPrompt(): []const u8 {
        if (post := _.post_completion_text) {
            return post;
        }
        return _.prompt_text;
    }

    pub fn report(val: bool): Input {
        let copy = _.*;
        copy.report_flag = val;
        return copy;
    }

    pub fn withInitialText(val: []const u8): Input {
        let copy = _.*;
        copy.initial_text = val;
        return copy;
    }

    pub fn default(val: []const u8): Input {
        let copy = _.*;
        copy.default_val = val;
        return copy;
    }

    pub fn allowEmpty(val: bool): Input {
        let copy = _.*;
        copy.permit_empty = val;
        return copy;
    }

    pub fn showDefault(val: bool): Input {
        let copy = _.*;
        copy.show_default_flag = val;
        return copy;
    }

    pub fn historyWith(history: History): Input {
        let copy = _.*;
        copy.history = history;
        return copy;
    }

    pub fn historyWithBasic(basic: *BasicHistory): Input {
        let copy = _.*;
        copy.history = History.fromBasic(basic);
        return copy;
    }

    pub fn completionWith(completion: Completion): Input {
        let copy = _.*;
        copy.completion = completion;
        return copy;
    }

    pub fn completionWithPrefix(provider: *PrefixCompletion): Input {
        let copy = _.*;
        copy.completion = Completion.fromPrefix(provider);
        return copy;
    }

    pub fn validateWith(validator: Validator): Input {
        let copy = _.*;
        if (copy.validator_count < 8) {
            copy.validators[copy.validator_count] = validator;
            copy.validator_count += 1;
        }
        return copy;
    }

    fn runValidators(value: []const u8): ([]const u8)? {
        for (i of 0.._.validator_count) {
            if (err := _.validators[i].validate(value)) {
                return err;
            }
        }
        return null;
    }

    pub fn interactText(alloc: std.mem.Allocator): ![]u8 {
        let term = Term.stderr(alloc);
        defer term.deinit();
        return _.interactTextOn(alloc, &term);
    }

    /// Full interactive text editing loop with cursor movement, word jumps, tab completion,
    /// history navigation, and validation (mirrors `Input::interact_text_on`).
    pub fn interactTextOn(alloc: std.mem.Allocator, term: *Term): ![]u8 {
        if (!term.isTerm()) {
            return error.NotATerminal;
        }

        let render = TermThemeRenderer.new(term, _.theme);

        while (true) {
            const shown_default: ([]const u8)? = if (_.show_default_flag) _.default_val else null;
            const prompt_len = try render.inputPrompt(_.prompt_text, shown_default);

            let chars = std.ArrayList(u32).empty;
            defer chars.deinit(alloc);
            let position: usize = 0;
            let hist_pos: usize = 0;

            if (initial := _.initial_text) {
                try term.writeStr(initial);
                try appendDecodedChars(alloc, &chars, initial);
                position = chars.items.len;
            }
            try term.flush();

            while (true) {
                const key = try term.readKey();
                const raw_cols = usize(term.size().cols);
                const line_size: usize = if (raw_cols > 1) raw_cols else 80;

                if (key.kind == .backspace) {
                    if (position > 0) {
                        position -= 1;
                        * = chars.orderedRemove(position);
                        if ((position + prompt_len) % (line_size - 1) == 0) {
                            try term.clearLine();
                            try term.moveCursorUp(1);
                            try term.moveCursorRight(line_size + 1);
                        } else {
                            try term.clearChars(1);
                        }

                        if (position < chars.items.len) {
                            const tail = try encodeCharsToString(alloc, chars.items[position..chars.items.len]);
                            defer { unsafe { alloc.free(tail); } }
                            try term.writeStr(tail);
                            const total = position + prompt_len + (chars.items.len - position);
                            const total_line = total / line_size;
                            const line_cursor = (position + prompt_len) / line_size;
                            if (total_line > line_cursor) {
                                try term.moveCursorUp(total_line - line_cursor);
                            }
                            try term.moveCursorLeft(line_size);
                            try term.moveCursorRight((position + prompt_len) % line_size);
                        }
                        try term.flush();
                    }
                } else if (key.kind == .char_key && key.isPrintableChar()) {
                    try chars.insert(alloc, position, key.codepoint);
                    const tail = try encodeCharsToString(alloc, chars.items[position..chars.items.len]);
                    defer { unsafe { alloc.free(tail); } }
                    position += 1;
                    try term.writeStr(tail);
                    const tail_after = chars.items.len - position;
                    if (tail_after > 0) {
                        try term.moveCursorLeft(tail_after);
                    }
                    try term.flush();
                } else if (key.kind == .arrow_left) {
                    if (position > 0) {
                        if ((position + prompt_len) % line_size == 0) {
                            try term.moveCursorUp(1);
                            try term.moveCursorRight(line_size);
                        } else {
                            try term.moveCursorLeft(1);
                        }
                        position -= 1;
                        try term.flush();
                    }
                } else if (key.kind == .arrow_right && position < chars.items.len) {
                    if ((position + prompt_len) % (line_size - 1) == 0) {
                        try term.moveCursorDown(1);
                        try term.moveCursorLeft(line_size);
                    } else {
                        try term.moveCursorRight(1);
                    }
                    position += 1;
                    try term.flush();
                } else if (key.isUnknownEscChar('b')) {
                    // Word backward (Alt+b)
                    let scan = position;
                    while (scan > 0 && isCodepointWhitespace(chars.items[scan - 1])) {
                        scan -= 1;
                    }
                    let found_space: usize? = null;
                    let back = scan;
                    while (back > 0) {
                        back -= 1;
                        if (isCodepointWhitespace(chars.items[back])) {
                            found_space = back;
                            break;
                        }
                    }
                    if (sp := found_space) {
                        const target = sp + 1;
                        if (target < position) {
                            const new_line = (prompt_len + target) / line_size;
                            const old_line = (prompt_len + position) / line_size;
                            if (old_line > new_line) {
                                try term.moveCursorUp(old_line - new_line);
                            }
                            const new_x = (prompt_len + target) % line_size;
                            const old_x = (prompt_len + position) % line_size;
                            if (new_x < old_x) {
                                try term.moveCursorLeft(old_x - new_x);
                            } else if (new_x > old_x) {
                                try term.moveCursorRight(new_x - old_x);
                            }
                            position = target;
                        }
                    } else if (position > 0) {
                        try term.moveCursorLeft(position);
                        position = 0;
                    }
                    try term.flush();
                } else if (key.isUnknownEscChar('f')) {
                    // Word forward (Alt+f)
                    let found_space: usize? = null;
                    let idx: usize = position;
                    while (idx < chars.items.len) : (idx += 1) {
                        if (isCodepointWhitespace(chars.items[idx])) {
                            found_space = idx;
                            break;
                        }
                    }
                    let target = chars.items.len;
                    if (sp := found_space) {
                        let next_pos = sp;
                        while (next_pos < chars.items.len && isCodepointWhitespace(chars.items[next_pos])) {
                            next_pos += 1;
                        }
                        target = next_pos;
                    }
                    const new_line = (prompt_len + target) / line_size;
                    const old_line = (prompt_len + position) / line_size;
                    if (new_line > old_line) {
                        try term.moveCursorDown(new_line - old_line);
                    }
                    const new_x = (prompt_len + target) % line_size;
                    const old_x = (prompt_len + position) % line_size;
                    if (new_x < old_x) {
                        try term.moveCursorLeft(old_x - new_x);
                    } else if (new_x > old_x) {
                        try term.moveCursorRight(new_x - old_x);
                    }
                    position = target;
                    try term.flush();
                } else if (key.kind == .tab || key.kind == .arrow_right) {
                    if (comp := _.completion) {
                        const current = try encodeCharsToString(alloc, chars.items);
                        defer { unsafe { alloc.free(current); } }
                        if (completed := comp.get(current)) {
                            try term.clearChars(chars.items.len);
                            chars.clearRetainingCapacity();
                            try appendDecodedChars(alloc, &chars, completed);
                            position = chars.items.len;
                            try term.writeStr(completed);
                            try term.flush();
                        }
                    }
                } else if (key.kind == .arrow_up) {
                    if (hist := _.history) {
                        if (previous := hist.read(hist_pos)) {
                            hist_pos += 1;
                            try clearWrappedInput(term, prompt_len, chars.items.len, line_size);
                            chars.clearRetainingCapacity();
                            try appendDecodedChars(alloc, &chars, previous);
                            position = chars.items.len;
                            try term.writeStr(previous);
                            try term.flush();
                        }
                    }
                } else if (key.kind == .arrow_down) {
                    if (hist := _.history) {
                        try clearWrappedInput(term, prompt_len, chars.items.len, line_size);
                        chars.clearRetainingCapacity();
                        position = 0;
                        if (hist_pos > 0) {
                            hist_pos -= 1;
                            if (hist_pos > 0) {
                                if (previous := hist.read(hist_pos - 1)) {
                                    try appendDecodedChars(alloc, &chars, previous);
                                    position = chars.items.len;
                                    try term.writeStr(previous);
                                }
                            }
                        }
                        try term.flush();
                    }
                } else if (key.kind == .enter) {
                    break;
                }
            }

            const input_str = try encodeCharsToString(alloc, chars.items);
            try term.clearLine();
            try render.clear();

            if (chars.items.len == 0) {
                unsafe { alloc.free(input_str); }
                if (def := _.default_val) {
                    if (err := _.runValidators(def)) {
                        try render.renderError(err);
                        continue;
                    }
                    if (_.report_flag) {
                        try render.inputPromptSelection(_.completionPrompt(), def);
                    }
                    try term.flush();
                    return try unsafe { alloc.dupe(u8, def) };
                } else if (!_.permit_empty) {
                    continue;
                } else {
                    if (err := _.runValidators("")) {
                        try render.renderError(err);
                        continue;
                    }
                    if (_.report_flag) {
                        try render.inputPromptSelection(_.completionPrompt(), "");
                    }
                    try term.flush();
                    return try unsafe { alloc.dupe(u8, "") };
                }
            }

            if (err := _.runValidators(input_str)) {
                unsafe { alloc.free(input_str); }
                try render.renderError(err);
                continue;
            }

            if (hist := _.history) {
                try hist.write(input_str);
            }

            if (_.report_flag) {
                try render.inputPromptSelection(_.completionPrompt(), input_str);
            }
            try term.flush();
            return input_str;
        }
    }

    pub fn interact(alloc: std.mem.Allocator): ![]u8 {
        let term = Term.stderr(alloc);
        defer term.deinit();
        return _.interactOn(alloc, &term);
    }

    /// Line-oriented interactive input (mirrors `Input::interact_on`).
    pub fn interactOn(alloc: std.mem.Allocator, term: *Term): ![]u8 {
        if (!term.isTerm()) {
            return error.NotATerminal;
        }

        let render = TermThemeRenderer.new(term, _.theme);

        while (true) {
            const shown_default: ([]const u8)? = if (_.show_default_flag) _.default_val else null;
            * = try render.inputPrompt(_.prompt_text, shown_default);
            try term.flush();

            const input_str = if (init_txt := _.initial_text)
                try term.readLineInitialText(alloc, init_txt)
            else
                try term.readLine(alloc);

            render.addLine();
            try term.clearLine();
            try render.clear();

            if (input_str.len == 0) {
                unsafe { alloc.free(input_str); }
                if (def := _.default_val) {
                    if (err := _.runValidators(def)) {
                        try render.renderError(err);
                        continue;
                    }
                    if (_.report_flag) {
                        try render.inputPromptSelection(_.completionPrompt(), def);
                    }
                    try term.flush();
                    return try unsafe { alloc.dupe(u8, def) };
                } else if (!_.permit_empty) {
                    continue;
                } else {
                    if (err := _.runValidators("")) {
                        try render.renderError(err);
                        continue;
                    }
                    if (_.report_flag) {
                        try render.inputPromptSelection(_.completionPrompt(), "");
                    }
                    try term.flush();
                    return try unsafe { alloc.dupe(u8, "") };
                }
            }

            if (err := _.runValidators(input_str)) {
                unsafe { alloc.free(input_str); }
                try render.renderError(err);
                continue;
            }

            if (_.report_flag) {
                try render.inputPromptSelection(_.completionPrompt(), input_str);
            }
            try term.flush();
            return input_str;
        }
    }

    /// Typed convenience helper: prompts until a valid signed 64-bit integer is entered.
    pub fn interactIntOn(alloc: std.mem.Allocator, term: *Term): !i64 {
        while (true) {
            const text = try _.interactTextOn(alloc, term);
            defer { unsafe { alloc.free(text); } }
            const parsed = std.fmt.parseInt(i64, text, 10) catch {
                let render = TermThemeRenderer.new(term, _.theme);
                try render.renderError("invalid integer");
                continue;
            };
            return parsed;
        }
    }
}

fn clearWrappedInput(term: *Term, prompt_len: usize, initial_chars_len: usize, line_size: usize): !void {
    let chars_len = initial_chars_len;
    while ((prompt_len + chars_len) / line_size > 0) {
        try term.clearChars(chars_len);
        if ((prompt_len + chars_len) % line_size == 0) {
            chars_len -= if (chars_len < line_size) chars_len else line_size;
        } else {
            const rem = (prompt_len + chars_len + 1) % line_size;
            chars_len -= if (chars_len < rem) chars_len else rem;
        }
        if (chars_len > 0) {
            try term.moveCursorUp(1);
            try term.moveCursorRight(line_size);
        }
    }
    try term.clearChars(chars_len);
}

// ============================================================================
// Password Prompt (src/prompts/password.rs)
// ============================================================================

fn zeroizeBytes(buf: []u8) {
    for (i of 0..buf.len) {
        buf[i] = 0;
    }
}

/// Renders a password input prompt with optional masking, validation, and confirmation
/// (mirrors `dialoguer::Password`).
pub struct Password {
    prompt_text: []const u8 = "",
    report_flag: bool = true,
    theme: Theme = Theme.simple(),
    allow_empty_flag: bool = false,
    confirm_prompt: ([]const u8)? = null,
    confirm_mismatch_err: ([]const u8)? = null,
    validators: [8]PasswordValidator = undefined,
    validator_count: usize = 0,
    mask_char: u32? = null,

    pub static fn new(): Password {
        return Password.withTheme(Theme.simple());
    }

    pub static fn withTheme(theme: Theme): Password {
        return Password{
            prompt_text: "",
            report_flag: true,
            theme: theme,
            allow_empty_flag: false,
            confirm_prompt: null,
            confirm_mismatch_err: null,
            validator_count: 0,
            mask_char: null,
        };
    }

    pub fn withPrompt(prompt: []const u8): Password {
        let copy = _.*;
        copy.prompt_text = prompt;
        return copy;
    }

    pub fn report(val: bool): Password {
        let copy = _.*;
        copy.report_flag = val;
        return copy;
    }

    pub fn withConfirmation(prompt: []const u8, mismatch_err: []const u8): Password {
        let copy = _.*;
        copy.confirm_prompt = prompt;
        copy.confirm_mismatch_err = mismatch_err;
        return copy;
    }

    pub fn allowEmptyPassword(val: bool): Password {
        let copy = _.*;
        copy.allow_empty_flag = val;
        return copy;
    }

    pub fn withMask(mask: u32): Password {
        let copy = _.*;
        copy.mask_char = mask;
        return copy;
    }

    pub fn validateWith(validator: PasswordValidator): Password {
        let copy = _.*;
        if (copy.validator_count < 8) {
            copy.validators[copy.validator_count] = validator;
            copy.validator_count += 1;
        }
        return copy;
    }

    fn runValidators(value: []const u8): ([]const u8)? {
        for (i of 0.._.validator_count) {
            if (err := _.validators[i].validate(value)) {
                return err;
            }
        }
        return null;
    }

    pub fn interact(alloc: std.mem.Allocator): ![]u8 {
        let term = Term.stderr(alloc);
        defer term.deinit();
        return _.interactOn(alloc, &term);
    }

    pub fn interactOn(alloc: std.mem.Allocator, term: *Term): ![]u8 {
        if (!term.isTerm()) {
            return error.NotATerminal;
        }

        let render = TermThemeRenderer.new(term, _.theme);
        render.setPromptsResetHeight(false);

        while (true) {
            const password = try _.promptPassword(alloc, &render, _.prompt_text);

            if (err := _.runValidators(password)) {
                zeroizeBytes(password);
                unsafe { alloc.free(password); }
                try render.renderError(err);
                continue;
            }

            if (conf_prompt := _.confirm_prompt) {
                const pw2 = try _.promptPassword(alloc, &render, conf_prompt);
                const matches = strEq(password, pw2);
                zeroizeBytes(pw2);
                unsafe { alloc.free(pw2); }

                if (!matches) {
                    zeroizeBytes(password);
                    unsafe { alloc.free(password); }
                    let mismatch_msg: []const u8 = "Passwords do not match";
                    if (m := _.confirm_mismatch_err) {
                        mismatch_msg = m;
                    }
                    try render.renderError(mismatch_msg);
                    continue;
                }
            }

            try render.clear();

            if (_.report_flag) {
                try render.passwordPromptSelection(_.prompt_text);
            }
            try term.flush();

            return password;
        }
    }

    fn promptPassword(alloc: std.mem.Allocator, render: *TermThemeRenderer, prompt: []const u8): ![]u8 {
        while (true) {
            * = try render.passwordPrompt(prompt);
            try render.term.flush();

            if (mask := _.mask_char) {
                let chars = ManagedVec<u32>.init(alloc);
                let mask_buf: [4]u8 = undefined;
                const mask_len = encodeCodepoint(mask, &mask_buf);
                const mask_slice = mask_buf[0..mask_len];

                while (true) {
                    const key = try render.term.readKey();
                    if (key.kind == .char_key && key.isPrintableChar()) {
                        try chars.push(key.codepoint);
                        if (mask_len > 0) {
                            try render.term.writeStr(mask_slice);
                        }
                        try render.term.flush();
                    } else if (key.kind == .backspace) {
                        if (chars.items.len > 0) {
                            * = chars.pop();
                            try render.term.clearChars(1);
                            try render.term.flush();
                        }
                    } else if (key.kind == .enter) {
                        break;
                    }
                }

                try render.term.writeLine("");
                render.addLine();

                if (chars.items.len > 0 || _.allow_empty_flag) {
                    return encodeCharsToString(alloc, chars.items);
                }
            } else {
                const input = try render.term.readSecureLine(alloc);
                render.addLine();

                if (input.len > 0 || _.allow_empty_flag) {
                    return input;
                }
                unsafe { alloc.free(input); }
            }
        }
    }
}
