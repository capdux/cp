// Unified multi-profile Zstandard compression pipeline combining OptimalParser,
// HashChainMatchFinder, TreelessLiteralsEncoder, and adaptive FSE sequence encoding.

const std = @import("std");
import {
    MAX_BLOCK_SIZE,
    BlockType,
    BlockHeader,
    LiteralsBlockType,
} from "./blocks.cp";
import { writeFrameHeader } from "./encoder.cp";
import { MatchFinderConfig, HashChainMatchFinder } from "./match_finder.cp";
import { OptimalConfig, OptimalParser } from "./optimal_parser.cp";
import { TreelessLiteralsEncoder } from "./fse_huff_weights.cp";
import { encodeSequencesAdaptive } from "./custom_fse_enc.cp";

/// Preset compression profiles balancing speed and ratio.
pub enum CompressionProfileKind: u8 {
    fastest,
    fast,
    balanced,
    best,
    text_optimized,
    binary_optimized,
}

/// Complete configuration for `PipelineCompressor`.
pub struct CompressionProfile {
    kind: CompressionProfileKind,
    use_optimal_parser: bool,
    use_treeless_literals: bool,
    write_checksum: bool,
    write_content_size: bool,
    block_size: usize,
    match_config: MatchFinderConfig,
    optimal_config: OptimalConfig,

    pub static fn fromKind(kind: CompressionProfileKind): CompressionProfile {
        switch (kind) {
            CompressionProfileKind.fastest => {
                return CompressionProfile {
                    kind: kind,
                    use_optimal_parser: false,
                    use_treeless_literals: false,
                    write_checksum: true,
                    write_content_size: true,
                    block_size: MAX_BLOCK_SIZE,
                    match_config: MatchFinderConfig.fast(),
                    optimal_config: OptimalConfig.fast(),
                };
            },
            CompressionProfileKind.fast => {
                return CompressionProfile {
                    kind: kind,
                    use_optimal_parser: false,
                    use_treeless_literals: true,
                    write_checksum: true,
                    write_content_size: true,
                    block_size: MAX_BLOCK_SIZE,
                    match_config: MatchFinderConfig.fast(),
                    optimal_config: OptimalConfig.fast(),
                };
            },
            CompressionProfileKind.balanced => {
                return CompressionProfile {
                    kind: kind,
                    use_optimal_parser: false,
                    use_treeless_literals: true,
                    write_checksum: true,
                    write_content_size: true,
                    block_size: MAX_BLOCK_SIZE,
                    match_config: MatchFinderConfig.balanced(),
                    optimal_config: OptimalConfig.default(),
                };
            },
            CompressionProfileKind.best => {
                return CompressionProfile {
                    kind: kind,
                    use_optimal_parser: true,
                    use_treeless_literals: true,
                    write_checksum: true,
                    write_content_size: true,
                    block_size: MAX_BLOCK_SIZE,
                    match_config: MatchFinderConfig.best(),
                    optimal_config: OptimalConfig.default(),
                };
            },
            CompressionProfileKind.text_optimized => {
                return CompressionProfile {
                    kind: kind,
                    use_optimal_parser: true,
                    use_treeless_literals: true,
                    write_checksum: true,
                    write_content_size: true,
                    block_size: MAX_BLOCK_SIZE,
                    match_config: MatchFinderConfig.balanced(),
                    optimal_config: OptimalConfig.default(),
                };
            },
            CompressionProfileKind.binary_optimized => {
                return CompressionProfile {
                    kind: kind,
                    use_optimal_parser: false,
                    use_treeless_literals: false,
                    write_checksum: true,
                    write_content_size: true,
                    block_size: MAX_BLOCK_SIZE,
                    match_config: MatchFinderConfig.balanced(),
                    optimal_config: OptimalConfig.fast(),
                };
            },
        }
    }

    pub fn withBlockSize(sz: usize): CompressionProfile {
        const clamped = if (sz < 1024) 1024 else if (sz > MAX_BLOCK_SIZE) MAX_BLOCK_SIZE else sz;
        return CompressionProfile {
            kind: _.kind,
            use_optimal_parser: _.use_optimal_parser,
            use_treeless_literals: _.use_treeless_literals,
            write_checksum: _.write_checksum,
            write_content_size: _.write_content_size,
            block_size: clamped,
            match_config: _.match_config,
            optimal_config: _.optimal_config,
        };
    }

