const std = @import("std");

pub const SCORE_CONTINUE_MATCH: f64 = 1.0;
pub const SCORE_SPACE_WORD_JUMP: f64 = 0.9;
pub const SCORE_NON_SPACE_WORD_JUMP: f64 = 0.8;
pub const SCORE_CHARACTER_JUMP: f64 = 0.17;
pub const SCORE_TRANSPOSITION: f64 = 0.1;
pub const PENALTY_SKIPPED: f64 = 0.999;
pub const PENALTY_CASE_MISMATCH: f64 = 0.9999;
pub const PENALTY_DISTANCE_FROM_START: f64 = 0.9;
pub const PENALTY_NOT_COMPLETE: f64 = 0.99;

pub fn isGapChar(c: u8): bool {
    return switch (c) {
        '\\', '/', '_', '+', '.', '#', '"', '@', '[', '(', '{', '&' => true,
        else => false,
    };
}

pub fn isSpaceChar(c: u8): bool {
    return switch (c) {
        ' ', '\t', '\n', '\r', '\x0b', '\x0c', '-' => true,
        else => false,
    };
}

pub fn countGaps(slice: []const u8): usize {
    let n: usize = 0;
    for (c of slice) {
        if (isGapChar(c)) n += 1;
    }
    return n;
}

pub fn countSpaces(slice: []const u8): usize {
    let n: usize = 0;
    for (c of slice) {
        if (isSpaceChar(c)) n += 1;
    }
    return n;
}

pub fn formatInputAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, input.len) };
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const c = input[i];
        if (isSpaceChar(c)) {
            out[i] = ' ';
        } else if (c >= 'A' && c <= 'Z') {
            out[i] = c + 32;
        } else {
            out[i] = c;
        }
    }
    return out;
}

fn indexOfCharFrom(haystack: []const u8, needle: u8, start: usize): usize? {
    let i = start;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) return i;
    }
    return null;
}

fn powPenalty(base: f64, exp: usize): f64 {
    if (exp == 0) return 1.0;
    return std.math.pow(f64, base, @as(f64, @floatFromInt(exp)));
}

const MemoTable = struct {
    pub cols: usize,
    pub values: []f64,
    pub visited: []bool,

    pub static fn init(alloc: std.mem.Allocator, rows: usize, cols: usize): !MemoTable {
        const total = (rows + 1) * (cols + 1);
        let values = try unsafe { alloc.alloc(f64, total) };
        let visited = try unsafe { alloc.alloc(bool, total) };
        @memset(values, 0.0);
        @memset(visited, false);
        return MemoTable{
            cols: cols + 1,
            values: values,
            visited: visited,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.values); }
        unsafe { alloc.free(_.visited); }
    }

    pub fn get(sIdx: usize, aIdx: usize): f64? {
        const pos = sIdx * _.cols + aIdx;
        if (pos >= _.visited.len || !_.visited[pos]) return null;
        return _.values[pos];
    }

    pub fn set(*_, sIdx: usize, aIdx: usize, val: f64) {
        const pos = sIdx * _.cols + aIdx;
        if (pos < _.visited.len) {
            _.visited[pos] = true;
            _.values[pos] = val;
        }
    }
};

