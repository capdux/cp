// POSIX shell command-line parser for `gix-command` (1:1 port of `src/parse.rs`).
const std = @import("std");
import { ManagedVec } from "cap:col";

import { isAlpha, isAlnum } from "cap:ascii";

/// A key-value environment variable pair.
pub struct EnvEntry {
    pub key: []const u8,
    pub value: []const u8,
}

/// The result of `commandLine()`.
pub struct Outcome {
    /// Leading environment assignments, without the separating `=`. Names are ASCII shell identifiers.
    pub env: std.ArrayList(EnvEntry),
    /// The command to execute.
    pub command: []u8,
    /// The arguments to pass to the command.
    pub args: std.ArrayList([]u8),

    /// Release all heap memory owned by this `Outcome`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (entry of _.env.items) {
            unsafe { alloc.free(entry.key); }
            unsafe { alloc.free(entry.value); }
        }
        _.env.deinit(alloc);
        unsafe { alloc.free(_.command); }
        for (arg of _.args.items) {
            unsafe { alloc.free(arg); }
        }
        _.args.deinit(alloc);
    }
}

/// The error returned when a command line cannot be parsed into a command.
pub error ParseError {
    /// A quote was opened but never closed.
    MissingClosingQuote,
    /// An unquoted backslash was not followed by a byte to escape.
    MissingEscapedByte,
    /// The input contains no command to execute.
    MissingCommand,
    /// The command, an argument, or an environment value cannot be represented as an OS string.
    UnrepresentableOsString,
    OutOfMemory,
}

/// Human-readable message for a `ParseError` variant.
pub fn parseErrorMessage(err: ParseError): []const u8 {
    return switch (err) {
        ParseError.MissingClosingQuote => "missing closing quote",
        ParseError.MissingEscapedByte => "missing byte after escape",
        ParseError.MissingCommand => "missing command",
        ParseError.UnrepresentableOsString => "command, argument, or environment value cannot be represented as an OS string",
        ParseError.OutOfMemory => "out of memory",
    };
}

enum Quote {
    Single,
    Double,
}

/// A parsed shell word.
struct Word {
    value: []u8,
    /// The byte offset of the unquoted `=` within `value`, if it follows a valid shell identifier.
    assignment_separator: usize?,
}

/// Split `input` into leading environment assignments and the command with its arguments.
///
/// Whitespace, quotes, escapes, line continuations, and comments follow POSIX `sh` word-splitting rules.
/// Shell expansions and operators are not interpreted. An assignment is recognized only when its name
/// is an unquoted shell identifier. Assignment-only input is rejected with `MissingCommand`.
pub fn commandLine(alloc: std.mem.Allocator, input: []const u8): !Outcome {
    let words = parseWords(alloc, input)?;
    defer {
        for (w of words.items) {
            unsafe { alloc.free(w.value); }
        }
        words.deinit(alloc);
    }

    let assignment_count: usize = 0;
    while (assignment_count < words.items.len && words.items[assignment_count].assignment_separator != null) {
        assignment_count += 1;
    }

    if (assignment_count >= words.items.len) {
        return ParseError.MissingCommand;
    }

    let env = ManagedVec<EnvEntry>.init(alloc);
    errdefer {
        for (e of env.items) {
            unsafe { alloc.free(e.key); }
            unsafe { alloc.free(e.value); }
        }
        env.deinit();
    }

    let i: usize = 0;
    while (i < assignment_count) : (i += 1) {
        const w = words.items[i];
        const sep = w.assignment_separator.?;
        const k = unsafe { alloc.dupe(u8, w.value[0..sep]) }?;
        errdefer { unsafe { alloc.free(k); } }
        const v = unsafe { alloc.dupe(u8, w.value[sep + 1..]) }?;
        errdefer { unsafe { alloc.free(v); } }
        env.push(EnvEntry{ .key = k, .value = v })?;
    }

    const command = unsafe { alloc.dupe(u8, words.items[assignment_count].value) }?;
    errdefer { unsafe { alloc.free(command); } }

    let args = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (a of args.items) unsafe { alloc.free(a); }
        args.deinit();
    }

    let j: usize = assignment_count + 1;
    while (j < words.items.len) : (j += 1) {
        const dup = unsafe { alloc.dupe(u8, words.items[j].value) }?;
        args.push(dup)?;
    }

    return Outcome{
        .env = env,
        .command = command,
        .args = args,
    };
}