    pub fn withChecksum(enable: bool): CompressionProfile {
        return CompressionProfile {
            kind: _.kind,
            use_optimal_parser: _.use_optimal_parser,
            use_treeless_literals: _.use_treeless_literals,
            write_checksum: enable,
            write_content_size: _.write_content_size,
            block_size: _.block_size,
            match_config: _.match_config,
            optimal_config: _.optimal_config,
        };
    }
}

/// Telemetry collected during a `PipelineCompressor` run.
pub struct PipelineStats {
    input_bytes: usize,
    output_bytes: usize,
    raw_blocks: usize,
    rle_blocks: usize,
    compressed_blocks: usize,
    treeless_literal_blocks: usize,
    total_sequences: usize,

    pub static fn zeroed(input_bytes: usize): PipelineStats {
        return PipelineStats {
            input_bytes: input_bytes,
            output_bytes: 0,
            raw_blocks: 0,
            rle_blocks: 0,
            compressed_blocks: 0,
            treeless_literal_blocks: 0,
            total_sequences: 0,
        };
    }

    pub fn compressionRatio(): f64 {
        if (_.output_bytes == 0) { return 1.0; }
        return @as(f64, @floatFromInt(_.input_bytes)) / @as(f64, @floatFromInt(_.output_bytes));
    }

    pub fn totalBlocks(): usize {
        return _.raw_blocks + _.rle_blocks + _.compressed_blocks;
    }

    pub fn savingsPercent(): f64 {
        if (_.input_bytes == 0) { return 0.0; }
        const ratio_f = @as(f64, @floatFromInt(_.output_bytes)) / @as(f64, @floatFromInt(_.input_bytes));
        return (1.0 - ratio_f) * 100.0;
    }

    pub fn formatSummaryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let buf: [256]u8 = undefined;
        const text = std.fmt.bufPrint(
            &buf,
            "PipelineStats(in={d}B out={d}B raw={d} rle={d} comp={d} treeless={d} seqs={d})",
            .{
                _.input_bytes,
                _.output_bytes,
                _.raw_blocks,
                _.rle_blocks,
                _.compressed_blocks,
                _.treeless_literal_blocks,
                _.total_sequences,
            },
        ) catch "PipelineStats";
        return try unsafe { alloc.dupe(u8, text) };
    }
}

/// Output of `PipelineCompressor.compressWithStats`.
pub struct PipelineResult {
    data: []u8,
    stats: PipelineStats,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) {
            unsafe { alloc.free(_.data); }
            _.data = &.{};
        }
    }
}

/// Unified Zstandard compression pipeline supporting optimal DP parsing,
/// hash-chain lazy matching, cross-block treeless Huffman reuse, and adaptive FSE.
pub struct PipelineCompressor {
    profile: CompressionProfile,

    pub static fn init(profile: CompressionProfile): PipelineCompressor {
        return PipelineCompressor { profile: profile };
    }

