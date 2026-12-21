// FTP control response parser, status code classification, and FTPError types.
import { isDigit, trim } from "cap:ascii";
const std = @import("std");

import { ManagedVec } from "cap:col";

pub const FtpErrorKind = error{
    FtpProtocolError,
    FtpTimeout,
    FtpClosed,
    FtpAuthFailed,
    FtpTransferFailed,
    FtpInvalidResponse,
    FtpUnsafePath,
    FtpHostMismatch,
    FtpListingTooLarge,
    FtpInvalidPasvResponse,
    FtpInvalidEpsvResponse,
    FtpNotConnected,
};

pub struct FTPResponse {
    code: u16,
    message: []const u8,
    owned_allocator: std.mem.Allocator? = null,

    pub static fn init(code: u16, msg: []const u8): FTPResponse {
        return FTPResponse{
            code: code,
            message: msg,
            owned_allocator: null,
        };
    }

    pub static fn initOwned(allocator: std.mem.Allocator, code: u16, msg: []const u8): !FTPResponse {
        const dup = try unsafe { allocator.dupe(u8, msg) };
        return FTPResponse{
            code: code,
            message: dup,
            owned_allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (alloc := _.owned_allocator) {
            unsafe { alloc.free(_.message); }
            _.owned_allocator = null;
        }
    }

    pub fn isPositiveCompletion(): bool {
        return positiveCompletion(_.code);
    }

    pub fn isPositiveIntermediate(): bool {
        return positiveIntermediate(_.code);
    }

    pub fn isPositivePreliminary(): bool {
        return positivePreliminary(_.code);
    }

    pub fn isTransientNegative(): bool {
        return _.code >= 400 and _.code < 500;
    }

    pub fn isPermanentNegative(): bool {
        return _.code >= 500 and _.code < 600;
    }
}

pub struct FTPError {
    code: u16,
    message: []const u8,
    owned_allocator: std.mem.Allocator? = null,

    pub static fn init(code: u16, msg: []const u8): FTPError {
        return FTPError{
            code: code,
            message: msg,
            owned_allocator: null,
        };
    }

    pub static fn fromResponse(allocator: std.mem.Allocator, res: FTPResponse): !FTPError {
        const dup = try unsafe { allocator.dupe(u8, res.message) };
        return FTPError{
            code: res.code,
            message: dup,
            owned_allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (alloc := _.owned_allocator) {
            unsafe { alloc.free(_.message); }
            _.owned_allocator = null;
        }
    }
}

pub struct ParsedResponse {
    messages: std.ArrayListUnmanaged([]u8) = .empty,
    rest: []u8,
    allocator: std.mem.Allocator,

    pub fn deinit(*_) {
        for (m of _.messages.items) {
            unsafe { _.allocator.free(m); }
        }
        _.messages.deinit(_.allocator);
        unsafe { _.allocator.free(_.rest); }
    }

    pub fn count(): usize {
        return _.messages.items.len;
    }

    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.messages.items.len) return null;
        return _.messages.items[idx];
    }
}

/// Return true if a line starts with 3 digits followed by end-of-line or space.
pub fn isSingleLine(line: []const u8): bool {
    if (line.len < 3) return false;
    if (!isDigit(line[0]) or !isDigit(line[1]) or !isDigit(line[2])) return false;
    return line.len == 3 or line[3] == ' ';
}

/// Return true if a line starts with 3 digits followed by '-'.
pub fn isMultiline(line: []const u8): bool {
    if (line.len < 4) return false;
    return isDigit(line[0]) and isDigit(line[1]) and isDigit(line[2]) and line[3] == '-';
}

/// Return true if an FTP return code describes a positive preliminary reply (1xx).
pub fn positivePreliminary(code: u16): bool {
    return code >= 100 and code < 200;
}

/// Return true if an FTP return code describes a positive completion (2xx).
pub fn positiveCompletion(code: u16): bool {
    return code >= 200 and code < 300;
}

/// Return true if an FTP return code describes a positive intermediate response (3xx).
pub fn positiveIntermediate(code: u16): bool {
    return code >= 300 and code < 400;
}

/// Extract the 3-digit numeric FTP status code from a response message.
pub fn parseResponseCode(msg: []const u8): u16? {
    if (msg.len < 3) return null;
    if (!isDigit(msg[0]) or !isDigit(msg[1]) or !isDigit(msg[2])) return null;
    const d0: u16 = msg[0] - '0';
    const d1: u16 = msg[1] - '0';
    const d2: u16 = msg[2] - '0';
    return d0 * 100 + d1 * 10 + d2;
}

fn matchesClosingToken(line: []const u8, token: [3]u8): bool {
    if (line.len < 3) return false;
    if (line[0] != token[0] or line[1] != token[1] or line[2] != token[2]) return false;
    return line.len == 3 or line[3] == ' ';
}

fn joinLines(allocator: std.mem.Allocator, lines: []const []const u8, trailing_lf: bool): ![]u8 {
    let total: usize = 0;
    for (idx of 0..lines.len) {
        total += lines[idx].len;
        if (idx + 1 < lines.len or trailing_lf) total += 1;
    }
    let out = try unsafe { allocator.alloc(u8, total) };
    let pos: usize = 0;
    for (idx of 0..lines.len) {
        const l = lines[idx];
        @memcpy(out[pos .. pos + l.len], l);
        pos += l.len;
        if (idx + 1 < lines.len or trailing_lf) {
            out[pos] = '\n';
            pos += 1;
        }
    }
    return out;
}

/// Parse an FTP control response as a collection of complete single- or multiline messages.
/// Incomplete trailing multiline responses are returned in `rest`.
/// Converts all CRLF sequences to LF and skips blank lines.
pub fn parseControlResponse(allocator: std.mem.Allocator, text: []const u8): !ParsedResponse {
    let non_blank = ManagedVec<[]const u8>.init(allocator);

    let start: usize = 0;
    let i: usize = 0;
    while (i <= text.len) {
        const at_end = (i == text.len);
        const is_lf = (!at_end and text[i] == '\n');
        if (at_end or is_lf) {
            let line = text[start..i];
            if (line.len > 0 and line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            if (trim(line).len > 0) {
                try non_blank.push(line);
            }
            start = i + 1;
        }
        i += 1;
    }

    let messages = ManagedVec<[]u8>.init(allocator);
    errdefer {
        for (m of messages.items) unsafe { allocator.free(m); }
        messages.deinit();
    }

    let has_open_group = false;
    let group_token: [3]u8 = [0, 0, 0];
    let group_start: usize = 0;

    let idx: usize = 0;
    while (idx < non_blank.items.len) {
        const line = non_blank.items[idx];
        if (!has_open_group) {
            if (isMultiline(line)) {
                group_token[0] = line[0];
                group_token[1] = line[1];
                group_token[2] = line[2];
                group_start = idx;
                has_open_group = true;
            } else if (isSingleLine(line)) {
                const dup = try unsafe { allocator.dupe(u8, line) };
                try messages.push(dup);
            }
        } else if (matchesClosingToken(line, group_token)) {
            has_open_group = false;
            const joined = try joinLines(allocator, non_blank.items[group_start .. idx + 1], false);
            try messages.push(joined);
        }
        idx += 1;
    }

    const rest = if (has_open_group)
        try joinLines(allocator, non_blank.items[group_start..], true)
    else
        try unsafe { allocator.dupe(u8, "") };

    return ParsedResponse{
        .messages = messages,
        .rest = rest,
        .allocator = allocator,
    };
}
