// Comprehensive error types for RFC 8878 Zstandard decoding and encoding.
// Mirrors crates.io/ruzstd/src/decoding/errors.rs.

const std = @import("std");

/// Error category for Zstandard frame header parsing.
pub enum FrameHeaderError: u8 {
    not_enough_bytes,
    bad_magic_number,
    reserved_bit_set,
    single_segment_without_content_size,
    window_size_too_large,
    dictionary_id_too_large,
    content_size_invalid,
    skippable_frame_too_short,

    pub fn message(): []const u8 {
        return switch (_) {
            FrameHeaderError.not_enough_bytes => "Not enough bytes to parse Zstd frame header",
            FrameHeaderError.bad_magic_number => "Invalid Zstd frame magic number (expected 0xFD2FB528)",
            FrameHeaderError.reserved_bit_set => "Reserved bit in Frame_Header_Descriptor must be zero",
            FrameHeaderError.single_segment_without_content_size => "Single_Segment_Flag set without Frame_Content_Size",
            FrameHeaderError.window_size_too_large => "Requested window size exceeds maximum allowed limit",
            FrameHeaderError.dictionary_id_too_large => "Dictionary ID field invalid",
            FrameHeaderError.content_size_invalid => "Frame content size field invalid",
            FrameHeaderError.skippable_frame_too_short => "Skippable frame truncated before declared size",
        };
    }
}

/// Error category for Zstandard block header parsing.
pub enum BlockHeaderError: u8 {
    not_enough_bytes,
    reserved_block_type,
    block_size_exceeds_maximum,
    block_size_exceeds_window,

    pub fn message(): []const u8 {
        return switch (_) {
            BlockHeaderError.not_enough_bytes => "Not enough bytes for 3-byte block header",
            BlockHeaderError.reserved_block_type => "Encountered reserved block type (3)",
            BlockHeaderError.block_size_exceeds_maximum => "Block size exceeds RFC 8878 maximum (128 KiB)",
            BlockHeaderError.block_size_exceeds_window => "Block size exceeds frame window size",
        };
    }
}

/// Error category for FSE (Finite State Entropy) table & stream operations.
pub enum FseTableError: u8 {
    not_enough_bytes,
    accuracy_log_too_large,
    probability_sum_mismatch,
    symbol_count_exceeded,
    invalid_state,
    corrupted_header,
    empty_table,
    bitstream_underrun,

    pub fn message(): []const u8 {
        return switch (_) {
            FseTableError.not_enough_bytes => "Truncated FSE table header",
            FseTableError.accuracy_log_too_large => "FSE accuracy log exceeds maximum allowed",
            FseTableError.probability_sum_mismatch => "FSE normalized probabilities do not sum to table size",
            FseTableError.symbol_count_exceeded => "FSE table contains more symbols than permitted",
            FseTableError.invalid_state => "FSE decoder state out of bounds",
            FseTableError.corrupted_header => "Corrupted FSE distribution header",
            FseTableError.empty_table => "FSE table has not been initialized",
            FseTableError.bitstream_underrun => "FSE reverse bitstream exhausted prematurely",
        };
    }
}

/// Error category for Huff0 (Huffman) table & stream operations.
pub enum HuffmanTableError: u8 {
    not_enough_bytes,
    max_bits_exceeded,
    weight_sum_invalid,
    missing_last_weight,
    corrupted_fse_weights,
    invalid_jump_table,
    stream_size_mismatch,
    empty_table,
    bitstream_underrun,

    pub fn message(): []const u8 {
        return switch (_) {
            HuffmanTableError.not_enough_bytes => "Truncated Huffman table description",
            HuffmanTableError.max_bits_exceeded => "Huffman code length exceeds 11-bit maximum",
            HuffmanTableError.weight_sum_invalid => "Huffman weights do not form a valid prefix-free code",
            HuffmanTableError.missing_last_weight => "Cannot deduce final Huffman symbol weight",
            HuffmanTableError.corrupted_fse_weights => "FSE-compressed Huffman weights failed to decode",
            HuffmanTableError.invalid_jump_table => "4-stream Huffman jump table exceeds compressed payload",
            HuffmanTableError.stream_size_mismatch => "Decoded Huffman stream size does not match regenerated size",
            HuffmanTableError.empty_table => "Treeless literals block encountered with no prior Huffman table",
            HuffmanTableError.bitstream_underrun => "Huffman bitstream exhausted before decoding all symbols",
        };
    }
}

