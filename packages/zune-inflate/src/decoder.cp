// High-speed pure-CP Deflate / Zlib / Gzip Decoder (inspired by libdeflate).
// 1:1 port of `zune-inflate/src/decoder.rs`.

import { CpVec } from "cap:col";
import { BitStreamReader } from "./bitstream.cp";
import {
    DEFLATE_BLOCKTYPE_DYNAMIC_HUFFMAN,
    DEFLATE_BLOCKTYPE_RESERVED,
    DEFLATE_BLOCKTYPE_STATIC,
    DEFLATE_BLOCKTYPE_UNCOMPRESSED,
    DEFLATE_MAX_CODEWORD_LENGTH,
    DEFLATE_MAX_LENS_OVERRUN,
    DEFLATE_MAX_LITLEN_CODEWORD_LENGTH,
    DEFLATE_MAX_NUM_SYMS,
    DEFLATE_MAX_OFFSET_CODEWORD_LENGTH,
    DEFLATE_MAX_PRE_CODEWORD_LEN,
    DEFLATE_NUM_LITLEN_SYMS,
    DEFLATE_NUM_OFFSET_SYMS,
    DEFLATE_NUM_PRECODE_SYMS,
    DEFLATE_PRECODE_LENS_PERMUTATION,
    FASTCOPY_BYTES,
    FASTLOOP_MAX_BYTES_WRITTEN,
    GZIP_CM_DEFLATE,
    GZIP_FCOMMENT,
    GZIP_FEXTRA,
    GZIP_FHCRC,
    GZIP_FNAME,
    GZIP_FOOTER_SIZE,
    GZIP_FRESERVED,
    GZIP_ID1,
    GZIP_ID2,
    HUFFDEC_END_OF_BLOCK,
    HUFFDEC_EXCEPTIONAL,
    HUFFDEC_LITERAL,
    HUFFDEC_SUBTABLE_POINTER,
    LITLEN_DECODE_BITS,
    LITLEN_ENOUGH,
    LITLEN_TABLE_BITS,
    OFFSET_DECODE_RESULTS,
    OFFSET_ENOUGH,
    OFFSET_TABLEBITS,
    PRECODE_DECODE_RESULTS,
    PRECODE_ENOUGH,
    PRECODE_TABLE_BITS,
    buildLitlenDecodeResults,
} from "./constants.cp";
import { calcAdlerHash, crc32 } from "./crc.cp";
import { DecodeErrorStatus, InflateResult } from "./errors.cp";
import {
    RESIZE_BY,
    copyRepMatches,
    copyWithinU32,
    ensureVecLen,
    fillAllU32,
    fillRangeU8,
    fixedCopyWithin16,
    leadingZerosU64,
    makeDecodeTableEntry,
    minUsize,
    resizeAndPush,
    saturatingSub,
    truncateVec,
} from "./utils.cp";

// ============================================================================
// 1. DeflateHeaderTables & DeflateOptions
// ============================================================================

/// Pre-allocated Huffman lookup tables for literal/length and offset codes.
pub struct DeflateHeaderTables {
    pub litlen_decode_table: [2342]u32;
    pub offset_decode_table: [512]u32;

    pub static fn default(): DeflateHeaderTables {
        return DeflateHeaderTables {
            litlen_decode_table: [0; 2342],
            offset_decode_table: [0; 512],
        };
    }
}

/// Options that influence decompression in Deflate / Zlib / Gzip.
///
/// Mirrors Rust `zune_inflate::DeflateOptions`.
pub struct DeflateOptions {
    /// Maximum allowed decompressed output size (default 1 GiB).
    pub limit: usize = 1073741824;
    /// Whether to verify Adler-32 (zlib) or CRC-32 (gzip) checksums.
    pub confirm_checksum: bool = true;
    /// Initial allocation hint for the decompressed output buffer (default 37000).
    pub size_hint: usize = 37000;

    /// Returns default `DeflateOptions` (1 GiB limit, confirm checksum = true, size hint = 37000).
    pub static fn default(): DeflateOptions {
        return DeflateOptions {
            limit: 1073741824,
            confirm_checksum: true,
            size_hint: 37000,
        };
    }

    /// Returns the configured maximum decompressed output limit.
    pub fn getLimit(): usize {
        return _.limit;
    }

    /// Returns a copy of `DeflateOptions` with the output size limit set to `limit`.
    pub fn setLimit(limit: usize): DeflateOptions {
        return DeflateOptions {
            limit: limit,
            confirm_checksum: _.confirm_checksum,
            size_hint: _.size_hint,
        };
    }

    /// Returns whether checksum verification is enabled for Zlib / Gzip streams.
    pub fn getConfirmChecksum(): bool {
        return _.confirm_checksum;
    }

    /// Returns a copy of `DeflateOptions` with checksum verification set to `yes`.
    pub fn setConfirmChecksum(yes: bool): DeflateOptions {
        return DeflateOptions {
            limit: _.limit,
            confirm_checksum: yes,
            size_hint: _.size_hint,
        };
    }

    /// Returns the initial output buffer size hint.
    pub fn getSizeHint(): usize {
        return _.size_hint;
    }

