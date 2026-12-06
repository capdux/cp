// Source: crates.io/zune-inflate@0.2.54 (https://github.com/etemesi254/zune-image/tree/main/zune-inflate, MIT OR Apache-2.0 OR Zlib) | Upstream LOC: 3009 -> CP LOC: 2494 (82.9%)
//
// An incredibly spiffy pure-CP Deflate / Zlib / Gzip decompressor and encoder,
// inspired by Eric Biggers' libdeflate and ported 1:1 from `zune-inflate`.
//
// Features:
// - Raw Deflate (RFC 1951): stored, static Huffman, and dynamic Huffman blocks
// - Zlib (RFC 1950): header validation + Adler-32 checksum verification
// - Gzip (RFC 1952): header/flags parsing + slice-by-8 CRC-32 + ISIZE verification
// - Configurable `DeflateOptions` (output size limit, checksum toggle, size hint)
// - Partial-output recovery via `InflateResult` / `InflateDecodeErrors`
// - `DeflateEncoder` supporting Deflate, Zlib, and Gzip stored-block encoding

export {
    DecodeErrorKind,
    DecodeErrorStatus,
    InflateDecodeErrors,
    InflateResult,
} from "./errors.cp";

export {
    DeflateOptions,
    DeflateHeaderTables,
    DeflateDecoder,
} from "./decoder.cp";

export {
    Sequence,
    DeflateEncodingStrategy,
    DeflateEncodingOptions,
    DeflateEncoder,
} from "./encoder.cp";

export {
    BitStreamReader,
} from "./bitstream.cp";

export {
    crc32,
    gzipCrc32,
    calcAdlerHash,
    ADLER32_MOD,
} from "./crc.cp";

export {
    CRC32_SLICE1_TABLE,
    CRC32_SLICE8_TABLE,
} from "./crc_tables.cp";

export {
    GZIP_ID1,
    GZIP_ID2,
    GZIP_CM_DEFLATE,
    GZIP_FRESERVED,
    GZIP_FEXTRA,
    GZIP_FOOTER_SIZE,
    GZIP_FHCRC,
    GZIP_FNAME,
    GZIP_FCOMMENT,
    DEFLATE_NUM_PRECODE_SYMS,
    DEFLATE_NUM_LITLEN_SYMS,
    DEFLATE_NUM_OFFSET_SYMS,
    DEFLATE_MAX_LENS_OVERRUN,
    DEFLATE_PRECODE_LENS_PERMUTATION,
    PRECODE_ENOUGH,
    DEFLATE_MAX_CODEWORD_LENGTH,
    DEFLATE_MAX_OFFSET_CODEWORD_LENGTH,
    DEFLATE_MAX_LITLEN_CODEWORD_LENGTH,
    PRECODE_TABLE_BITS,
    LITLEN_TABLE_BITS,
    LITLEN_ENOUGH,
    OFFSET_TABLEBITS,
    OFFSET_ENOUGH,
    DEFLATE_MAX_NUM_SYMS,
    DEFLATE_MAX_PRE_CODEWORD_LEN,
    HUFFDEC_LITERAL,
    HUFFDEC_EXCEPTIONAL,
    HUFFDEC_SUBTABLE_POINTER,
    HUFFDEC_END_OF_BLOCK,
    DEFLATE_BLOCKTYPE_UNCOMPRESSED,
    DEFLATE_BLOCKTYPE_STATIC,
    DEFLATE_BLOCKTYPE_DYNAMIC_HUFFMAN,
    DEFLATE_BLOCKTYPE_RESERVED,
    LITLEN_DECODE_BITS,
    DEFLATE_MAX_MATCH_LEN,
    FASTCOPY_BYTES,
    FASTLOOP_MAX_BYTES_WRITTEN,
    PRECODE_DECODE_RESULTS,
    OFFSET_DECODE_RESULTS,
    LITLEN_LENGTH_BASES,
    LITLEN_EXTRA_BITS,
    buildLitlenDecodeResults,
} from "./constants.cp";

import { DeflateDecoder, DeflateOptions } from "./decoder.cp";
import { InflateResult } from "./errors.cp";

/// Convenience one-shot raw Deflate decompression with default options.
pub fn inflateDeflate(data: []const u8): InflateResult {
    let decoder = DeflateDecoder.init(data);
    return decoder.decodeDeflate();
}

/// Convenience one-shot Zlib decompression with default options.
pub fn inflateZlib(data: []const u8): InflateResult {
    let decoder = DeflateDecoder.init(data);
    return decoder.decodeZlib();
}

/// Convenience one-shot Gzip decompression with default options.
pub fn inflateGzip(data: []const u8): InflateResult {
    let decoder = DeflateDecoder.init(data);
    return decoder.decodeGzip();
}

/// Convenience one-shot Zlib decompression with custom `DeflateOptions`.
pub fn inflateZlibWithOptions(data: []const u8, options: DeflateOptions): InflateResult {
    let decoder = DeflateDecoder.newWithOptions(data, options);
    return decoder.decodeZlib();
}
