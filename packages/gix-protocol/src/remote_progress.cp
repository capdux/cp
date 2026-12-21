// Git remote sideband progress message parser and progress sink translator.
// Ported from `crates.io/gix-protocol@0.69.0` (`src/remote_progress.rs`).

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Progress ID tag for remote progress messages (`*b"FERP"`).
pub const PROGRESS_ID_REMOTE_PROGRESS: [4]u8 = ['F', 'E', 'R', 'P'];

/// Progress identifiers used during fetch operations.
pub enum ProgressId {
    /// Progress reported by the remote server.
    RemoteProgress,

    /// Return the 4-byte progress identifier (`"FERP"`).
    pub fn toBytes(): [4]u8 {
        return switch (_) {
            .RemoteProgress => PROGRESS_ID_REMOTE_PROGRESS,
        };
    }
}

/// Structured information parsed from a Git server sideband progress line
/// such as `"Receiving objects:  42% (21/50)"` or `"Resolving deltas: 21/50"`.
pub struct RemoteProgress {
    /// Action name before `':'`, e.g. `"Receiving objects"` or `"Counting objects"`.
    pub action: []const u8 = "";
    /// Optional percentage between 0 and 100.
    pub percent: u32? = null;
    /// Optional number of items processed so far.
    pub step: usize? = null;
    /// Optional expected total number of items.
    pub max: usize? = null;

    /// Parse a `RemoteProgress` from a remote sideband progress line.
    /// Returns `null` if no `action:` prefix is found or if none of `percent`/`step`/`max` is present.
    pub static fn fromBytes(line: []const u8): RemoteProgress? {
        let cursor = line;
        const parsed = parseProgress(&cursor) ?? return null;
        if (parsed.percent == null && parsed.step == null && parsed.max == null) {
            return null;
        }
        return parsed;
    }

    /// Check equality with another `RemoteProgress`.
    pub fn eql(other: RemoteProgress): bool {
        if (!std.mem.eql(u8, _.action, other.action)) return false;
        if (!optU32Eql(_.percent, other.percent)) return false;
        if (!optUsizeEql(_.step, other.step)) return false;
        if (!optUsizeEql(_.max, other.max)) return false;
        return true;
    }
}