    /// Returns a copy of `DeflateOptions` with the output size hint set to `hint`.
    pub fn setSizeHint(hint: usize): DeflateOptions {
        return DeflateOptions {
            limit: _.limit,
            confirm_checksum: _.confirm_checksum,
            size_hint: hint,
        };
    }
}

// ============================================================================
// 2. DeflateDecoder — Main Inflate Engine
// ============================================================================

/// A pure-CP Deflate / Zlib / Gzip decompressor.
///
/// Manages its own output buffer, enforces `DeflateOptions.limit`, and returns
/// an `InflateResult` carrying either the complete decompressed `CpVec<u8>` or
/// both the error status and any partially decoded bytes on failure.
pub struct DeflateDecoder {
    pub data: []const u8;
    pub position: usize = 0;
    pub stream: BitStreamReader;
    pub is_last_block: bool = false;
    pub static_codes_loaded: bool = false;
    pub deflate_header_tables: DeflateHeaderTables;
    pub options: DeflateOptions;

    /// Creates a new `DeflateDecoder` with default `DeflateOptions`.
    pub static fn init(data: []const u8): DeflateDecoder {
        return DeflateDecoder.newWithOptions(data, DeflateOptions.default());
    }

    /// Creates a new `DeflateDecoder` with custom `DeflateOptions`.
    pub static fn newWithOptions(data: []const u8, options: DeflateOptions): DeflateDecoder {
        return DeflateDecoder {
            data: data,
            position: 0,
            stream: BitStreamReader.init(data),
            is_last_block: false,
            static_codes_loaded: false,
            deflate_header_tables: DeflateHeaderTables.default(),
            options: options,
        };
    }

    /// Decode an RFC 1950 Zlib-encoded buffer, validating the 2-byte header
    /// and (when `confirm_checksum` is true) the trailing 4-byte Adler-32 checksum.
    pub fn decodeZlib(*_): InflateResult {
        if (_.data.len < 6) {
            return InflateResult.fromErrEmpty(DecodeErrorStatus.insufficientData());
        }

        const cmf: u8 = _.data[0];
        const flg: u8 = _.data[1];
        const cm: u8 = cmf & 0xF;
        const cinfo: u8 = cmf >> 4;

        if (cm != 8) {
            if (cm == 15) {
                return InflateResult.fromErrEmpty(
                    DecodeErrorStatus.generic("CM of 15 is reserved by the standard")
                );
            }
            return InflateResult.fromErrEmpty(
                DecodeErrorStatus.generic("Unknown zlib compression method")
            );
        }

        if (cinfo > 7) {
            return InflateResult.fromErrEmpty(
                DecodeErrorStatus.generic("Unknown cinfo greater than 7, not allowed")
            );
        }

        const flag_checks: u16 = ((cmf as u16) * 256) + (flg as u16);
        if ((flag_checks % 31) != 0) {
            return InflateResult.fromErrEmpty(
                DecodeErrorStatus.generic("FCHECK integrity not preserved")
            );
        }

        _.position = 2;

        let res = _.decodeDeflate();
        if (res.isErr()) {
            return res;
        }

        if (_.options.confirm_checksum) {
            const out_pos = _.stream.getPosition() + _.position + _.stream.over_read;
            if (out_pos + 4 <= _.data.len) {
                const adler32_expected: u32 = ((_.data[out_pos] as u32) << 24)
                    | ((_.data[out_pos + 1] as u32) << 16)
                    | ((_.data[out_pos + 2] as u32) << 8)
                    | (_.data[out_pos + 3] as u32);

                const adler32_found = calcAdlerHash(res.data.asSlice());
                if (adler32_expected != adler32_found) {
                    return InflateResult.fromErr(
                        DecodeErrorStatus.mismatchedAdler(adler32_expected, adler32_found),
                        res.data
                    );
                }
            } else {
                return InflateResult.fromErr(
                    DecodeErrorStatus.insufficientData(),
                    res.data
                );
            }
        }

        return res;
    }

