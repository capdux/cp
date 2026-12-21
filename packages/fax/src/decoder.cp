// CCITT Group 3 and Group 4 fax decoders — 1:1 port of crates.io/fax@0.3.0 src/decoder.rs.
const std = @import("std");
import {
    Color,
    Bits,
    Mode,
    ByteReader,
    Transitions,
} from "./types.cp";
import {
    modeDecode,
    blackDecode,
    whiteDecode,
} from "./bitmaps.cp";

fn withMarkup(is_black: bool, reader: *ByteReader): u32? {
    let sum: u32 = 0;
    while (true) {
        const maybe_n: u16? = if (is_black) blackDecode(reader) else whiteDecode(reader);
        const n = maybe_n orelse return null;
        const add_res = @addWithOverflow(sum, @as(u32, n));
        if (add_res[1] != 0) {
            return null;
        }
        sum = add_res[0];
        if (n < 64) {
            return sum;
        }
    }
}

fn colored(current: Color, reader: *ByteReader): u32? {
    return switch (current) {
        .Black => withMarkup(true, reader),
        .White => withMarkup(false, reader),
    };
}

/// Iterator that converts a list of color-change transition positions into `width` pixel colors.
///
/// Mirrors `fax::decoder::pels`.
pub struct PelIter {
    pub transitions: []const u32,
    pub width: u32,
    pub x: u32,
    pub idx: usize,
    pub color: Color,

    pub static fn new(transitions: []const u32, width: u32): PelIter {
        return PelIter {
            transitions: transitions,
            width: width,
            x: 0,
            idx: 0,
            color: Color.White,
        };
    }

    pub fn next(*_): Color? {
        if (_.x >= _.width) {
            return null;
        }
        while (_.idx < _.transitions.len and _.transitions[_.idx] <= _.x) {
            _.color = _.color.invert();
            _.idx += 1;
        }
        _.x += 1;
        return _.color;
    }
}

/// Turn a list of color-changing positions into a pixel color iterator of length `width`.
pub fn pels(line: []const u32, width: u32): PelIter {
    return PelIter.new(line, width);
}

/// Status returned by `Group3Decoder.advance` and `Group4Decoder.advance`.
pub enum DecodeStatus {
    Incomplete,
    End,
}

/// A decoded scanline view holding transition positions and image width.
pub struct Line {
    pub transitions: []const u32,
    pub width: u32,

    pub fn pels(): PelIter {
        return PelIter.new(_.transitions, _.width);
    }
}

/// Check if the next bits form an EOL marker (possibly preceded by 0-7 zero fill bits).
///
/// An EOL is `000000000001` (11 zeros + 1). No valid run-length code has more than
/// 7 leading zeros, so 9 consecutive zero bits guarantees fill + EOL or bare EOL.
fn isEolAhead(reader: *const ByteReader): bool {
    if (v := reader.peek(9)) {
        return v == 0;
    }
    return false;
}

/// Skip zero fill bits and consume the EOL marker (`000000000001`).
fn skipToEol(reader: *ByteReader): !void {
    while (true) {
        if (bit := reader.peek(1)) {
            if (bit == 0) {
                reader.consume(1);
                continue;
            }
            reader.consume(1);
            return;
        }
        return error.InvalidEol;
    }
}

/// Incremental CCITT Group 3 (T.4 1D) decoder, mirroring `fax::decoder::Group3Decoder`.
pub struct Group3Decoder {
    pub alloc: std.mem.Allocator,
    pub reader: ByteReader,
    pub current: std.ArrayList(u32),

    pub static fn new(alloc: std.mem.Allocator, input: []const u8): !Group3Decoder {
        let reader = ByteReader.new(input);
        try skipToEol(&reader);
        return Group3Decoder {
            alloc: alloc,
            reader: reader,
            current: std.ArrayList(u32).empty,
        };
    }

    pub fn deinit(*_) {
        _.current.deinit(_.alloc);
    }

    pub fn advance(*_): !DecodeStatus {
        _.current.clearRetainingCapacity();
        let a0: u32 = 0;
        let color = Color.White;
        while (true) {
            if (isEolAhead(&_.reader)) {
                break;
            }
            if (p := colored(color, &_.reader)) {
                const add_res = @addWithOverflow(a0, p);
                if (add_res[1] != 0) {
                    return error.InvalidCode;
                }
                a0 = add_res[0];
                try _.current.append(_.alloc, a0);
                color = color.invert();
            } else {
                break;
            }
        }

        try skipToEol(&_.reader);

        // Check for end-of-document (RTC): 6 consecutive EOLs (5 more after the one above).
        for (k of 0..5) {
            * = k;
            if (isEolAhead(&_.reader)) {
                try skipToEol(&_.reader);
            } else {
                return DecodeStatus.Incomplete;
            }
        }
        return DecodeStatus.End;
    }

    pub fn transitions(): []const u32 {
        return _.current.items;
    }
}

/// Callback type for `decodeG3` and `decodeG4`.
pub type LineCallback = *const fn (*anyopaque, []const u32) void;