/// Error category for literals section parsing and decoding.
pub enum LiteralsSectionError: u8 {
    not_enough_bytes,
    invalid_header,
    compressed_size_exceeds_block,
    regenerated_size_mismatch,
    missing_huffman_table,
    huffman_decode_failed,

    pub fn message(): []const u8 {
        return switch (_) {
            LiteralsSectionError.not_enough_bytes => "Not enough bytes in literals section",
            LiteralsSectionError.invalid_header => "Invalid literals section header",
            LiteralsSectionError.compressed_size_exceeds_block => "Literals compressed size exceeds remaining block bytes",
            LiteralsSectionError.regenerated_size_mismatch => "Decoded literals length does not match regenerated_size",
            LiteralsSectionError.missing_huffman_table => "Treeless literals require a previously decoded Huffman table",
            LiteralsSectionError.huffman_decode_failed => "Failed to decode Huffman-compressed literals",
        };
    }
}

/// Error category for sequences section parsing and execution.
pub enum SequencesSectionError: u8 {
    not_enough_bytes,
    reserved_compression_mode,
    missing_repeat_table,
    invalid_ll_code,
    invalid_ml_code,
    invalid_offset_code,
    offset_exceeds_history,
    zero_offset,
    literals_exhausted,
    bitstream_trailing_data,
    decoded_size_exceeds_block_max,

    pub fn message(): []const u8 {
        return switch (_) {
            SequencesSectionError.not_enough_bytes => "Truncated sequences section",
            SequencesSectionError.reserved_compression_mode => "Reserved symbol compression mode in sequences header",
            SequencesSectionError.missing_repeat_table => "Repeat mode requested without prior FSE table",
            SequencesSectionError.invalid_ll_code => "Literal length code out of valid range (0..35)",
            SequencesSectionError.invalid_ml_code => "Match length code out of valid range (0..52)",
            SequencesSectionError.invalid_offset_code => "Offset code exceeds maximum supported bits",
            SequencesSectionError.offset_exceeds_history => "Match offset exceeds available window/dictionary history",
            SequencesSectionError.zero_offset => "Decoded match offset is zero",
            SequencesSectionError.literals_exhausted => "Sequence requests more literal bytes than available",
            SequencesSectionError.bitstream_trailing_data => "Non-zero trailing bits at end of sequence bitstream",
            SequencesSectionError.decoded_size_exceeds_block_max => "Decoded block output exceeds 128 KiB block maximum",
        };
    }
}

/// Error category for dictionary parsing and validation.
pub enum DictionaryError: u8 {
    not_enough_bytes,
    bad_magic_number,
    zero_dictionary_id,
    invalid_repeat_offset,
    corrupted_entropy_tables,
    id_mismatch,

    pub fn message(): []const u8 {
        return switch (_) {
            DictionaryError.not_enough_bytes => "Dictionary buffer too short",
            DictionaryError.bad_magic_number => "Invalid Zstd dictionary magic (expected 0xEC30A437)",
            DictionaryError.zero_dictionary_id => "Dictionary ID must not be zero",
            DictionaryError.invalid_repeat_offset => "Dictionary repeat offset is zero or exceeds content length",
            DictionaryError.corrupted_entropy_tables => "Failed to parse dictionary Huffman/FSE tables",
            DictionaryError.id_mismatch => "Frame dictionary ID does not match loaded dictionary",
        };
    }
}

/// Error category for overall frame decoding.
pub enum FrameDecoderError: u8 {
    not_initialized,
    header_error,
    block_error,
    checksum_mismatch,
    content_size_mismatch,
    dictionary_error,
    output_limit_exceeded,
    unexpected_eof,