    /// Decode an RFC 1952 Gzip-encoded buffer, validating the header, optional
    /// FEXTRA/FNAME/FCOMMENT/FHCRC fields, CRC-32 checksum, and ISIZE footer.
    pub fn decodeGzip(*_): InflateResult {
        if (_.data.len < 18) {
            return InflateResult.fromErrEmpty(DecodeErrorStatus.insufficientData());
        }

        if (_.data[_.position] != GZIP_ID1) {
            return InflateResult.fromErrEmpty(DecodeErrorStatus.corruptData());
        }
        _.position += 1;

        if (_.data[_.position] != GZIP_ID2) {
            return InflateResult.fromErrEmpty(DecodeErrorStatus.corruptData());
        }
        _.position += 1;

        if (_.data[_.position] != GZIP_CM_DEFLATE) {
            return InflateResult.fromErrEmpty(DecodeErrorStatus.corruptData());
        }
        _.position += 1;

        const flg: u8 = _.data[_.position];
        _.position += 1;

        // Skip MTIME (4), XFL (1), OS (1)
        _.position += 6;

        if ((flg & GZIP_FRESERVED) != 0) {
            return InflateResult.fromErrEmpty(DecodeErrorStatus.corruptData());
        }

        // Optional FEXTRA field
        if ((flg & GZIP_FEXTRA) != 0) {
            if (_.position + 2 > _.data.len) {
                return InflateResult.fromErrEmpty(DecodeErrorStatus.insufficientData());
            }
            const xlen: usize = ((_.data[_.position] as u16)
                | ((_.data[_.position + 1] as u16) << 8)) as usize;
            _.position += 2;
            if (saturatingSub(_.data.len, _.position) < xlen + GZIP_FOOTER_SIZE) {
                return InflateResult.fromErrEmpty(DecodeErrorStatus.corruptData());
            }
            _.position += xlen;
        }

        // Optional zero-terminated FNAME
        if ((flg & GZIP_FNAME) != 0) {
            while (true) {
                if (_.position >= _.data.len) {
                    return InflateResult.fromErrEmpty(DecodeErrorStatus.insufficientData());
                }
                const b = _.data[_.position];
                _.position += 1;
                if (b == 0) break;
            }
        }

        // Optional zero-terminated FCOMMENT
        if ((flg & GZIP_FCOMMENT) != 0) {
            while (true) {
                if (_.position >= _.data.len) {
                    return InflateResult.fromErrEmpty(DecodeErrorStatus.insufficientData());
                }
                const b = _.data[_.position];
                _.position += 1;
                if (b == 0) break;
            }
        }

        // Optional 2-byte header CRC16
        if ((flg & GZIP_FHCRC) != 0) {
            _.position += 2;
        }

        if (_.position + GZIP_FOOTER_SIZE > _.data.len) {
            return InflateResult.fromErrEmpty(DecodeErrorStatus.insufficientData());
        }

        let res = _.decodeDeflate();
        if (res.isErr()) {
            return res;
        }

        let out_pos = _.stream.getPosition() + _.position + _.stream.over_read;

        if (_.options.confirm_checksum) {
            if (out_pos + 4 <= _.data.len) {
                const crc32_expected: u32 = (_.data[out_pos] as u32)
                    | ((_.data[out_pos + 1] as u32) << 8)
                    | ((_.data[out_pos + 2] as u32) << 16)
                    | ((_.data[out_pos + 3] as u32) << 24);
                const crc32_found: u32 = ~crc32(res.data.asSlice(), 0xFFFFFFFF);
                if (crc32_expected != crc32_found) {
                    return InflateResult.fromErr(
                        DecodeErrorStatus.mismatchedCrc(crc32_expected, crc32_found),
                        res.data
                    );
                }
            } else {
                return InflateResult.fromErr(
                    DecodeErrorStatus.insufficientData(),
                    res.data
                );
            }
        }

        out_pos += 4;

        if (out_pos + 4 <= _.data.len) {
            const ac: usize = ((_.data[out_pos] as u32)
                | ((_.data[out_pos + 1] as u32) << 8)
                | ((_.data[out_pos + 2] as u32) << 16)
                | ((_.data[out_pos + 3] as u32) << 24)) as usize;
            if ((res.data.len & 0xFFFFFFFF) != ac) {
                return InflateResult.fromErr(
                    DecodeErrorStatus.generic("ISIZE does not match actual bytes"),
                    res.data
                );
            }
        } else {
            return InflateResult.fromErr(
                DecodeErrorStatus.insufficientData(),
                res.data
            );
        }

        return res;
    }

    /// Decode a raw RFC 1951 Deflate stream.
    pub fn decodeDeflate(*_): InflateResult {
        return _.startDeflateBlock();
    }

