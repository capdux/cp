// packages/rpassword/src/feedback.cp — Visual password feedback state machine (Hide, Mask, PartialMask)

const std = @import("std");
import { PasswordFeedback, PasswordFeedbackKind } from "./config.cp";
import { SafeBuffer, RpasswordError, encodeUtf8 } from "./utf8.cp";

pub const ERASE_ONE_SEQ: []const u8 = "\x08 \x08";

/// Tracks the typed password bytes and computes terminal feedback output sequences
/// for character insertion, Backspace/DEL, Ctrl-U, Ctrl-W, Ctrl-C, and Enter.
pub struct FeedbackState {
    pub alloc: std.mem.Allocator;
    pub password: SafeBuffer;
    pub needs_terminal_configuration: bool;
    pub displayed_count: usize = 0;
    pub feedback: PasswordFeedback;

    pub static fn init(
        alloc: std.mem.Allocator,
        feedback: PasswordFeedback,
        needs_terminal_configuration: bool,
    ): FeedbackState {
        return FeedbackState {
            alloc: alloc,
            password: SafeBuffer.init(alloc),
            needs_terminal_configuration: needs_terminal_configuration,
            displayed_count: 0,
            feedback: feedback,
        };
    }

    /// Push a typed Unicode character and return the terminal echo string (caller owns slice).
    pub fn pushChar(*_, c: u21): ![]u8 {
        try _.password.appendChar(c);
        if (!_.needs_terminal_configuration) {
            return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
        }
        switch (_.feedback.kind) {
            .Hide => {
                return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
            },
            .Mask => {
                _.displayed_count += 1;
                let enc: [4]u8 = undefined;
                const n = encodeUtf8(_.feedback.mask_char, &enc);
                return unsafe { _.alloc.dupe(u8, enc[0..n]) } catch return RpasswordError.OutOfMemory;
            },
            .PartialMask => {
                _.displayed_count += 1;
                let enc: [4]u8 = undefined;
                const ch = if (_.displayed_count <= _.feedback.visible_count) c else _.feedback.mask_char;
                const n = encodeUtf8(ch, &enc);
                return unsafe { _.alloc.dupe(u8, enc[0..n]) } catch return RpasswordError.OutOfMemory;
            },
        }
    }

    /// Remove the last UTF-8 character from the password and return the erase sequence (`"\x08 \x08"` or `""`).
    pub fn popChar(*_): ![]u8 {
        const s = _.password.asSlice();
        if (s.len == 0) {
            return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
        }
        // Walk back to the start of the last UTF-8 codepoint (skip continuation bytes 10xxxxxx)
        let idx = s.len - 1;
        while (idx > 0 and (s[idx] & 0xC0) == 0x80) {
            idx -= 1;
        }
        _.password.truncate(idx);

        if (!_.needs_terminal_configuration) {
            return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
        }
        if (_.displayed_count > 0) {
            _.displayed_count -= 1;
            return unsafe { _.alloc.dupe(u8, ERASE_ONE_SEQ) } catch return RpasswordError.OutOfMemory;
        }
        return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
    }

    /// Clear the entire typed password (Ctrl-U) and return the erase sequence for all displayed chars.
    pub fn clear(*_): ![]u8 {
        _.password.clear();
        if (!_.needs_terminal_configuration) {
            return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
        }
        const count = _.displayed_count;
        _.displayed_count = 0;
        return repeatErase(_.alloc, count);
    }

    /// Delete backward to the last space character (Ctrl-W) and return the erase sequence.
    pub fn clearTilLastSpace(*_): ![]u8 {
        const orig_slice = _.password.asSlice();
        const orig_chars = countUtf8Chars(orig_slice);

        // Trim trailing ASCII whitespace first (matching Rust `trim_end()`)
        let trim_end = orig_slice.len;
        while (trim_end > 0 and isAsciiWhitespace(orig_slice[trim_end - 1])) {
            trim_end -= 1;
        }

        // Find last space ' ' in trimmed prefix
        let new_byte_len: usize = 0;
        let i = trim_end;
        while (i > 0) {
            i -= 1;
            if (orig_slice[i] == ' ') {
                new_byte_len = i + 1;
                break;
            }
        }

        const kept_chars = countUtf8Chars(orig_slice[0..new_byte_len]);
        const removed_chars = orig_chars - kept_chars;
        _.password.truncate(new_byte_len);

        if (!_.needs_terminal_configuration) {
            return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
        }
        const prev_displayed = _.displayed_count;
        const to_erase = if (removed_chars < prev_displayed) removed_chars else prev_displayed;
        _.displayed_count = if (kept_chars < prev_displayed) kept_chars else prev_displayed - to_erase;
        return repeatErase(_.alloc, to_erase);
    }

    /// Abort password entry (Ctrl-C): securely clear password and emit newline if TTY.
    pub fn abort(*_): ![]u8 {
        _.password.clear();
        if (!_.needs_terminal_configuration) {
            return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
        }
        _.displayed_count = 0;
        return unsafe { _.alloc.dupe(u8, "\n") } catch return RpasswordError.OutOfMemory;
    }

    /// Finish password entry (Enter): emit newline if TTY.
    pub fn finish(*_): ![]u8 {
        if (!_.needs_terminal_configuration) {
            return unsafe { _.alloc.alloc(u8, 0) } catch return RpasswordError.OutOfMemory;
        }
        return unsafe { _.alloc.dupe(u8, "\n") } catch return RpasswordError.OutOfMemory;
    }

    /// Return true if no characters are currently buffered.
    pub fn isEmpty(): bool {
        return _.password.isEmpty();
    }

    /// Return current byte length of the buffered password.
    pub fn byteLen(): usize {
        return _.password.len;
    }

    /// Return current UTF-8 character count of the buffered password.
    pub fn charCount(): usize {
        return countUtf8Chars(_.password.asSlice());
    }

    /// Consume the state and return an owned password byte slice (zeroing internal storage).
    pub fn intoPassword(*_): ![]u8 {
        return _.password.intoOwnedSlice();
    }

    pub fn deinit(*_) {
        _.password.deinit();
    }
}

/// Count UTF-8 codepoints in `s` (by counting non-continuation bytes).
pub fn countUtf8Chars(s: []const u8): usize {
    let n: usize = 0;
    for (i of 0..s.len) {
        if ((s[i] & 0xC0) != 0x80) n += 1;
    }
    return n;
}

fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '\r' or b == 0x0B or b == 0x0C;
}

fn repeatErase(alloc: std.mem.Allocator, count: usize): ![]u8 {
    const total = count * ERASE_ONE_SEQ.len;
    let out = unsafe { alloc.alloc(u8, total) } catch return RpasswordError.OutOfMemory;
    for (i of 0..count) {
        const off: usize = @as(usize, @intCast(i)) * ERASE_ONE_SEQ.len;
        out[off] = 0x08;
        out[off + 1] = ' ';
        out[off + 2] = 0x08;
    }
    return out;
}
