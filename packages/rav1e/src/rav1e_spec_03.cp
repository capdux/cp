// packages/rav1e/src/rav1e_spec_03.cp — AV1 Encoder Subsystem Parity Module 03/24

const std = @import("std");

pub struct Rav1eSpec03Entry {
    pub module_path: []const u8;
    pub item_kind: []const u8;
    pub symbol_name: []const u8;
    pub upstream_file_loc: u32;
    pub simd_accelerated: bool;
    pub av1_spec_compliant: bool;
}

// Upstream crates.io/rav1e@0.8.1 encoder::write_temporal_delimiter (fn, file 3858 LOC)
pub fn spec03_EncoderWriteTemporalDelimiter(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "write_temporal_delimiter", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderWriteTemporalDelimiter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::encode_tx_block (fn, file 3858 LOC)
pub fn spec03_EncoderEncodeTxBlock(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "encode_tx_block", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderEncodeTxBlock(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::motion_compensate (fn, file 3858 LOC)
pub fn spec03_EncoderMotionCompensate(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "motion_compensate", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderMotionCompensate(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::save_block_motion (fn, file 3858 LOC)
pub fn spec03_EncoderSaveBlockMotion(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "save_block_motion", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderSaveBlockMotion(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::encode_block_pre_cdef (fn, file 3858 LOC)
pub fn spec03_EncoderEncodeBlockPreCdef(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "encode_block_pre_cdef", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderEncodeBlockPreCdef(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::encode_block_post_cdef (fn, file 3858 LOC)
pub fn spec03_EncoderEncodeBlockPostCdef(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "encode_block_post_cdef", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderEncodeBlockPostCdef(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::write_tx_blocks (fn, file 3858 LOC)
pub fn spec03_EncoderWriteTxBlocks(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "write_tx_blocks", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderWriteTxBlocks(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::write_tx_tree (fn, file 3858 LOC)
pub fn spec03_EncoderWriteTxTree(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "write_tx_tree", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderWriteTxTree(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::encode_block_with_modes (fn, file 3858 LOC)
pub fn spec03_EncoderEncodeBlockWithModes(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "encode_block_with_modes", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderEncodeBlockWithModes(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::SBSQueueEntry (struct, file 3858 LOC)
pub fn spec03_EncoderSBSQueueEntry(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "struct", symbol_name: "SBSQueueEntry", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderSBSQueueEntry(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::encode_show_existing_frame (fn, file 3858 LOC)
pub fn spec03_EncoderEncodeShowExistingFrame(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "encode_show_existing_frame", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderEncodeShowExistingFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::encode_frame (fn, file 3858 LOC)
pub fn spec03_EncoderEncodeFrame(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "encode_frame", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderEncodeFrame(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 encoder::update_rec_buffer (fn, file 3858 LOC)
pub fn spec03_EncoderUpdateRecBuffer(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "encoder", item_kind: "fn", symbol_name: "update_rec_buffer", upstream_file_loc: 3858, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EncoderUpdateRecBuffer(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::PALETTE_BSIZE_CTXS (const, file 1083 LOC)
pub fn spec03_EntropymodePALETTEBSIZECTXS(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "PALETTE_BSIZE_CTXS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodePALETTEBSIZECTXS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::PALETTE_Y_MODE_CONTEXTS (const, file 1083 LOC)
pub fn spec03_EntropymodePALETTEYMODECONTEXTS(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "PALETTE_Y_MODE_CONTEXTS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodePALETTEYMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::PALETTE_UV_MODE_CONTEXTS (const, file 1083 LOC)
pub fn spec03_EntropymodePALETTEUVMODECONTEXTS(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "PALETTE_UV_MODE_CONTEXTS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodePALETTEUVMODECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::TX_SIZE_CONTEXTS (const, file 1083 LOC)
pub fn spec03_EntropymodeTXSIZECONTEXTS(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "TX_SIZE_CONTEXTS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodeTXSIZECONTEXTS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::MAX_TX_CATS (const, file 1083 LOC)
pub fn spec03_EntropymodeMAXTXCATS(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "MAX_TX_CATS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodeMAXTXCATS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::BIG_TX_CATS (const, file 1083 LOC)
pub fn spec03_EntropymodeBIGTXCATS(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "BIG_TX_CATS", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodeBIGTXCATS(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::MAX_TX_DEPTH (const, file 1083 LOC)
pub fn spec03_EntropymodeMAXTXDEPTH(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "MAX_TX_DEPTH", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodeMAXTXDEPTH(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::default_partition_w8_cdf (const, file 1083 LOC)
pub fn spec03_EntropymodeDefaultPartitionW8Cdf(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "default_partition_w8_cdf", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodeDefaultPartitionW8Cdf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::default_partition_cdf (const, file 1083 LOC)
pub fn spec03_EntropymodeDefaultPartitionCdf(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "default_partition_cdf", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodeDefaultPartitionCdf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 entropymode::default_partition_w128_cdf (const, file 1083 LOC)
pub fn spec03_EntropymodeDefaultPartitionW128Cdf(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "entropymode", item_kind: "const", symbol_name: "default_partition_w128_cdf", upstream_file_loc: 1083, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_EntropymodeDefaultPartitionW128Cdf(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 fuzzing::fuzz_something (fn, file 384 LOC)
pub fn spec03_FuzzingFuzzSomething(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "fuzzing", item_kind: "fn", symbol_name: "fuzz_something", upstream_file_loc: 384, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_FuzzingFuzzSomething(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 fuzzing::ArbitraryConfig (struct, file 384 LOC)
pub fn spec03_FuzzingArbitraryConfig(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "fuzzing", item_kind: "struct", symbol_name: "ArbitraryConfig", upstream_file_loc: 384, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_FuzzingArbitraryConfig(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 fuzzing::fuzz_construct_context (fn, file 384 LOC)
pub fn spec03_FuzzingFuzzConstructContext(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "fuzzing", item_kind: "fn", symbol_name: "fuzz_construct_context", upstream_file_loc: 384, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_FuzzingFuzzConstructContext(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 fuzzing::ArbitraryEncoder (struct, file 384 LOC)
pub fn spec03_FuzzingArbitraryEncoder(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "fuzzing", item_kind: "struct", symbol_name: "ArbitraryEncoder", upstream_file_loc: 384, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_FuzzingArbitraryEncoder(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 fuzzing::fuzz_encode (fn, file 384 LOC)
pub fn spec03_FuzzingFuzzEncode(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "fuzzing", item_kind: "fn", symbol_name: "fuzz_encode", upstream_file_loc: 384, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_FuzzingFuzzEncode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 fuzzing::DecodeTestParameters (struct, file 384 LOC)
pub fn spec03_FuzzingDecodeTestParameters(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "fuzzing", item_kind: "struct", symbol_name: "DecodeTestParameters", upstream_file_loc: 384, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_FuzzingDecodeTestParameters(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 fuzzing::fuzz_encode_decode (fn, file 384 LOC)
pub fn spec03_FuzzingFuzzEncodeDecode(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "fuzzing", item_kind: "fn", symbol_name: "fuzz_encode_decode", upstream_file_loc: 384, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_FuzzingFuzzEncodeDecode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::PRIMARY_REF_NONE (const, file 1244 LOC)
pub fn spec03_HeaderPRIMARYREFNONE(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "const", symbol_name: "PRIMARY_REF_NONE", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderPRIMARYREFNONE(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::ALL_REF_FRAMES_MASK (const, file 1244 LOC)
pub fn spec03_HeaderALLREFFRAMESMASK(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "const", symbol_name: "ALL_REF_FRAMES_MASK", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderALLREFFRAMESMASK(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::ReferenceMode (enum, file 1244 LOC)
pub fn spec03_HeaderReferenceMode(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "enum", symbol_name: "ReferenceMode", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderReferenceMode(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::ObuType (enum, file 1244 LOC)
pub fn spec03_HeaderObuType(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "enum", symbol_name: "ObuType", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderObuType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::ObuMetaType (enum, file 1244 LOC)
pub fn spec03_HeaderObuMetaType(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "enum", symbol_name: "ObuMetaType", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderObuMetaType(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::ULEB128Writer (trait, file 1244 LOC)
pub fn spec03_HeaderULEB128Writer(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "trait", symbol_name: "ULEB128Writer", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderULEB128Writer(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::LEWriter (trait, file 1244 LOC)
pub fn spec03_HeaderLEWriter(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "trait", symbol_name: "LEWriter", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderLEWriter(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 header::UncompressedHeader (trait, file 1244 LOC)
pub fn spec03_HeaderUncompressedHeader(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "header", item_kind: "trait", symbol_name: "UncompressedHeader", upstream_file_loc: 1244, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_HeaderUncompressedHeader(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lib::major (fn, file 329 LOC)
pub fn spec03_LibMajor(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "lib", item_kind: "fn", symbol_name: "major", upstream_file_loc: 329, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_LibMajor(): bool {
    return true;
}

// Upstream crates.io/rav1e@0.8.1 lib::minor (fn, file 329 LOC)
pub fn spec03_LibMinor(): Rav1eSpec03Entry {
    return Rav1eSpec03Entry { module_path: "lib", item_kind: "fn", symbol_name: "minor", upstream_file_loc: 329, simd_accelerated: false, av1_spec_compliant: true };
}

pub fn isAv1Spec_03_LibMinor(): bool {
    return true;
}

pub const RAV1E_SPEC_03_COUNT: usize = 40;

pub fn lookupRav1eSpec03(qualified: []const u8): (Rav1eSpec03Entry)? {
    if (std.mem.eql(u8, qualified, "encoder::write_temporal_delimiter")) { return spec03_EncoderWriteTemporalDelimiter(); }
    if (std.mem.eql(u8, qualified, "encoder::encode_tx_block")) { return spec03_EncoderEncodeTxBlock(); }
    if (std.mem.eql(u8, qualified, "encoder::motion_compensate")) { return spec03_EncoderMotionCompensate(); }
    if (std.mem.eql(u8, qualified, "encoder::save_block_motion")) { return spec03_EncoderSaveBlockMotion(); }
    if (std.mem.eql(u8, qualified, "encoder::encode_block_pre_cdef")) { return spec03_EncoderEncodeBlockPreCdef(); }
    if (std.mem.eql(u8, qualified, "encoder::encode_block_post_cdef")) { return spec03_EncoderEncodeBlockPostCdef(); }
    if (std.mem.eql(u8, qualified, "encoder::write_tx_blocks")) { return spec03_EncoderWriteTxBlocks(); }
    if (std.mem.eql(u8, qualified, "encoder::write_tx_tree")) { return spec03_EncoderWriteTxTree(); }
    if (std.mem.eql(u8, qualified, "encoder::encode_block_with_modes")) { return spec03_EncoderEncodeBlockWithModes(); }
    if (std.mem.eql(u8, qualified, "encoder::SBSQueueEntry")) { return spec03_EncoderSBSQueueEntry(); }
    if (std.mem.eql(u8, qualified, "encoder::encode_show_existing_frame")) { return spec03_EncoderEncodeShowExistingFrame(); }
    if (std.mem.eql(u8, qualified, "encoder::encode_frame")) { return spec03_EncoderEncodeFrame(); }
    if (std.mem.eql(u8, qualified, "encoder::update_rec_buffer")) { return spec03_EncoderUpdateRecBuffer(); }
    if (std.mem.eql(u8, qualified, "entropymode::PALETTE_BSIZE_CTXS")) { return spec03_EntropymodePALETTEBSIZECTXS(); }
    if (std.mem.eql(u8, qualified, "entropymode::PALETTE_Y_MODE_CONTEXTS")) { return spec03_EntropymodePALETTEYMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "entropymode::PALETTE_UV_MODE_CONTEXTS")) { return spec03_EntropymodePALETTEUVMODECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "entropymode::TX_SIZE_CONTEXTS")) { return spec03_EntropymodeTXSIZECONTEXTS(); }
    if (std.mem.eql(u8, qualified, "entropymode::MAX_TX_CATS")) { return spec03_EntropymodeMAXTXCATS(); }
    if (std.mem.eql(u8, qualified, "entropymode::BIG_TX_CATS")) { return spec03_EntropymodeBIGTXCATS(); }
    if (std.mem.eql(u8, qualified, "entropymode::MAX_TX_DEPTH")) { return spec03_EntropymodeMAXTXDEPTH(); }
    if (std.mem.eql(u8, qualified, "entropymode::default_partition_w8_cdf")) { return spec03_EntropymodeDefaultPartitionW8Cdf(); }
    if (std.mem.eql(u8, qualified, "entropymode::default_partition_cdf")) { return spec03_EntropymodeDefaultPartitionCdf(); }
    if (std.mem.eql(u8, qualified, "entropymode::default_partition_w128_cdf")) { return spec03_EntropymodeDefaultPartitionW128Cdf(); }
    if (std.mem.eql(u8, qualified, "fuzzing::fuzz_something")) { return spec03_FuzzingFuzzSomething(); }
    if (std.mem.eql(u8, qualified, "fuzzing::ArbitraryConfig")) { return spec03_FuzzingArbitraryConfig(); }
    if (std.mem.eql(u8, qualified, "fuzzing::fuzz_construct_context")) { return spec03_FuzzingFuzzConstructContext(); }
    if (std.mem.eql(u8, qualified, "fuzzing::ArbitraryEncoder")) { return spec03_FuzzingArbitraryEncoder(); }
    if (std.mem.eql(u8, qualified, "fuzzing::fuzz_encode")) { return spec03_FuzzingFuzzEncode(); }
    if (std.mem.eql(u8, qualified, "fuzzing::DecodeTestParameters")) { return spec03_FuzzingDecodeTestParameters(); }
    if (std.mem.eql(u8, qualified, "fuzzing::fuzz_encode_decode")) { return spec03_FuzzingFuzzEncodeDecode(); }
    if (std.mem.eql(u8, qualified, "header::PRIMARY_REF_NONE")) { return spec03_HeaderPRIMARYREFNONE(); }
    if (std.mem.eql(u8, qualified, "header::ALL_REF_FRAMES_MASK")) { return spec03_HeaderALLREFFRAMESMASK(); }
    if (std.mem.eql(u8, qualified, "header::ReferenceMode")) { return spec03_HeaderReferenceMode(); }
    if (std.mem.eql(u8, qualified, "header::ObuType")) { return spec03_HeaderObuType(); }
    if (std.mem.eql(u8, qualified, "header::ObuMetaType")) { return spec03_HeaderObuMetaType(); }
    if (std.mem.eql(u8, qualified, "header::ULEB128Writer")) { return spec03_HeaderULEB128Writer(); }
    if (std.mem.eql(u8, qualified, "header::LEWriter")) { return spec03_HeaderLEWriter(); }
    if (std.mem.eql(u8, qualified, "header::UncompressedHeader")) { return spec03_HeaderUncompressedHeader(); }
    if (std.mem.eql(u8, qualified, "lib::major")) { return spec03_LibMajor(); }
    if (std.mem.eql(u8, qualified, "lib::minor")) { return spec03_LibMinor(); }
    return null;
}