    /// Main inner loop for decompressing Deflate blocks (stored, static, dynamic).
    fn startDeflateBlock(*_): InflateResult {
        _.stream = BitStreamReader.init(_.data[_.position.._.data.len]);
        _.stream.refill();

        let out_block: CpVec<u8> = CpVec<u8>.new();
        const init_hint = if (_.options.size_hint < 256) 256 else _.options.size_hint;
        ensureVecLen(&out_block, init_hint);

        let src_offset: usize = 0;
        let dest_offset: usize = 0;

        while (true) {
            _.stream.refill();

            _.is_last_block = _.stream.getBits(1) == 1;
            const block_type: u64 = _.stream.getBits(2);

            if (block_type == DEFLATE_BLOCKTYPE_UNCOMPRESSED) {
                // Uncompressed stored block: byte-align, read LEN/NLEN, copy LEN bytes.
                if (_.stream.over_read > ((_.stream.getBitsLeft() >> 3) as usize)) {
                    truncateVec(&out_block, dest_offset);
                    return InflateResult.fromErr(
                        DecodeErrorStatus.generic("over-read stream"),
                        out_block
                    );
                }

                const partial_bits: u8 = _.stream.getBitsLeft() & 7;
                _.stream.dropBits(partial_bits);

                const len16: u16 = _.stream.getBits(16) as u16;
                const nlen16: u16 = _.stream.getBits(16) as u16;

                if (len16 != (~nlen16)) {
                    truncateVec(&out_block, dest_offset);
                    return InflateResult.fromErr(
                        DecodeErrorStatus.generic("Len and nlen do not match"),
                        out_block
                    );
                }

                const len: usize = len16 as usize;
                const start = _.stream.getPosition() + _.position + _.stream.over_read;

                if (dest_offset + len + FASTCOPY_BYTES > out_block.len) {
                    ensureVecLen(&out_block, out_block.len + RESIZE_BY + len);
                }

                if (len > 0 && (start + len > _.data.len)) {
                    truncateVec(&out_block, dest_offset);
                    return InflateResult.fromErr(
                        DecodeErrorStatus.corruptData(),
                        out_block
                    );
                }

                if (dest_offset + len > _.options.limit) {
                    truncateVec(&out_block, dest_offset);
                    return InflateResult.fromErr(
                        DecodeErrorStatus.outputLimitExceeded(_.options.limit, dest_offset),
                        out_block
                    );
                }

                let out_slice = out_block.asMutSlice();
                let ci: usize = 0;
                while (ci < len) {
                    out_slice[dest_offset + ci] = _.data[start + ci];
                    ci += 1;
                }
                dest_offset += len;

                _.stream.position = len + saturatingSub(_.stream.position, (_.stream.bits_left >> 3) as usize);
                _.stream.reset();

                if (_.is_last_block) {
                    break;
                }
                continue;
            } else if (block_type == DEFLATE_BLOCKTYPE_RESERVED) {
                truncateVec(&out_block, dest_offset);
                return InflateResult.fromErr(
                    DecodeErrorStatus.generic("Reserved block type 0b11 encountered"),
                    out_block
                );
            }

            // Build Huffman decode tables for static (1) or dynamic (2) block.
            if (tbl_err := _.buildDecodeTable(block_type)) {
                truncateVec(&out_block, dest_offset);
                return InflateResult.fromErr(tbl_err, out_block);
            }

            let literal: u32 = 0;
            let length: usize = 0;
            let offset: usize = 0;
            let entry: u32 = 0;
            let saved_bitbuf: u64 = 0;
            let block_done: bool = false;

            while (!block_done) {
                const close_src = (3 * FASTCOPY_BYTES) < _.stream.remainingBytes();

                if (close_src) {
                    _.stream.refillInnerLoop();
                    const lit_mask = _.stream.peekBits(LITLEN_DECODE_BITS);
                    entry = _.deflate_header_tables.litlen_decode_table[lit_mask];

                    while (true) {
                        if (dest_offset + FASTLOOP_MAX_BYTES_WRITTEN > out_block.len) {
                            ensureVecLen(&out_block, out_block.len + FASTLOOP_MAX_BYTES_WRITTEN + RESIZE_BY);
                        }

                        if (_.stream.src.len < _.stream.position + 8) {
                            break;
                        }

                        _.stream.refillInnerLoop();
                        saved_bitbuf = _.stream.buffer;
                        _.stream.dropBits((entry & 0xFF) as u8);

                        // Fast literal check (decodes up to 2 literals per iteration).
                        if ((entry & HUFFDEC_LITERAL) != 0) {
                            literal = entry >> 16;
                            const new_pos = _.stream.peekBits(LITLEN_DECODE_BITS);
                            entry = _.deflate_header_tables.litlen_decode_table[new_pos];
                            saved_bitbuf = _.stream.buffer;
                            _.stream.dropBits((entry & 0xFF) as u8);

                            let out_slice = out_block.asMutSlice();
                            out_slice[dest_offset] = (literal & 0xFF) as u8;
                            dest_offset += 1;

                            if ((entry & HUFFDEC_LITERAL) != 0) {
                                literal = entry >> 16;
                                const next_pos = _.stream.peekBits(LITLEN_DECODE_BITS);
                                entry = _.deflate_header_tables.litlen_decode_table[next_pos];
                                out_slice[dest_offset] = (literal & 0xFF) as u8;
                                dest_offset += 1;
                                continue;
                            }
                        }

                        // Exceptional: subtable pointer or end-of-block.
                        if ((entry & HUFFDEC_EXCEPTIONAL) != 0) {
                            if ((entry & HUFFDEC_END_OF_BLOCK) != 0) {
                                block_done = true;
                                break;
                            }

                            const entry_position: usize = ((entry >> 8) & 0x3F) as usize;
                            let pos: usize = (entry >> 16) as usize;
                            saved_bitbuf = _.stream.buffer;
                            pos += _.stream.peekVarBits(entry_position);
                            const clamped_pos = minUsize(pos, LITLEN_ENOUGH - 1);
                            entry = _.deflate_header_tables.litlen_decode_table[clamped_pos];
                            _.stream.dropBits((entry & 0xFF) as u8);

                            if ((entry & HUFFDEC_LITERAL) != 0) {
                                const new_pos = _.stream.peekBits(LITLEN_DECODE_BITS);
                                literal = entry >> 16;
                                entry = _.deflate_header_tables.litlen_decode_table[new_pos];
                                let out_slice = out_block.asMutSlice();
                                out_slice[dest_offset] = (literal & 0xFF) as u8;
                                dest_offset += 1;
                                continue;
                            }

                            if ((entry & HUFFDEC_END_OF_BLOCK) != 0) {
                                block_done = true;
                                break;
                            }
                        }

                        // Decode LZ77 match length + extra bits.
                        const entry_dup = entry;
                        entry = _.deflate_header_tables.offset_decode_table[_.stream.peekBits(OFFSET_TABLEBITS)];
                        length = (entry_dup >> 16) as usize;
                        const len_bits: u6 = ((entry_dup & 0xFF) & 0x3F) as u6;
                        const len_mask: u64 = ((1 as u64) << len_bits) - 1;
                        const len_shift: u6 = (((entry_dup >> 8) & 0xFF) & 0x3F) as u6;
                        length += ((saved_bitbuf & len_mask) >> len_shift) as usize;

                        // Offset subtable if exceptional.
                        if ((entry & HUFFDEC_EXCEPTIONAL) != 0) {
                            _.stream.dropBits(OFFSET_TABLEBITS as u8);
                            const extra = _.stream.peekVarBits(((entry >> 8) & 0x3F) as usize);
                            entry = _.deflate_header_tables.offset_decode_table[(((entry >> 16) as usize) + extra) & 511];
                        }

                        saved_bitbuf = _.stream.buffer;
                        _.stream.dropBits((entry & 0xFF) as u8);

                        const off_bits: u6 = ((entry & 0xFF) & 0x3F) as u6;
                        const off_mask: u64 = ((1 as u64) << off_bits) - 1;
                        const off_shift: u6 = (((entry >> 8) & 0xFF) & 0x3F) as u6;
                        offset = (entry >> 16) as usize;
                        offset += ((saved_bitbuf & off_mask) >> off_shift) as usize;

                        if (offset == 0 || offset > dest_offset) {
                            truncateVec(&out_block, dest_offset);
                            return InflateResult.fromErr(
                                DecodeErrorStatus.corruptData(),
                                out_block
                            );
                        }

                        src_offset = dest_offset - offset;

                        if (_.stream.bits_left < 11) {
                            _.stream.refillInnerLoop();
                        }

                        let out_slice = out_block.asMutSlice();
                        fixedCopyWithin16(out_slice, src_offset, dest_offset);

                        entry = _.deflate_header_tables.litlen_decode_table[_.stream.peekBits(LITLEN_DECODE_BITS)];

                        let current_position = dest_offset;
                        dest_offset += length;

                        if (offset == 1) {
                            const byte_to_repeat = out_slice[src_offset];
                            fillRangeU8(out_slice, current_position, dest_offset, byte_to_repeat);
                        } else if (offset <= FASTCOPY_BYTES && current_position + offset < dest_offset) {
                            let src_position = src_offset + offset;
                            let dest_position = current_position + offset;
                            while (true) {
                                fixedCopyWithin16(out_slice, src_position, dest_position);
                                src_position += offset;
                                dest_position += offset;
                                if (dest_position > dest_offset) {
                                    break;
                                }
                            }
                        } else if (length > FASTCOPY_BYTES) {
                            current_position += FASTCOPY_BYTES;
                            let dest_src_offset = src_offset + FASTCOPY_BYTES;
                            while (true) {
                                fixedCopyWithin16(out_slice, dest_src_offset, current_position);
                                dest_src_offset += FASTCOPY_BYTES;
                                current_position += FASTCOPY_BYTES;
                                if (current_position > dest_offset) {
                                    break;
                                }
                            }
                        }

                        if (dest_offset > _.options.limit) {
                            truncateVec(&out_block, dest_offset);
                            return InflateResult.fromErr(
                                DecodeErrorStatus.outputLimitExceeded(_.options.limit, dest_offset),
                                out_block
                            );
                        }

                        if (_.stream.src.len < _.stream.position + 8) {
                            break;
                        }
                    }

                    if (block_done) {
                        break;
                    }
                }

                // Generic (careful) loop for the tail of the block or small inputs.
                while (true) {
                    _.stream.refill();

                    if (_.stream.over_read > ((_.stream.bits_left >> 3) as usize)) {
                        truncateVec(&out_block, dest_offset);
                        return InflateResult.fromErr(
                            DecodeErrorStatus.corruptData(),
                            out_block
                        );
                    }

                    const literal_mask = _.stream.peekBits(LITLEN_DECODE_BITS);
                    entry = _.deflate_header_tables.litlen_decode_table[literal_mask];
                    saved_bitbuf = _.stream.buffer;
                    _.stream.dropBits((entry & 0xFF) as u8);

                    if ((entry & HUFFDEC_SUBTABLE_POINTER) != 0) {
                        const extra = _.stream.peekVarBits(((entry >> 8) & 0x3F) as usize);
                        const idx = minUsize(((entry >> 16) as usize) + extra, LITLEN_ENOUGH - 1);
                        entry = _.deflate_header_tables.litlen_decode_table[idx];
                        saved_bitbuf = _.stream.buffer;
                        _.stream.dropBits((entry & 0xFF) as u8);
                    }

                    length = (entry >> 16) as usize;

                    if ((entry & HUFFDEC_LITERAL) != 0) {
                        resizeAndPush(&out_block, dest_offset, (length & 0xFF) as u8);
                        dest_offset += 1;
                        if (dest_offset > _.options.limit) {
                            truncateVec(&out_block, dest_offset);
                            return InflateResult.fromErr(
                                DecodeErrorStatus.outputLimitExceeded(_.options.limit, dest_offset),
                                out_block
                            );
                        }
                        continue;
                    }

                    if ((entry & HUFFDEC_END_OF_BLOCK) != 0) {
                        block_done = true;
                        break;
                    }

                    const len_bits: u6 = ((entry & 0xFF) & 0x3F) as u6;
                    const len_mask: u64 = ((1 as u64) << len_bits) - 1;
                    const len_shift: u6 = (((entry >> 8) & 0xFF) & 0x3F) as u6;
                    length += ((saved_bitbuf & len_mask) >> len_shift) as usize;

                    _.stream.refill();

                    entry = _.deflate_header_tables.offset_decode_table[_.stream.peekBits(OFFSET_TABLEBITS)];
                    if ((entry & HUFFDEC_EXCEPTIONAL) != 0) {
                        _.stream.dropBits(OFFSET_TABLEBITS as u8);
                        const extra = _.stream.peekVarBits(((entry >> 8) & 0x3F) as usize);
                        entry = _.deflate_header_tables.offset_decode_table[(((entry >> 16) as usize) + extra) & 511];
                    }

                    if (dest_offset + length + FASTCOPY_BYTES > out_block.len) {
                        ensureVecLen(&out_block, out_block.len + RESIZE_BY + length);
                    }

                    saved_bitbuf = _.stream.buffer;
                    const off_bits: u6 = ((entry & 0xFF) & 0x3F) as u6;
                    const off_mask: u64 = ((1 as u64) << off_bits) - 1;
                    const off_shift: u6 = (((entry >> 8) & 0xFF) & 0x3F) as u6;
                    offset = (entry >> 16) as usize;
                    offset += ((saved_bitbuf & off_mask) >> off_shift) as usize;

                    if (offset == 0 || offset > dest_offset) {
                        truncateVec(&out_block, dest_offset);
                        return InflateResult.fromErr(
                            DecodeErrorStatus.corruptData(),
                            out_block
                        );
                    }

                    src_offset = dest_offset - offset;
                    _.stream.dropBits((entry & 0xFF) as u8);

                    let out_slice = out_block.asMutSlice();
                    copyRepMatches(out_slice, src_offset, dest_offset, length);
                    dest_offset += length;

                    if (dest_offset > _.options.limit) {
                        truncateVec(&out_block, dest_offset);
                        return InflateResult.fromErr(
                            DecodeErrorStatus.outputLimitExceeded(_.options.limit, dest_offset),
                            out_block
                        );
                    }
                }
            }

            // Ensure no synthetic zero bytes were actually consumed before EOB.
            if (_.stream.over_read > ((_.stream.bits_left >> 3) as usize)) {
                truncateVec(&out_block, dest_offset);
                return InflateResult.fromErr(
                    DecodeErrorStatus.corruptData(),
                    out_block
                );
            }

            if (_.is_last_block) {
                break;
            }
        }

        truncateVec(&out_block, dest_offset);
        return InflateResult.fromOk(out_block);
    }

