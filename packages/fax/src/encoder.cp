// CCITT Group 4 (T.6) encoder — 1:1 port of crates.io/fax@0.3.0 src/encoder.rs.
const std = @import("std");
import {
    Color,
    Bits,
    Mode,
    EDFB_HALF,
    VecWriter,
    Transitions,
} from "./types.cp";
import {
    BLACK_ENTRIES,
    WHITE_ENTRIES,
    modeEncode,
} from "./bitmaps.cp";

fn absdiff(a: u32, b: u32): u32 {
    if (a > b) {
        return a - b;
    }
    return b - a;
}

fn writeRunEntry(writer: *VecWriter, color: Color, n: u32): !void {
    const idx: usize = if (n >= 64) @intCast(63 + n / 64) else @intCast(n);
    const entry = switch (color) {
        .White => WHITE_ENTRIES[idx],
        .Black => BLACK_ENTRIES[idx],
    };
    try writer.write(entry.bits);
}

/// Encodes a run length `n` of `color` using CCITT T.4 make-up and terminating codes.
pub fn encodeColor(writer: *VecWriter, color: Color, run_len: u32): !void {
    let n = run_len;
    while (n >= 2560) {
        try writeRunEntry(writer, color, 2560);
        n -= 2560;
    }
    if (n >= 64) {
        const d: u32 = n & ~@as(u32, 63);
        try writeRunEntry(writer, color, d);
        n -= d;
    }
    try writeRunEntry(writer, color, n);
}

/// CCITT Group 4 (T.6 2D) fax encoder, mirroring `fax::encoder::Encoder`.
pub struct Encoder {
    pub alloc: std.mem.Allocator,
    pub writer: VecWriter,
    pub reference: std.ArrayList(u32),
    pub current: std.ArrayList(u32),

    /// Creates a new Group 4 `Encoder` backed by a `VecWriter`.
    pub static fn new(alloc: std.mem.Allocator): Encoder {
        return Encoder {
            alloc: alloc,
            writer: VecWriter.new(alloc),
            reference: std.ArrayList(u32).empty,
            current: std.ArrayList(u32).empty,
        };
    }

    /// Releases all buffers owned by the encoder.
    pub fn deinit(*_) {
        _.writer.deinit();
        _.reference.deinit(_.alloc);
        _.current.deinit(_.alloc);
    }

    /// Encodes a single scanline of `Color` pixels of length `width`.
    pub fn encodeLine(*_, line_pels: []const Color, width: u32): !void {
        // Extract transition positions from the pixel slice.
        let pel_transitions = std.ArrayList(u32).empty;
        defer pel_transitions.deinit(_.alloc);

        let prev_c = Color.White;
        const limit: usize = if (line_pels.len < @as(usize, width)) line_pels.len else @intCast(width);
        for (i of 0..limit) {
            if (line_pels[i] != prev_c) {
                try pel_transitions.append(_.alloc, @intCast(i));
                prev_c = line_pels[i];
            }
        }

        let pel_idx: usize = 0;
        let color = Color.White;
        let transitions = Transitions.new(_.reference.items);
        let a0: u32 = 0;
        let start_of_line = true;
        _.current.clearRetainingCapacity();

        while (a0 < width) {
            let a1: u32 = width;
            if (pel_idx < pel_transitions.items.len) {
                a1 = pel_transitions.items[pel_idx];
                pel_idx += 1;
                try _.current.append(_.alloc, a1);
            }

            while (true) {
                transitions.seekBack(a0);
                const b1 = transitions.nextColor(a0, color.invert(), start_of_line) orelse width;
                const b2_opt = transitions.peek();
                start_of_line = false;

                if (b2_opt != null and b2_opt.? < a1) {
                    const b2 = b2_opt.?;
                    const bits = modeEncode(Mode { Pass: {} }).?;
                    try _.writer.write(bits);
                    transitions.skip(1);
                    a0 = b2;
                    continue;
                } else if (absdiff(a1, b1) <= 3) {
                    const delta: i8 = @intCast(@as(i32, @intCast(a1)) - @as(i32, @intCast(b1)));
                    const bits = modeEncode(Mode { Vertical: delta }).?;
                    try _.writer.write(bits);
                    a0 = a1;
                    color = color.invert();
                } else {
                    let a2: u32 = width;
                    if (pel_idx < pel_transitions.items.len) {
                        a2 = pel_transitions.items[pel_idx];
                        pel_idx += 1;
                        try _.current.append(_.alloc, a2);
                    }
                    const a0a1: u32 = if (a1 >= a0) a1 - a0 else 0;
                    const a1a2: u32 = if (a2 >= a1) a2 - a1 else 0;
                    const bits = modeEncode(Mode { Horizontal: {} }).?;
                    try _.writer.write(bits);
                    const c = if (a0 + a1 == 0) Color.White else color;
                    try encodeColor(&_.writer, c, a0a1);
                    try encodeColor(&_.writer, c.invert(), a1a2);
                    a0 = a2;
                }
                break;
            }
        }

        const tmp = _.reference;
        _.reference = _.current;
        _.current = tmp;
    }

    /// Writes the EOFB marker (two consecutive 12-bit EOLs), pads to a byte boundary,
    /// and returns the encoded byte buffer.
    pub fn finish(*_): ![]u8 {
        try _.writer.write(EDFB_HALF);
        try _.writer.write(EDFB_HALF);
        return _.writer.finish();
    }
}