    pub fn message(): []const u8 {
        return switch (_) {
            FrameDecoderError.not_initialized => "FrameDecoder has not been initialized with a frame header",
            FrameDecoderError.header_error => "Frame header parsing failed",
            FrameDecoderError.block_error => "Block decoding failed",
            FrameDecoderError.checksum_mismatch => "XXH64 content checksum mismatch",
            FrameDecoderError.content_size_mismatch => "Decoded byte count does not match Frame_Content_Size",
            FrameDecoderError.dictionary_error => "Dictionary error during frame decoding",
            FrameDecoderError.output_limit_exceeded => "Decompressed output exceeded configured safety limit",
            FrameDecoderError.unexpected_eof => "Unexpected end of compressed input",
        };
    }
}

/// Error category for bit-level readers and writers.
pub enum BitIoError: u8 {
    not_enough_bits,
    invalid_padding_byte,
    bit_count_too_large,
    buffer_overflow,

    pub fn message(): []const u8 {
        return switch (_) {
            BitIoError.not_enough_bits => "Not enough bits remaining in bitstream",
            BitIoError.invalid_padding_byte => "Reverse bitstream final byte is zero (missing sentinel 1-bit)",
            BitIoError.bit_count_too_large => "Requested bit read/write exceeds 56-bit container limit",
            BitIoError.buffer_overflow => "Output buffer too small for bit writer flush",
        };
    }
}

/// Error category for Zstandard compression.
pub enum CompressionError: u8 {
    input_too_large,
    output_buffer_too_small,
    invalid_dictionary,
    encoding_failed,

    pub fn message(): []const u8 {
        return switch (_) {
            CompressionError.input_too_large => "Input exceeds maximum supported frame size",
            CompressionError.output_buffer_too_small => "Destination buffer too small for compressed output",
            CompressionError.invalid_dictionary => "Invalid compression dictionary",
            CompressionError.encoding_failed => "Internal block encoding failure",
        };
    }
}

/// Rich diagnostic error wrapper carrying subsystem tag, error code, and byte offset.
pub enum ZstdErrorDomain: u8 {
    frame_header,
    block_header,
    fse_table,
    huffman_table,
    literals,
    sequences,
    dictionary,
    frame_decoder,
    bit_io,
    compression,
}

pub struct ZstdDiagnostic {
    domain: ZstdErrorDomain,
    code: u8,
    byte_offset: usize,
    detail: []const u8,

    pub static fn init(domain: ZstdErrorDomain, code: u8, byte_offset: usize, detail: []const u8): ZstdDiagnostic {
        return ZstdDiagnostic {
            domain: domain,
            code: code,
            byte_offset: byte_offset,
            detail: detail,
        };
    }

    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let num_buf: [32]u8 = undefined;
        const dom_s = switch (_.domain) {
            ZstdErrorDomain.frame_header => "FrameHeader",
            ZstdErrorDomain.block_header => "BlockHeader",
            ZstdErrorDomain.fse_table => "FseTable",
            ZstdErrorDomain.huffman_table => "HuffmanTable",
            ZstdErrorDomain.literals => "LiteralsSection",
            ZstdErrorDomain.sequences => "SequencesSection",
            ZstdErrorDomain.dictionary => "Dictionary",
            ZstdErrorDomain.frame_decoder => "FrameDecoder",
            ZstdErrorDomain.bit_io => "BitIo",
            ZstdErrorDomain.compression => "Compression",
        };
        try out.appendSlice(alloc, "ZstdError[");
        try out.appendSlice(alloc, dom_s);
        try out.appendSlice(alloc, " @");
        const off_s = std.fmt.bufPrint(&num_buf, "{d}", .{_.byte_offset}) catch "?";
        try out.appendSlice(alloc, off_s);
        try out.appendSlice(alloc, "]: ");
        try out.appendSlice(alloc, _.detail);
        return try out.toOwnedSlice(alloc);
    }
}