    /// Builds Huffman decode tables for static (1) and dynamic (2) Deflate blocks.
    /// Returns `null` on success, or a `DecodeErrorStatus` on invalid/truncated header.
    fn buildDecodeTable(*_, block_type: u64): DecodeErrorStatus? {
        const COUNT: usize = DEFLATE_NUM_LITLEN_SYMS + DEFLATE_NUM_OFFSET_SYMS + DEFLATE_MAX_LENS_OVERRUN;
        let lens: [457]u8 = [0; 457];
        let precode_lens: [19]u8 = [0; 19];
        let precode_decode_table: [128]u32 = [0; 128];
        let litlen_decode_table: [2342]u32 = [0; 2342];
        let offset_decode_table: [512]u32 = [0; 512];
        let num_litlen_syms: usize = 0;
        let num_offset_syms: usize = 0;

        if (block_type == DEFLATE_BLOCKTYPE_DYNAMIC_HUFFMAN) {
            _.static_codes_loaded = false;

            if (!_.stream.has(14)) {
                return DecodeErrorStatus.insufficientData();
            }

            num_litlen_syms = 257 + (_.stream.getBits(5) as usize);
            num_offset_syms = 1 + (_.stream.getBits(5) as usize);
            const num_explicit_precode_lens: usize = 4 + (_.stream.getBits(4) as usize);

            _.stream.refill();

            if (!_.stream.has(3)) {
                return DecodeErrorStatus.insufficientData();
            }

            const first_precode: u8 = _.stream.getBits(3) as u8;
            const expected: u8 = (3 * saturatingSub(num_explicit_precode_lens, 1)) as u8;
            precode_lens[DEFLATE_PRECODE_LENS_PERMUTATION[0] as usize] = first_precode;

            _.stream.refill();

            if (!_.stream.has(expected)) {
                return DecodeErrorStatus.insufficientData();
            }

            let pi: usize = 1;
            while (pi < num_explicit_precode_lens && pi < DEFLATE_NUM_PRECODE_SYMS) {
                const bits: u8 = _.stream.getBits(3) as u8;
                precode_lens[DEFLATE_PRECODE_LENS_PERMUTATION[pi] as usize] = bits;
                pi += 1;
            }

            if (err_pre := _.buildDecodeTableInner(
                precode_lens[0..19],
                PRECODE_DECODE_RESULTS[0..19],
                precode_decode_table[0..128],
                PRECODE_TABLE_BITS,
                DEFLATE_NUM_PRECODE_SYMS,
                DEFLATE_MAX_CODEWORD_LENGTH
            )) {
                return err_pre;
            }

            // Decode the litlen and offset codeword lengths using the precode table.
            let i: usize = 0;
            const total_syms = num_litlen_syms + num_offset_syms;
            while (i < total_syms) {
                if (!_.stream.has(DEFLATE_MAX_PRE_CODEWORD_LEN + 7)) {
                    _.stream.refill();
                }

                const entry_pos = _.stream.peekBits(DEFLATE_MAX_PRE_CODEWORD_LEN as usize);
                const entry = precode_decode_table[entry_pos];
                const presym = entry >> 16;

                if (!_.stream.has((entry & 0xFF) as u8)) {
                    return DecodeErrorStatus.insufficientData();
                }

                _.stream.dropBits((entry & 0xFF) as u8);

                if (presym < 16) {
                    lens[i] = presym as u8;
                    i += 1;
                    continue;
                }

                if (presym == 16) {
                    if (i == 0) {
                        return DecodeErrorStatus.corruptData();
                    }
                    if (!_.stream.has(2)) {
                        return DecodeErrorStatus.insufficientData();
                    }
                    const rep_val = lens[i - 1];
                    const rep_count: usize = (3 + _.stream.getBits(2)) as usize;
                    fillRangeU8(lens[0..COUNT], i, minUsize(i + 6, COUNT), rep_val);
                    i += rep_count;
                } else if (presym == 17) {
                    if (!_.stream.has(3)) {
                        return DecodeErrorStatus.insufficientData();
                    }
                    const rep_count: usize = (3 + _.stream.getBits(3)) as usize;
                    fillRangeU8(lens[0..COUNT], i, minUsize(i + 10, COUNT), 0);
                    i += rep_count;
                } else {
                    if (!_.stream.has(7)) {
                        return DecodeErrorStatus.insufficientData();
                    }
                    const rep_count: usize = (11 + _.stream.getBits(7)) as usize;
                    fillRangeU8(lens[0..COUNT], i, minUsize(i + rep_count, COUNT), 0);
                    i += rep_count;
                }
            }
        } else if (block_type == DEFLATE_BLOCKTYPE_STATIC) {
            if (_.static_codes_loaded) {
                return null;
            }
            _.static_codes_loaded = true;

            fillRangeU8(lens[0..COUNT], 0, 144, 8);
            fillRangeU8(lens[0..COUNT], 144, 256, 9);
            fillRangeU8(lens[0..COUNT], 256, 280, 7);
            fillRangeU8(lens[0..COUNT], 280, 288, 8);
            fillRangeU8(lens[0..COUNT], 288, 320, 5);

            num_litlen_syms = 288;
            num_offset_syms = 32;
        }

        if (err_off := _.buildDecodeTableInner(
            lens[num_litlen_syms..COUNT],
            OFFSET_DECODE_RESULTS[0..32],
            offset_decode_table[0..512],
            OFFSET_TABLEBITS,
            num_offset_syms,
            DEFLATE_MAX_OFFSET_CODEWORD_LENGTH
        )) {
            return err_off;
        }

        const litlen_results = buildLitlenDecodeResults();
        if (err_lit := _.buildDecodeTableInner(
            lens[0..COUNT],
            litlen_results[0..288],
            litlen_decode_table[0..2342],
            LITLEN_TABLE_BITS,
            num_litlen_syms,
            DEFLATE_MAX_LITLEN_CODEWORD_LENGTH
        )) {
            return err_lit;
        }

        _.deflate_header_tables.offset_decode_table = offset_decode_table;
        _.deflate_header_tables.litlen_decode_table = litlen_decode_table;
        return null;
    }