/// Split `input` into shell arguments (without separating leading environment assignments).
pub fn arguments(alloc: std.mem.Allocator, input: []const u8): !std.ArrayList([]u8) {
    let words = parseWords(alloc, input)?;
    defer words.deinit(alloc);

    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (a of out.items) unsafe { alloc.free(a); }
        out.deinit(alloc);
    }
    for (w of words.items) {
        out.append(alloc, w.value)?;
    }
    return out;
}

/// Core POSIX shell word-splitting state machine.
fn parseWords(alloc: std.mem.Allocator, input: []const u8): !std.ArrayList(Word) {
    let words: std.ArrayList(Word) = .empty;
    errdefer {
        for (w of words.items) unsafe { alloc.free(w.value); }
        words.deinit(alloc);
    }

    let value: std.ArrayList(u8) = .empty;
    defer value.deinit(alloc);

    let assignment_possible = true;
    let assignment_separator: usize? = null;
    let word_started = false;
    let quote: Quote? = null;

    let pos: usize = 0;
    while (pos < input.len) {
        const byte = input[pos];
        pos += 1;

        if (q := quote) {
            switch (q) {
                Quote.Single => {
                    if (byte == '\'') {
                        quote = null;
                    } else {
                        value.append(alloc, byte)?;
                    }
                },
                Quote.Double => {
                    if (byte == '"') {
                        quote = null;
                    } else if (byte == '\\') {
                        if (pos >= input.len) {
                            return ParseError.MissingClosingQuote;
                        }
                        const next = input[pos];
                        pos += 1;
                        if (next == '\n') {
                            // Line continuation inside double quotes: drop both bytes.
                        } else if (next == '$' || next == '`' || next == '"' || next == '\\') {
                            value.append(alloc, next)?;
                        } else {
                            value.append(alloc, '\\')?;
                            value.append(alloc, next)?;
                        }
                    } else {
                        value.append(alloc, byte)?;
                    }
                },
            }
        } else {
            if (byte == ' ' || byte == '\t' || byte == '\n') {
                if (word_started) {
                    const owned = value.toOwnedSlice(alloc)?;
                    words.append(alloc, Word{
                        .value = owned,
                        .assignment_separator = assignment_separator,
                    })?;
                    assignment_possible = true;
                    assignment_separator = null;
                    word_started = false;
                }
            } else if (byte == '#' && !word_started) {
                while (pos < input.len && input[pos] != '\n') {
                    pos += 1;
                }
                if (pos < input.len && input[pos] == '\n') {
                    pos += 1;
                }
            } else if (byte == '\'') {
                assignment_possible = false;
                quote = Quote.Single;
                word_started = true;
            } else if (byte == '"') {
                assignment_possible = false;
                quote = Quote.Double;
                word_started = true;
            } else if (byte == '\\') {
                if (pos >= input.len) {
                    return ParseError.MissingEscapedByte;
                }
                const next = input[pos];
                pos += 1;
                if (next != '\n') {
                    assignment_possible = false;
                    word_started = true;
                    value.append(alloc, next)?;
                }
            } else {
                word_started = true;
                pushUnquoted(alloc, &value, &assignment_possible, &assignment_separator, byte)?;
            }
        }
    }

    if (quote != null) {
        return ParseError.MissingClosingQuote;
    }
    if (word_started) {
        const owned = value.toOwnedSlice(alloc)?;
        words.append(alloc, Word{
            .value = owned,
            .assignment_separator = assignment_separator,
        })?;
    }
    return words;
}

/// Append an unquoted byte while tracking whether the word starts with a valid shell
/// assignment name and where its `=` occurs.
fn pushUnquoted(
    alloc: std.mem.Allocator,
    value: *std.ArrayList(u8),
    assignment_possible: *bool,
    assignment_separator: *(usize?),
    byte: u8,
): !void {
    if (assignment_separator.* == null && assignment_possible.*) {
        if (value.items.len == 0) {
            assignment_possible.* = (byte == '_' || isAlpha(byte));
        } else if (byte == '=') {
            assignment_separator.* = value.items.len;
        } else if (byte != '_' && !isAlnum(byte)) {
            assignment_possible.* = false;
        }
    }
    value.append(alloc, byte)?;
}
