// Source: crates.io/rpassword@7.5.5 (https://github.com/conradkleinespel/rpassword, Apache-2.0) | Upstream LOC: 1357 -> CP LOC: 1218 (89.8%)
// Cross-platform console password reading with raw TTY echo suppression, masking feedback, and secure zeroing.

const std = @import("std");

export {
    REPLACEMENT_CHAR,
    RpasswordError,
    zeroizeBytes,
    isControlChar,
    utf8ByteLen,
    encodeUtf8,
    decodeUtf8Exact,
    utf8LeadWidth,
    readCharFromSlice,
    readCharFromFd,
    fixLineIssues,
    SafeBuffer,
} from "./utf8.cp";

export {
    DEFAULT_UNIX_INPUT_PATH,
    DEFAULT_UNIX_OUTPUT_PATH,
    DEFAULT_WINDOWS_INPUT_PATH,
    DEFAULT_WINDOWS_OUTPUT_PATH,
    DEFAULT_INPUT_PATH,
    DEFAULT_OUTPUT_PATH,
    PasswordFeedbackKind,
    PasswordFeedback,
    InputTargetKind,
    InputTarget,
    OutputTargetKind,
    OutputTarget,
    Config,
    ConfigBuilder,
} from "./config.cp";

export {
    ERASE_ONE_SEQ,
    FeedbackState,
    countUtf8Chars,
} from "./feedback.cp";

export {
    PlatformBackend,
    isInteractiveTerminal,
    safeTcgetattr,
    safeTcsetattr,
    makeRawPasswordTermios,
    writeAllFd,
    RawModeInput,
} from "./unix.cp";

import {
    RpasswordError,
    SafeBuffer,
    isControlChar,
    fixLineIssues,
} from "./utf8.cp";
import {
    Config,
    ConfigBuilder,
    OutputTargetKind,
    PasswordFeedback,
} from "./config.cp";
import { FeedbackState } from "./feedback.cp";
import { RawModeInput, writeAllFd } from "./unix.cp";

pub const BACKSPACE: u21 = 0x08;
pub const DEL: u21 = 0x7F;
pub const CTRL_C: u21 = 0x03;
pub const CTRL_D: u21 = 0x04;
pub const CTRL_U: u21 = 0x15;
pub const CTRL_W: u21 = 0x17;
pub const ESC: u21 = 0x1B;

/// Core password reading loop over a `RawModeInput`, handling Enter, Backspace/DEL,
/// Ctrl-U (clear line), Ctrl-W (clear word), Ctrl-C (interrupt), Ctrl-D (EOF on empty),
/// and ANSI CSI / SS3 escape sequences (e.g. arrow keys).
pub fn readPasswordLoop(
    alloc: std.mem.Allocator,
    raw: *RawModeInput,
    password_feedback: PasswordFeedback,
): ![]u8 {
    if (raw.needsTerminalConfiguration()) {
        try raw.applyTerminalConfiguration();
    }

    let state = FeedbackState.init(alloc, password_feedback, raw.needsTerminalConfiguration());
    defer state.deinit();

    while (true) {
        const c = raw.readChar() catch (e) {
            if (e == RpasswordError.UnexpectedEof) break;
            return e;
        };

        if (c == '\n' or c == '\r') {
            const out = try state.finish();
            defer { unsafe { alloc.free(out); } }
            if (out.len > 0) try raw.writeOutput(out);
            break;
        } else if (c == DEL or c == BACKSPACE) {
            const out = try state.popChar();
            defer { unsafe { alloc.free(out); } }
            if (out.len > 0) try raw.writeOutput(out);
        } else if (c == CTRL_U) {
            const out = try state.clear();
            defer { unsafe { alloc.free(out); } }
            if (out.len > 0) try raw.writeOutput(out);
        } else if (c == CTRL_W) {
            const out = try state.clearTilLastSpace();
            defer { unsafe { alloc.free(out); } }
            if (out.len > 0) try raw.writeOutput(out);
        } else if (c == CTRL_C) {
            const out = try state.abort();
            defer { unsafe { alloc.free(out); } }
            if (out.len > 0) try raw.writeOutput(out);
            try raw.sendSignalSigint();
            return RpasswordError.Interrupted;
        } else if (c == CTRL_D) {
            if (state.isEmpty()) {
                return RpasswordError.UnexpectedEof;
            }
        } else if (c == ESC) {
            const next_c = raw.readChar() catch (e) {
                if (e == RpasswordError.UnexpectedEof) break;
                return e;
            };
            if (next_c == '[' or next_c == 'O') {
                // Consume CSI (ESC [) or SS3 (ESC O) sequence until final byte 0x40..=0x7E
                while (true) {
                    const seq_c = raw.readChar() catch (e) {
                        if (e == RpasswordError.UnexpectedEof) break;
                        return e;
                    };
                    if (seq_c >= 0x40 and seq_c <= 0x7E) break;
                }
            }
        } else if (!isControlChar(c)) {
            const out = try state.pushChar(c);
            defer { unsafe { alloc.free(out); } }
            if (out.len > 0) try raw.writeOutput(out);
        }
    }

    return state.intoPassword();
}

