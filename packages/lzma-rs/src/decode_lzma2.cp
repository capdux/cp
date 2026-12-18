//! Raw LZMA2 decoder supporting both uncompressed and LZMA-compressed chunks.

const std = @import("std");
import { Error } from "./error.cp";
import { ByteCursor, ByteSink } from "./util.cp";
import { LzAccumBuffer, LzBuffer } from "./lzbuffer.cp";
import { RangeDecoder } from "./decode_rangecoder.cp";
import { DecoderState, LzmaProperties } from "./decode_lzma.cp";

/// Raw decoder for LZMA2 streams.
pub struct Lzma2Decoder {
    allocator: std.mem.Allocator,
    lzma_state: DecoderState,

    /// Creates a new LZMA2 decoder ready for decompressing input chunks.
    pub static fn new(allocator: std.mem.Allocator) -> anyerror!Lzma2Decoder {
        const init_props = LzmaProperties { lc: 0, lp: 0, pb: 0 };
        const st = try DecoderState.new(allocator, init_props, null);
        return Lzma2Decoder {
            allocator: allocator,
            lzma_state: st,
        };
    }

    /// Resets the internal LZMA2 state, reusing existing allocations where possible.
    pub fn reset(*_) -> anyerror!void {
        const init_props = LzmaProperties { lc: 0, lp: 0, pb: 0 };
        try _.lzma_state.resetState(init_props);
    }

    /// Decompresses an LZMA2 stream from `input` into `output`.
    pub fn decompress(*_, input: *ByteCursor, output: *ByteSink) -> anyerror!void {
        let accum = LzBuffer {
            Accum: LzAccumBuffer.fromStream(_.allocator, output, std.math.maxInt(usize)),
        };
        errdefer accum.deinit();

        while (true) {
            const status = input.readU8() catch return error.LzmaError;
            if (status == 0) {
                break;
            } else if (status == 1) {
                // Uncompressed chunk, reset dictionary
                try Lzma2Decoder.parseUncompressed(&accum, input, true);
            } else if (status == 2) {
                // Uncompressed chunk, keep dictionary
                try Lzma2Decoder.parseUncompressed(&accum, input, false);
            } else {
                try _.parseLzma(&accum, input, status);
            }
        }

        try accum.finish();
    }

    fn parseLzma(*_, accum: *LzBuffer, input: *ByteCursor, status: u8) -> anyerror!void {
        if ((status & 0x80) == 0) {
            return error.LzmaError;
        }

        let reset_dict = false;
        let reset_state = false;
        let reset_props = false;
        const ctrl = (status >> 5) & 0x03;
        switch (ctrl) {
            0 => {},
            1 => {
                reset_state = true;
            },
            2 => {
                reset_state = true;
                reset_props = true;
            },
            3 => {
                reset_dict = true;
                reset_state = true;
                reset_props = true;
            },
            else => {},
        }

        const unpacked_lo = input.readU16Be() catch return error.LzmaError;
        const unpacked_size: u64 = ((@as(u64, status & 0x1F) << 16) | @as(u64, unpacked_lo)) + 1;

        const packed_raw = input.readU16Be() catch return error.LzmaError;
        const packed_size: usize = @as(usize, packed_raw) + 1;

        if (reset_dict) {
            switch (accum.*) {
                .Accum => |*a| try a.reset(),
                .Circular => {},
            }
        }

        if (reset_state) {
            let new_props = _.lzma_state.lzma_props;
            if (reset_props) {
                const props = input.readU8() catch return error.LzmaError;
                let pb: u32 = @as(u32, props);
                if (pb >= 225) {
                    return error.LzmaError;
                }
                const lc = pb % 9;
                pb = pb / 9;
                const lp = pb % 5;
                pb = pb / 5;
                if (lc + lp > 4) {
                    return error.LzmaError;
                }
                new_props = LzmaProperties { lc: lc, lp: lp, pb: pb };
            }
            try _.lzma_state.resetState(new_props);
        }

        _.lzma_state.setUnpackedSize(unpacked_size + @as(u64, @intCast(accum.len())));

        let sub_cursor = input.takeSlice(packed_size);
        let rangecoder = RangeDecoder.new(&sub_cursor) catch return error.LzmaError;
        try _.lzma_state.process(accum, &rangecoder);
    }

    static fn parseUncompressed(accum: *LzBuffer, input: *ByteCursor, reset_dict: bool) -> anyerror!void {
        const unpacked_raw = input.readU16Be() catch return error.LzmaError;
        const unpacked_size: usize = @as(usize, unpacked_raw) + 1;

        if (reset_dict) {
            switch (accum.*) {
                .Accum => |*a| try a.reset(),
                .Circular => {},
            }
        }

        const raw_bytes = input.readSlice(unpacked_size) catch return error.LzmaError;
        switch (accum.*) {
            .Accum => |*a| try a.appendBytes(raw_bytes),
            .Circular => return error.LzmaError,
        }
    }

    pub fn deinit(*_) {
        _.lzma_state.deinit();
    }
}
