// RFC 8878 Zstandard structural frame verifier and block-by-block diagnostic tracer.
// Validates magic numbers, descriptors, headers, entropy tables, content size, and XXH64 checksums.

const std = @import("std");
import {
    ZSTD_MAGIC_NUMBER,
    MAX_BLOCK_SIZE,
    BlockType,
    BlockHeader,
    LiteralsBlockType,
    LiteralsSectionHeader,
    SequencesHeader,
} from "./blocks.cp";
import { FrameHeader, isZstdFrame, isSkippableFrame, FrameDecoder } from "./decoder.cp";
import { ZstdErrorDomain, ZstdDiagnostic } from "./errors.cp";

/// Trace record for a single decoded/verified block inside a Zstandard frame.
pub struct BlockTrace {
    block_index: usize,
    byte_offset: usize,
    block_type: BlockType,
    last_block: bool,
    compressed_payload_size: usize,
    literals_type: LiteralsBlockType?,
    literals_regen_size: u32,
    num_sequences: u32,
}

/// Complete verification report for one or more concatenated Zstandard frames.
pub struct VerificationReport {
    valid: bool,
    frame_count: usize,
    skippable_frame_count: usize,
    total_compressed_bytes: usize,
    total_decompressed_bytes: u64,
    checksum_verified: bool,
    blocks: std.ArrayListUnmanaged(BlockTrace),
    diagnostics: std.ArrayListUnmanaged(ZstdDiagnostic),

    pub static fn empty(): VerificationReport {
        return VerificationReport {
            valid: true,
            frame_count: 0,
            skippable_frame_count: 0,
            total_compressed_bytes: 0,
            total_decompressed_bytes: 0,
            checksum_verified: false,
            blocks: std.ArrayListUnmanaged(BlockTrace).empty,
            diagnostics: std.ArrayListUnmanaged(ZstdDiagnostic).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.blocks.deinit(alloc);
        _.diagnostics.deinit(alloc);
    }

    pub fn addDiagnostic(*_, alloc: std.mem.Allocator, dom: ZstdErrorDomain, code: u8, offset: usize, msg: []const u8): !void {
        _.valid = false;
        try _.diagnostics.append(alloc, ZstdDiagnostic.init(dom, code, offset, msg));
    }

    pub fn blockCount(): usize {
        return _.blocks.items.len;
    }

    pub fn diagnosticCount(): usize {
        return _.diagnostics.items.len;
    }

    /// Format a human-readable summary of the verification report.
    pub fn formatSummaryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let buf: [128]u8 = undefined;
        const status_s = if (_.valid) "VALID" else "INVALID";
        const line = std.fmt.bufPrint(
            &buf,
            "ZstdVerify[{s}] frames={d} skippable={d} blocks={d} comp={d}B decomp={d}B csum_ok={any}\n",
            .{
                status_s,
                _.frame_count,
                _.skippable_frame_count,
                _.blocks.items.len,
                _.total_compressed_bytes,
                _.total_decompressed_bytes,
                _.checksum_verified,
            },
        ) catch "ZstdVerify\n";
        try out.appendSlice(alloc, line);

        for (diag of _.diagnostics.items) {
            const d_str = try diag.formatAlloc(alloc);
            defer alloc.free(d_str);
            try out.appendSlice(alloc, "  - ");
            try out.appendSlice(alloc, d_str);
            try out.append(alloc, '\n');
        }
        return try out.toOwnedSlice(alloc);
    }
}