/// Read a password using the given `Config`. Caller owns the returned slice.
pub fn readPasswordWithConfig(alloc: std.mem.Allocator, config: Config): ![]u8 {
    let raw = try RawModeInput.init(alloc, config);
    defer raw.deinit();
    return readPasswordLoop(alloc, &raw, config.password_feedback);
}

/// Read a password from the default TTY (`/dev/tty` on Unix, `CONIN$` on Windows).
pub fn readPassword(alloc: std.mem.Allocator): ![]u8 {
    return readPasswordWithConfig(alloc, ConfigBuilder.default().build());
}

/// Write `prompt` to the configured output target, then read a password using `config`.
pub fn promptPasswordWithConfig(
    alloc: std.mem.Allocator,
    prompt: []const u8,
    config: Config,
): ![]u8 {
    let raw = try RawModeInput.init(alloc, config);
    defer raw.deinit();
    if (prompt.len > 0) {
        try raw.writeOutput(prompt);
    }
    return readPasswordLoop(alloc, &raw, config.password_feedback);
}

/// Prompt on the default TTY and read a password.
pub fn promptPassword(alloc: std.mem.Allocator, prompt: []const u8): ![]u8 {
    return promptPasswordWithConfig(alloc, prompt, ConfigBuilder.new().build());
}

/// Compatibility helper mirroring `read_password_from_bufread`: read one line from `input`
/// starting at `cursor.*`, advance `cursor.*` past `\n`, and strip CR/LF line issues.
pub fn readPasswordFromBufRead(
    alloc: std.mem.Allocator,
    input: []const u8,
    cursor: *usize,
): ![]u8 {
    if (cursor.* >= input.len) {
        return unsafe { alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
    }
    const start = cursor.*;
    let end = start;
    while (end < input.len and input[end] != '\n') {
        end += 1;
    }
    let line_end = end;
    if (end < input.len and input[end] == '\n') {
        line_end = end + 1;
    }
    cursor.* = line_end;
    const cleaned = fixLineIssues(input[start..line_end]);
    return unsafe { alloc.dupe(u8, cleaned) } catch return RpasswordError.OutOfMemory;
}

/// Compatibility helper mirroring `prompt_password_from_bufread`: append `prompt` to `writer`
/// and read one password line from `input` starting at `cursor.*`.
pub fn promptPasswordFromBufRead(
    alloc: std.mem.Allocator,
    input: []const u8,
    cursor: *usize,
    writer: *SafeBuffer,
    prompt: []const u8,
): ![]u8 {
    if (prompt.len > 0) {
        try writer.appendSlice(prompt);
    }
    return readPasswordFromBufRead(alloc, input, cursor);
}