fn optU32Eql(a: u32?, b: u32?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

fn optUsizeEql(a: usize?, b: usize?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

/// Parse a non-empty prefix of ASCII decimal digits as `usize`.
/// Advances `input` past the digit prefix even if the value overflows `usize`.
fn parseNumber(input: *[]const u8): usize? {
    const s = input.*;
    let len: usize = 0;
    while (len < s.len && std.ascii.isDigit(s[len])) {
        len += 1;
    }
    if (len == 0) return null;
    const digits = s[0..len];
    input.* = s[len..];
    return std.fmt.parseInt(usize, digits, 10) catch null;
}

/// Advance `input` to the first ASCII digit, or to the end of `input` if none exists.
fn skipUntilDigitOrToEnd(input: *[]const u8) {
    const s = input.*;
    let pos: usize = 0;
    while (pos < s.len && !std.ascii.isDigit(s[pos])) {
        pos += 1;
    }
    input.* = s[pos..];
}

/// Find and parse the next ASCII decimal number only if immediately followed by `'%'`.
/// Restores `input` if the next number is not followed by `'%'`.
fn nextOptionalPercentage(input: *[]const u8): u32? {
    const before = input.*;
    skipUntilDigitOrToEnd(input);
    const num = parseNumber(input) ?? return null;
    if (input.*.len > 0 && input.*[0] == '%') {
        input.* = input.*[1..];
        if (num > std.math.maxInt(u32)) return null;
        return @intCast(num);
    }
    input.* = before;
    return null;
}

/// Find and parse the next ASCII decimal number, if any.
fn nextOptionalNumber(input: *[]const u8): usize? {
    skipUntilDigitOrToEnd(input);
    return parseNumber(input);
}

/// Parse a remote progress line with a non-empty action before `':'`.
fn parseProgress(line: *[]const u8): RemoteProgress? {
    const s = line.*;
    const colon = std.mem.indexOfScalar(u8, s, ':') ?? return null;
    if (colon == 0) return null;
    const action = s[0..colon];
    line.* = s[colon..];
    const percent = nextOptionalPercentage(line);
    const step = nextOptionalNumber(line);
    const max = nextOptionalNumber(line);
    return RemoteProgress {
        action: action,
        percent: percent,
        step: step,
        max: max,
    };
}

/// Concrete progress tracker receiving translated remote sideband progress and error lines.
/// Mirrors `RemoteProgress::translate_to_progress`.
pub struct ProgressSink {
    pub name: ([]u8)? = null;
    pub step: usize = 0;
    pub max: usize? = null;
    pub failed: bool = false;
    pub fail_message: ([]u8)? = null;
    pub updates_count: usize = 0;

    /// Construct a fresh `ProgressSink` with an optional initial prefix name (e.g. `"remote"`).
    pub static fn init(alloc: std.mem.Allocator, initial_name: ([]const u8)?): ProgressSink {
        let owned: ([]u8)? = null;
        if (n := initial_name) {
            owned = unsafe { alloc.dupe(u8, n) } catch null;
        }
        return ProgressSink { name: owned };
    }

    /// Format `"<prefix>: <action>"` if a current name exists, or `"<action>"` otherwise.
    static fn formatProgressName(alloc: std.mem.Allocator, current: ([]const u8)?, action: []const u8): ([]u8)? {
        if (cur := current) {
            const prefix = if (colon := std.mem.indexOfScalar(u8, cur, ':'))
                cur[0..colon]
            else
                cur;
            let out = OwnedBytes.init(alloc);
            out.appendSlice(prefix) catch return null;
            out.appendSlice(": ") catch return null;
            out.appendSlice(action) catch return null;
            return out.toOwnedSlice() catch null;
        }
        return unsafe { alloc.dupe(u8, action) } catch null;
    }

    /// Set the current progress name.
    pub fn setName(*_, alloc: std.mem.Allocator, new_name: []const u8) {
        const copy = unsafe { alloc.dupe(u8, new_name) } catch return;
        if (old := _.name) unsafe { alloc.free(old); }
        _.name = copy;
    }

    /// Record a failure message.
    pub fn fail(*_, alloc: std.mem.Allocator, msg: []const u8) {
        _.failed = true;
        const copy = unsafe { alloc.dupe(u8, msg) } catch return;
        if (old := _.fail_message) unsafe { alloc.free(old); }
        _.fail_message = copy;
    }

    /// Translate a sideband message (`is_error`, `text`) into progress updates on this sink.
    /// Mirrors `RemoteProgress::translate_to_progress`.
    pub fn translateToProgress(*_, alloc: std.mem.Allocator, is_error: bool, text: []const u8) {
        if (is_error) {
            // Ignore empty keep-alive packets sent with 'sideband-all'.
            if (text.len > 0) {
                _.fail(alloc, text);
            }
            return;
        }

        _.updates_count += 1;
        if (rp := RemoteProgress.fromBytes(text)) {
            if (formatted := ProgressSink.formatProgressName(alloc, _.name, rp.action)) {
                if (old := _.name) unsafe { alloc.free(old); }
                _.name = formatted;
            }
            _.max = rp.max;
            if (s := rp.step) {
                _.step = s;
            }
        } else {
            if (formatted := ProgressSink.formatProgressName(alloc, _.name, text)) {
                if (old := _.name) unsafe { alloc.free(old); }
                _.name = formatted;
            }
        }
    }

    /// Free owned strings.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (n := _.name) {
            unsafe { alloc.free(n); }
            _.name = null;
        }
        if (f := _.fail_message) {
            unsafe { alloc.free(f); }
            _.fail_message = null;
        }
    }
}