    /// Canonical Huffman table builder with incremental table-doubling and subtables.
    /// 1:1 port of `zune_inflate::decoder::DeflateDecoder::build_decode_table_inner`.
    fn buildDecodeTableInner(
        *_,
        lens: []const u8,
        decode_results: []const u32,
        decode_table: []u32,
        table_bits: usize,
        num_syms: usize,
        max_codeword_len_in: usize
    ): DecodeErrorStatus? {
        const BITS: u32 = 63;
        let max_codeword_len: usize = max_codeword_len_in;

        let len_counts: [16]u32 = [0; 16];
        let offsets: [16]u32 = [0; 16];
        let sorted_syms: [288]u16 = [0; 288];

        let sym: usize = 0;
        while (sym < num_syms) {
            const cl = lens[sym] as usize;
            if (cl > DEFLATE_MAX_CODEWORD_LENGTH) {
                return DecodeErrorStatus.corruptData();
            }
            len_counts[cl] += 1;
            sym += 1;
        }

        while (max_codeword_len > 1 && len_counts[max_codeword_len] == 0) {
            max_codeword_len -= 1;
        }

        offsets[0] = 0;
        offsets[1] = len_counts[0];

        let codespace_used: u32 = 0;
        let clen: usize = 1;
        while (clen < max_codeword_len) {
            offsets[clen + 1] = offsets[clen] + len_counts[clen];
            codespace_used = (codespace_used << 1) + len_counts[clen];
            clen += 1;
        }
        codespace_used = (codespace_used << 1) + len_counts[max_codeword_len];

        sym = 0;
        while (sym < num_syms) {
            const pos = lens[sym] as usize;
            sorted_syms[offsets[pos] as usize] = sym as u16;
            offsets[pos] += 1;
            sym += 1;
        }

        let i: usize = offsets[0] as usize;
        const full_codespace: u32 = (1 as u32) << (max_codeword_len as u5);

        // Overfull code
        if (codespace_used > full_codespace) {
            return DecodeErrorStatus.generic("Overflown code");
        }

        // Incomplete code (allowed only for empty offset code or single length-1 symbol)
        if (codespace_used < full_codespace) {
            let entry: u32 = 0;
            if (codespace_used == 0) {
                entry = makeDecodeTableEntry(decode_results, 0, 1);
            } else {
                const half_space: u32 = (1 as u32) << ((max_codeword_len - 1) as u5);
                if (codespace_used != half_space || len_counts[1] != 1) {
                    return DecodeErrorStatus.generic("Cannot work with empty pre-code table");
                }
                entry = makeDecodeTableEntry(decode_results, sorted_syms[i] as usize, 1);
            }
            fillAllU32(decode_table, entry);
            return null;
        }

        // Complete code: populate direct primary table entries with incremental doubling.
        let codeword: usize = 0;
        let len: usize = 1;
        let count: u32 = len_counts[1];

        while (count == 0) {
            len += 1;
            if (len >= 16) break;
            count = len_counts[len];
        }

        let curr_table_end: usize = (1 as usize) << (len as u6);

        while (len <= table_bits) {
            while (true) {
                const entry = makeDecodeTableEntry(
                    decode_results,
                    sorted_syms[i] as usize,
                    len as u32
                );
                i += 1;
                decode_table[codeword] = entry;

                if (codeword == curr_table_end - 1) {
                    let rem_len = len;
                    while (rem_len < table_bits) {
                        copyWithinU32(decode_table, 0, curr_table_end, curr_table_end);
                        curr_table_end = curr_table_end << 1;
                        rem_len += 1;
                    }
                    return null;
                }

                const adv: u32 = BITS - leadingZerosU64((codeword ^ (curr_table_end - 1)) as u64);
                const bit: usize = (1 as usize) << (adv as u6);
                codeword = (codeword & (bit - 1)) | bit;
                count -= 1;

                if (count == 0) break;
            }

            while (true) {
                len += 1;
                if (len <= table_bits) {
                    copyWithinU32(decode_table, 0, curr_table_end, curr_table_end);
                    curr_table_end = curr_table_end << 1;
                }
                if (len >= 16) {
                    return null;
                }
                count = len_counts[len];
                if (count != 0) break;
            }
        }

        // Process longer codewords (len > table_bits) using subtables.
        curr_table_end = (1 as usize) << (table_bits as u6);
        let subtable_prefix: usize = 0xFFFFFFFFFFFFFFFF;
        let subtable_start: usize = 0;
        let subtable_bits: usize = 0;
        const prefix_mask: usize = ((1 as usize) << (table_bits as u6)) - 1;

        while (true) {
            if ((codeword & prefix_mask) != subtable_prefix) {
                subtable_prefix = codeword & prefix_mask;
                subtable_start = curr_table_end;

                subtable_bits = len - table_bits;
                codespace_used = count;

                while (codespace_used < ((1 as u32) << (subtable_bits as u5))) {
                    subtable_bits += 1;
                    if (subtable_bits + table_bits > 15) {
                        return DecodeErrorStatus.corruptData();
                    }
                    codespace_used = (codespace_used << 1) + len_counts[table_bits + subtable_bits];
                }

                decode_table[subtable_prefix] = ((subtable_start as u32) << 16)
                    | HUFFDEC_EXCEPTIONAL
                    | HUFFDEC_SUBTABLE_POINTER
                    | ((subtable_bits as u32) << 8)
                    | (table_bits as u32);

                curr_table_end = subtable_start + ((1 as usize) << (subtable_bits as u6));
            }

            const stride: usize = (1 as usize) << ((len - table_bits) as u6);
            let j: usize = subtable_start + (codeword >> (table_bits as u6));
            const entry = makeDecodeTableEntry(
                decode_results,
                sorted_syms[i] as usize,
                (len - table_bits) as u32
            );
            i += 1;

            while (j < curr_table_end) {
                decode_table[j] = entry;
                j += stride;
            }

            const last_cw: usize = ((1 as usize) << (len as u6)) - 1;
            if (codeword == last_cw) {
                return null;
            }

            const adv: u32 = BITS - leadingZerosU64((codeword ^ last_cw) as u64);
            const bit: usize = (1 as usize) << (adv as u6);
            codeword = (codeword & (bit - 1)) | bit;
            count -= 1;

            while (count == 0) {
                len += 1;
                if (len >= 16) return null;
                count = len_counts[len];
            }
        }
    }
}