/// Structurally verify a Zstandard stream (all frames, block headers, literals/sequences headers,
/// full decompression, content size, and XXH64 checksums).
pub fn verifyZstdStream(alloc: std.mem.Allocator, data: []const u8): !VerificationReport {
    let report = VerificationReport.empty();
    errdefer report.deinit(alloc);

    if (data.len == 0) {
        try report.addDiagnostic(alloc, ZstdErrorDomain.frame_header, 1, 0, "Empty Zstandard stream");
        return report;
    }

    let pos: usize = 0;
    let global_block_idx: usize = 0;

    while (pos < data.len) {
        if (isSkippableFrame(data[pos..])) {
            if (pos + 8 > data.len) {
                try report.addDiagnostic(alloc, ZstdErrorDomain.frame_header, 7, pos, "Truncated skippable frame header");
                return report;
            }
            const skip_sz: usize = @as(usize, data[pos + 4]) |
                (@as(usize, data[pos + 5]) << 8) |
                (@as(usize, data[pos + 6]) << 16) |
                (@as(usize, data[pos + 7]) << 24);
            if (pos + 8 + skip_sz > data.len) {
                try report.addDiagnostic(alloc, ZstdErrorDomain.frame_header, 7, pos, "Skippable frame payload truncated");
                return report;
            }
            report.skippable_frame_count += 1;
            pos += 8 + skip_sz;
            continue;
        }

        if (!isZstdFrame(data[pos..])) {
            try report.addDiagnostic(alloc, ZstdErrorDomain.frame_header, 2, pos, "Invalid Zstandard magic number");
            return report;
        }

        const frame_start = pos;
        const hdr = FrameHeader.parse(data[pos..]) catch {
            try report.addDiagnostic(alloc, ZstdErrorDomain.frame_header, 3, pos, "Malformed Zstandard frame header");
            return report;
        };
        pos += hdr.header_bytes;

        // Walk blocks and record structural traces
        while (true) {
            if (pos + 3 > data.len) {
                try report.addDiagnostic(alloc, ZstdErrorDomain.block_header, 1, pos, "Truncated 3-byte block header");
                return report;
            }
            const block_off = pos;
            const bh = BlockHeader.parse(data[pos..]) catch {
                try report.addDiagnostic(alloc, ZstdErrorDomain.block_header, 2, pos, "Invalid block header");
                return report;
            };
            pos += 3;
            const pay_len = bh.compressedPayloadSize();
            if (pos + pay_len > data.len) {
                try report.addDiagnostic(alloc, ZstdErrorDomain.block_header, 3, pos, "Block payload truncated");
                return report;
            }
            const payload = data[pos..pos + pay_len];
            pos += pay_len;

            let ltype_opt: LiteralsBlockType? = null;
            let lit_regen: u32 = 0;
            let n_seq: u32 = 0;

            if (bh.block_type == BlockType.compressed) {
                const lhdr = LiteralsSectionHeader.parse(payload) catch {
                    try report.addDiagnostic(alloc, ZstdErrorDomain.literals, 1, block_off + 3, "Invalid literals section header");
                    return report;
                };
                ltype_opt = lhdr.block_type;
                lit_regen = lhdr.regenerated_size;

                const lit_total: usize = switch (lhdr.block_type) {
                    LiteralsBlockType.raw => @as(usize, lhdr.header_bytes) + @as(usize, lhdr.regenerated_size),
                    LiteralsBlockType.rle => @as(usize, lhdr.header_bytes) + 1,
                    LiteralsBlockType.compressed, LiteralsBlockType.treeless => @as(usize, lhdr.header_bytes) + @as(usize, lhdr.compressed_size orelse 0),
                };
                if (lit_total > payload.len) {
                    try report.addDiagnostic(alloc, ZstdErrorDomain.literals, 2, block_off + 3, "Literals section exceeds block size");
                    return report;
                }
                const shdr = SequencesHeader.parse(payload[lit_total..]) catch {
                    try report.addDiagnostic(alloc, ZstdErrorDomain.sequences, 1, block_off + 3 + lit_total, "Invalid sequences section header");
                    return report;
                };
                n_seq = shdr.num_sequences;
            }

            try report.blocks.append(alloc, BlockTrace {
                block_index: global_block_idx,
                byte_offset: block_off,
                block_type: bh.block_type,
                last_block: bh.last_block,
                compressed_payload_size: pay_len,
                literals_type: ltype_opt,
                literals_regen_size: lit_regen,
                num_sequences: n_seq,
            });
            global_block_idx += 1;

            if (bh.last_block) {
                break;
            }
        }

        if (hdr.has_checksum) {
            if (pos + 4 > data.len) {
                try report.addDiagnostic(alloc, ZstdErrorDomain.frame_decoder, 7, pos, "Truncated 4-byte XXH64 content checksum");
                return report;
            }
            pos += 4;
        }

        // Full decompression & checksum check for this frame
        let decoder = FrameDecoder.init();
        defer decoder.deinit(alloc);
        const consumed = decoder.decodeFrame(alloc, data[frame_start..pos]) catch {
            try report.addDiagnostic(alloc, ZstdErrorDomain.frame_decoder, 3, frame_start, "Frame decoding or checksum verification failed");
            return report;
        };
        if (consumed != pos - frame_start) {
            try report.addDiagnostic(alloc, ZstdErrorDomain.frame_decoder, 5, frame_start, "Frame byte length mismatch");
            return report;
        }

        report.frame_count += 1;
        report.total_decompressed_bytes += @as(u64, decoder.decodedBytes().len);
        if (hdr.has_checksum) {
            report.checksum_verified = true;
        }
    }

    report.total_compressed_bytes = pos;
    return report;
}