fn commandScoreInner(
    text: []const u8,
    abbreviation: []const u8,
    lowerText: []const u8,
    lowerAbbreviation: []const u8,
    stringIndex: usize,
    abbreviationIndex: usize,
    memo: *MemoTable,
): f64 {
    if (abbreviationIndex == abbreviation.len) {
        if (stringIndex == text.len) {
            return SCORE_CONTINUE_MATCH;
        }
        return PENALTY_NOT_COMPLETE;
    }

    if (cached := memo.get(stringIndex, abbreviationIndex)) {
        return cached;
    }

    const abbreviationChar = lowerAbbreviation[abbreviationIndex];
    let indexOpt = indexOfCharFrom(lowerText, abbreviationChar, stringIndex);
    let highScore: f64 = 0.0;

    while (indexOpt != null) {
        const index = indexOpt.?;
        let score = commandScoreInner(
            text,
            abbreviation,
            lowerText,
            lowerAbbreviation,
            index + 1,
            abbreviationIndex + 1,
            memo,
        );

        if (score > highScore) {
            if (index == stringIndex) {
                score *= SCORE_CONTINUE_MATCH;
            } else if (index > 0 && isGapChar(text[index - 1])) {
                score *= SCORE_NON_SPACE_WORD_JUMP;
                if (stringIndex > 0 && index - 1 > stringIndex) {
                    const wordBreaks = countGaps(text[stringIndex..(index - 1)]);
                    if (wordBreaks > 0) {
                        score *= powPenalty(PENALTY_SKIPPED, wordBreaks);
                    }
                }
            } else if (index > 0 && isSpaceChar(text[index - 1])) {
                score *= SCORE_SPACE_WORD_JUMP;
                if (stringIndex > 0 && index - 1 > stringIndex) {
                    const spaceBreaks = countSpaces(text[stringIndex..(index - 1)]);
                    if (spaceBreaks > 0) {
                        score *= powPenalty(PENALTY_SKIPPED, spaceBreaks);
                    }
                }
            } else {
                score *= SCORE_CHARACTER_JUMP;
                if (stringIndex > 0 && index > stringIndex) {
                    score *= powPenalty(PENALTY_SKIPPED, index - stringIndex);
                }
            }

            if (text[index] != abbreviation[abbreviationIndex]) {
                score *= PENALTY_CASE_MISMATCH;
            }
        }

        const hasNextAbbr = abbreviationIndex + 1 < lowerAbbreviation.len;
        const hasPrevChar = index > 0;
        if (hasNextAbbr && hasPrevChar) {
            const prevLower = lowerText[index - 1];
            const nextAbbrLower = lowerAbbreviation[abbreviationIndex + 1];
            const curAbbrLower = lowerAbbreviation[abbreviationIndex];
            const cond1 = (score < SCORE_TRANSPOSITION) && (prevLower == nextAbbrLower);
            const cond2 = (nextAbbrLower == curAbbrLower) && (prevLower != curAbbrLower);
            if (cond1 || cond2) {
                const transposedScore = commandScoreInner(
                    text,
                    abbreviation,
                    lowerText,
                    lowerAbbreviation,
                    index + 1,
                    abbreviationIndex + 2,
                    memo,
                );
                if (transposedScore * SCORE_TRANSPOSITION > score) {
                    score = transposedScore * SCORE_TRANSPOSITION;
                }
            }
        }

        if (score > highScore) {
            highScore = score;
        }

        indexOpt = indexOfCharFrom(lowerText, abbreviationChar, index + 1);
    }

    memo.set(stringIndex, abbreviationIndex, highScore);
    return highScore;
}

pub fn commandScore(
    alloc: std.mem.Allocator,
    text: []const u8,
    abbreviation: []const u8,
    aliases: []const []const u8,
): !f64 {
    let combinedBuf: ([]u8)? = null;
    let targetText: []const u8 = text;

    if (aliases.len > 0) {
        let totalLen = text.len;
        for (a of aliases) {
            totalLen += 1 + a.len;
        }
        let buf = try unsafe { alloc.alloc(u8, totalLen) };
        let pos: usize = 0;
        @memcpy(buf[pos..(pos + text.len)], text);
        pos += text.len;
        for (a of aliases) {
            buf[pos] = ' ';
            pos += 1;
            @memcpy(buf[pos..(pos + a.len)], a);
            pos += a.len;
        }
        combinedBuf = buf;
        targetText = buf;
    }
    defer {
        if (buf := combinedBuf) unsafe { alloc.free(buf); }
    }

    const lowerText = try formatInputAlloc(alloc, targetText);
    defer { unsafe { alloc.free(lowerText); } }
    const lowerAbbr = try formatInputAlloc(alloc, abbreviation);
    defer { unsafe { alloc.free(lowerAbbr); } }

    let memo = try MemoTable.init(alloc, targetText.len, abbreviation.len);
    defer memo.deinit(alloc);

    return commandScoreInner(
        targetText,
        abbreviation,
        lowerText,
        lowerAbbr,
        0,
        0,
        &memo,
    );
}

pub fn defaultFilter(
    alloc: std.mem.Allocator,
    value: []const u8,
    search: []const u8,
    keywords: []const []const u8,
): f64 {
    if (value.len == 0) return 0.0;
    return commandScore(alloc, value, search, keywords) catch 0.0;
}
