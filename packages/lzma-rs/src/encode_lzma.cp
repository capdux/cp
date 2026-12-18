//! LZMA literal encoder (`LzmaEncoder`) and LZMA2 uncompressed chunk encoder.

const std = @import("std");
import { Error } from "./error.cp";
import { CompressOptions, CompressUnpackedSize } from "./options.cp";
import { ByteCursor, ByteSink } from "./util.cp";
import { RangeEncoder } from "./encode_rangecoder.cp";

const LC: u32 = 3;
const LP: u32 = 0;
const PB: u32 = 2;

/// Literal-only LZMA encoder mirroring upstream `encode::dumbencoder::Encoder`.
pub struct LzmaEncoder {
    rangecoder: RangeEncoder,
    literal_probs: [8][0x300]u16,
    is_match: [4]u16,
    unpacked_size: CompressUnpackedSize,

    /// Writes the LZMA header to `stream` and initializes an `LzmaEncoder`.
    pub static fn fromStream(stream: *ByteSink, options: *const CompressOptions) -> anyerror!LzmaEncoder {
        const dict_size: u32 = 0x0080_0000;

        // Properties byte: lc + 9 * (lp + 5 * pb)
        const props: u8 = @intCast(LC + 9 * (LP + 5 * PB));
        try stream.writeU8(props);

        // Dictionary size (LE u32)
        try stream.writeU32Le(dict_size);

        // Unpacked size (LE u64, optional)
        switch (options.unpacked_size) {
            .WriteToHeader => |opt_size| {
                const value: u64 = opt_size orelse 0xFFFF_FFFF_FFFF_FFFF;
                try stream.writeU64Le(value);
            },
            .SkipWritingToHeader => {},
        }

        let enc = LzmaEncoder {
            rangecoder: RangeEncoder.new(stream),
            literal_probs: undefined,
            is_match: [0x400, 0x400, 0x400, 0x400],
            unpacked_size: options.unpacked_size,
        };
        for (row of 0..8) {
            @memset(&enc.literal_probs[row], 0x400);
        }
        return enc;
    }

    /// Encodes all bytes from `input` and finalizes the LZMA stream.
    pub fn process(*_, input: *ByteCursor) -> anyerror!void {
        let prev_byte: u8 = 0;
        let out_len: usize = 0;

        while (!input.isEof()) {
            const byte = try input.readU8();
            const pos_state = out_len & 3;
            try _.rangecoder.encodeBit(&_.is_match[pos_state], false);
            try _.encodeLiteral(byte, prev_byte);
            prev_byte = byte;
            out_len += 1;
        }

        try _.finish(out_len);
    }

    fn finish(*_, input_len: usize) -> anyerror!void {
        let write_eos = false;
        switch (_.unpacked_size) {
            .SkipWritingToHeader => {},
            .WriteToHeader => |opt_size| {
                if (opt_size == null) {
                    write_eos = true;
                }
            },
        }

        if (write_eos) {
            // Write end-of-stream marker (distance = 0xFFFF_FFFF)
            const pos_state = input_len & 3;
            try _.rangecoder.encodeBit(&_.is_match[pos_state], true);

            let dummy_prob: u16 = 0x400;
            // New distance (is_rep = 0)
            try _.rangecoder.encodeBit(&dummy_prob, false);

            // Dummy len = 0 (4 zero bits)
            let i: usize = 0;
            while (i < 4) {
                dummy_prob = 0x400;
                try _.rangecoder.encodeBit(&dummy_prob, false);
                i += 1;
            }

            // Distance marker = 0xFFFF_FFFF: pos_slot = 63 (6 one bits) + 30 one bits
            i = 0;
            while (i < 6) {
                dummy_prob = 0x400;
                try _.rangecoder.encodeBit(&dummy_prob, true);
                i += 1;
            }
            i = 0;
            while (i < 30) {
                dummy_prob = 0x400;
                try _.rangecoder.encodeBit(&dummy_prob, true);
                i += 1;
            }
        }

        try _.rangecoder.finish();
    }

    fn encodeLiteral(*_, byte: u8, prev_byte: u8) -> anyerror!void {
        let result: usize = 1;
        const lit_state: usize = @as(usize, prev_byte) >> 5;
        let i: usize = 0;
        while (i < 8) {
            const shift: u3 = @intCast(7 - i);
            const bit = ((byte >> shift) & 1) != 0;
            try _.rangecoder.encodeBit(&_.literal_probs[lit_state][result], bit);
            const bit_usize: usize = if (bit) 1 else 0;
            result = (result << 1) ^ bit_usize;
            i += 1;
        }
    }
}

/// Encodes `input` as an LZMA2 stream of uncompressed 64 KiB chunks terminated by `0x00`.
pub fn encodeLzma2Stream(input: *ByteCursor, output: *ByteSink) -> anyerror!void {
    const chunk_cap: usize = 0x10000;
    while (true) {
        const rem = input.remaining();
        if (rem == 0) {
            try output.writeU8(0);
            break;
        }
        const n = if (rem > chunk_cap) chunk_cap else rem;
        const chunk = try input.readSlice(n);

        // status = 1 (uncompressed, reset dictionary)
        try output.writeU8(1);
        // unpacked size - 1 (big-endian u16)
        try output.writeU16Be(@as(u16, @intCast(n - 1)));
        // raw payload
        try output.writeAll(chunk);
    }
}