    pub fn compressWithStats(alloc: std.mem.Allocator, input: []const u8): !PipelineResult {
        let stats = PipelineStats.zeroed(input.len);
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        const cs_opt: u64? = if (_.profile.write_content_size) @as(u64, input.len) else null;
        const win_sz: u64 = if (input.len > MAX_BLOCK_SIZE) MAX_BLOCK_SIZE else if (input.len < 1024) 1024 else @as(u64, input.len);
        try writeFrameHeader(alloc, &out, cs_opt, win_sz, null, _.profile.write_checksum);

        let repeat_offsets: [3]u32 = [1, 4, 8];
        let lit_enc = TreelessLiteralsEncoder.init();

        if (input.len == 0) {
            const bh = BlockHeader { last_block: true, block_type: BlockType.raw, content_size: 0 };
            const hb = bh.encode();
            try out.appendSlice(alloc, &hb);
            stats.raw_blocks += 1;
        } else {
            let finder_opt: HashChainMatchFinder? = null;
            let opt_parser_opt: OptimalParser? = null;

            if (_.profile.use_optimal_parser) {
                opt_parser_opt = try OptimalParser.init(alloc, _.profile.optimal_config);
            } else {
                finder_opt = try HashChainMatchFinder.init(alloc, _.profile.match_config);
            }
            defer {
                if (finder_opt != null) { finder_opt.?.deinit(alloc); }
                if (opt_parser_opt != null) { opt_parser_opt.?.deinit(alloc); }
            }

            const blk_sz = _.profile.block_size;
            let pos: usize = 0;
            while (pos < input.len) {
                const rem = input.len - pos;
                const chunk_len = if (rem > blk_sz) blk_sz else rem;
                const chunk = input[pos..pos + chunk_len];
                const is_last = (pos + chunk_len >= input.len);

                // Check pure RLE block first
                if (chunk.len >= 2 and isUniformBytes(chunk)) {
                    const bh = BlockHeader {
                        last_block: is_last,
                        block_type: BlockType.rle,
                        content_size: @intCast(chunk.len),
                    };
                    const hb = bh.encode();
                    try out.appendSlice(alloc, &hb);
                    try out.append(alloc, chunk[0]);
                    stats.rle_blocks += 1;
                    pos += chunk_len;
                    continue;
                }

                let saved_reps = repeat_offsets;
                let matches = if (_.profile.use_optimal_parser)
                    try opt_parser_opt.?.parseBlock(alloc, chunk, &repeat_offsets)
                else
                    try finder_opt.?.findMatches(alloc, chunk, &repeat_offsets);
                defer matches.deinit(alloc);

                if (!_.profile.use_treeless_literals) {
                    lit_enc.reset();
                }

                let comp_buf = std.ArrayListUnmanaged(u8).empty;
                defer comp_buf.deinit(alloc);

                const ltype = try lit_enc.encode(alloc, matches.literals.items, &comp_buf);
                * = try encodeSequencesAdaptive(alloc, matches.sequences.items, &comp_buf);

                if (comp_buf.items.len < chunk.len) {
                    const bh = BlockHeader {
                        last_block: is_last,
                        block_type: BlockType.compressed,
                        content_size: @intCast(comp_buf.items.len),
                    };
                    const hb = bh.encode();
                    try out.appendSlice(alloc, &hb);
                    try out.appendSlice(alloc, comp_buf.items);
                    stats.compressed_blocks += 1;
                    stats.total_sequences += matches.sequences.items.len;
                    if (ltype == LiteralsBlockType.treeless) {
                        stats.treeless_literal_blocks += 1;
                    }
                } else {
                    repeat_offsets = saved_reps;
                    const bh = BlockHeader {
                        last_block: is_last,
                        block_type: BlockType.raw,
                        content_size: @intCast(chunk.len),
                    };
                    const hb = bh.encode();
                    try out.appendSlice(alloc, &hb);
                    try out.appendSlice(alloc, chunk);
                    stats.raw_blocks += 1;
                }

                pos += chunk_len;
            }
        }

        if (_.profile.write_checksum) {
            const csum32: u32 = @truncate(std.hash.XxHash64.hash(0, input));
            try out.append(alloc, @intCast(csum32 & 0xff));
            try out.append(alloc, @intCast((csum32 >> 8) & 0xff));
            try out.append(alloc, @intCast((csum32 >> 16) & 0xff));
            try out.append(alloc, @intCast((csum32 >> 24) & 0xff));
        }

        stats.output_bytes = out.items.len;
        return PipelineResult {
            data: try out.toOwnedSlice(alloc),
            stats: stats,
        };
    }

    pub fn compress(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
        let res = try _.compressWithStats(alloc, input);
        return res.data;
    }
}

/// Convenience helper: compress `input` using a named `CompressionProfileKind`.
pub fn compressWithProfile(alloc: std.mem.Allocator, input: []const u8, kind: CompressionProfileKind): ![]u8 {
    const pc = PipelineCompressor.init(CompressionProfile.fromKind(kind));
    return try pc.compress(alloc, input);
}

fn isUniformBytes(data: []const u8): bool {
    if (data.len < 2) { return false; }
    const first = data[0];
    for (b of data[1..]) {
        if (b != first) { return false; }
    }
    return true;
}