/// Decode a Group 3 encoded image, collecting each decoded line's transition list.
pub fn decodeG3Lines(alloc: std.mem.Allocator, input: []const u8): !std.ArrayList([]u32) {
    let decoder = try Group3Decoder.new(alloc, input);
    defer decoder.deinit();

    let lines = std.ArrayList([]u32).empty;
    errdefer {
        for (i of 0..lines.items.len) {
            unsafe { alloc.free(lines.items[i]); }
        }
        lines.deinit(alloc);
    }

    while (true) {
        const status = decoder.advance() catch break;
        const copy = try unsafe { alloc.dupe(u32, decoder.transitions()) };
        try lines.append(alloc, copy);
        if (status == DecodeStatus.End) {
            return lines;
        }
    }
    return error.InvalidStream;
}

/// Incremental CCITT Group 4 (T.6 2D) decoder, mirroring `fax::decoder::Group4Decoder`.
pub struct Group4Decoder {
    pub alloc: std.mem.Allocator,
    pub reader: ByteReader,
    pub reference: std.ArrayList(u32),
    pub current: std.ArrayList(u32),
    pub width: u32,

    pub static fn new(alloc: std.mem.Allocator, input: []const u8, width: u32): Group4Decoder {
        return Group4Decoder {
            alloc: alloc,
            reader: ByteReader.new(input),
            reference: std.ArrayList(u32).empty,
            current: std.ArrayList(u32).empty,
            width: width,
        };
    }

    pub fn deinit(*_) {
        _.reference.deinit(_.alloc);
        _.current.deinit(_.alloc);
    }

    pub fn advance(*_): !DecodeStatus {
        let transitions = Transitions.new(_.reference.items);
        let a0: u32 = 0;
        let color = Color.White;
        let start_of_row = true;

        while (true) {
            const m = modeDecode(&_.reader) orelse return error.InvalidCode;
            switch (m) {
                .Pass => {
                    if (start_of_row and color == Color.White) {
                        transitions.pos += 1;
                    } else {
                        if (transitions.nextColor(a0, color.invert(), false) == null) {
                            return error.InvalidCode;
                        }
                    }
                    if (b2 := transitions.next()) {
                        a0 = b2;
                    }
                },
                .Vertical => |delta| {
                    const b1 = transitions.nextColor(a0, color.invert(), start_of_row) orelse _.width;
                    const a1_i64: i64 = @as(i64, b1) + @as(i64, delta);
                    if (a1_i64 < 0 or a1_i64 > @as(i64, _.width)) {
                        break;
                    }
                    const a1: u32 = @intCast(a1_i64);
                    if (a1 < _.width) {
                        try _.current.append(_.alloc, a1);
                    }
                    color = color.invert();
                    a0 = a1;
                    if (delta < 0) {
                        transitions.seekBack(a0);
                    }
                },
                .Horizontal => {
                    const a0a1 = colored(color, &_.reader) orelse return error.InvalidCode;
                    const a1a2 = colored(color.invert(), &_.reader) orelse return error.InvalidCode;
                    const r1 = @addWithOverflow(a0, a0a1);
                    if (r1[1] != 0) {
                        return error.InvalidCode;
                    }
                    const a1 = r1[0];
                    const r2 = @addWithOverflow(a1, a1a2);
                    if (r2[1] != 0) {
                        return error.InvalidCode;
                    }
                    const a2 = r2[0];

                    if (a1 < _.width) {
                        try _.current.append(_.alloc, a1);
                    }
                    if (a2 >= _.width) {
                        break;
                    }
                    try _.current.append(_.alloc, a2);
                    a0 = a2;
                },
                .Extension => {
                    if (_.reader.peek(3) == null) {
                        return error.InvalidCode;
                    }
                    _.reader.consume(3);
                    return error.UnsupportedExtension;
                },
                .EOF => return DecodeStatus.End,
            }
            start_of_row = false;
            if (a0 >= _.width) {
                break;
            }
        }

        const tmp = _.reference;
        _.reference = _.current;
        _.current = tmp;
        _.current.clearRetainingCapacity();

        return DecodeStatus.Incomplete;
    }

    pub fn transition(): []const u32 {
        return _.reference.items;
    }

    pub fn line(): Line {
        return Line {
            transitions: _.reference.items,
            width: _.width,
        };
    }
}

/// Decode a Group 4 encoded image, returning all decoded lines' transition slices.
///
/// Mirrors `fax::decoder::decode_g4`.
pub fn decodeG4Lines(
    alloc: std.mem.Allocator,
    input: []const u8,
    width: u32,
    height: u32?,
): !std.ArrayList([]u32) {
    let decoder = Group4Decoder.new(alloc, input, width);
    defer decoder.deinit();

    let lines = std.ArrayList([]u32).empty;
    errdefer {
        for (i of 0..lines.items.len) {
            unsafe { alloc.free(lines.items[i]); }
        }
        lines.deinit(alloc);
    }

    const max_lines: u32 = height orelse std.math.maxInt(u32);
    let lines_emitted: u32 = 0;

    while (lines_emitted < max_lines) {
        const status = try decoder.advance();
        if (status == DecodeStatus.End) {
            break;
        }
        const copy = try unsafe { alloc.dupe(u32, decoder.transition()) };
        try lines.append(alloc, copy);
        lines_emitted += 1;
    }

    if (h := height) {
        while (lines_emitted < h) {
            const empty_line = try unsafe { alloc.alloc(u32, 0) };
            try lines.append(alloc, empty_line);
            lines_emitted += 1;
        }
    }

    return lines;
}
