// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// LZ4 Frame Format header parsing and serialization (1:1 port of Rust `lz4_flex::frame::header`).
///
/// Implements the official LZ4 Frame Format descriptor:
/// - Magic Number (`0x184D2204`), Legacy Magic (`0x184C2102`), Skippable Range (`0x184D2A50..=0x184D2A5F`)
/// - FLG & BD descriptor bytes, optional 8-byte content size, optional 4-byte dict ID
/// - 1-byte XXH32 header checksum (computed via `cap:xxhash`)
/// - `BlockSize`, `BlockMode`, `FrameInfo`, and `BlockInfo`.

import { readU32LE, readU64LE, writeU32LE, writeU64LE } from "cap:bin";
import { xxh32 } from "cap:xxhash";
import { FrameError, FrameSizeResult } from "./error.cp";

/// Reserved bit mask in FLG byte (bit 1 must be 0).
pub const FLG_RESERVED_MASK: u8 = 0b00000010;

/// Version bits mask in FLG byte (bits 7..6).
pub const FLG_VERSION_MASK: u8 = 0b11000000;

/// Supported LZ4 frame version bits (`01` in bits 7..6).
pub const FLG_SUPPORTED_VERSION_BITS: u8 = 0b01000000;

/// Block Independence flag in FLG byte (bit 5).
pub const FLG_INDEPENDENT_BLOCKS: u8 = 0b00100000;

/// Block Checksum flag in FLG byte (bit 4).
pub const FLG_BLOCK_CHECKSUMS: u8 = 0b00010000;

/// Content Size flag in FLG byte (bit 3).
pub const FLG_CONTENT_SIZE: u8 = 0b00001000;

/// Content Checksum flag in FLG byte (bit 2).
pub const FLG_CONTENT_CHECKSUM: u8 = 0b00000100;

/// Dictionary ID flag in FLG byte (bit 0).
pub const FLG_DICTIONARY_ID: u8 = 0b00000001;

/// Block MaxSize field mask in BD byte (bits 6..4).
pub const BD_BLOCK_SIZE_MASK: u8 = 0b01110000;

/// Reserved bits mask in BD byte (all bits outside `BD_BLOCK_SIZE_MASK`).
pub const BD_RESERVED_MASK: u8 = 0b10001111;

/// Right-shift for Block MaxSize field in BD byte.
pub const BD_BLOCK_SIZE_MASK_RSHIFT: u3 = 4;

/// MSB flag in 4-byte block size indicating an uncompressed block.
pub const BLOCK_UNCOMPRESSED_SIZE_BIT: u32 = 0x80000000;

/// Standard LZ4 Frame Format magic number (`0x184D2204`, little-endian).
pub const LZ4F_MAGIC_NUMBER: u32 = 0x184D2204;

/// Legacy LZ4 Frame Format magic number (`0x184C2102`, little-endian, fixed 8MB blocks).
pub const LZ4F_LEGACY_MAGIC_NUMBER: u32 = 0x184C2102;

/// Start of skippable frame magic number range (inclusive).
pub const LZ4F_SKIPPABLE_MAGIC_START: u32 = 0x184D2A50;

/// End of skippable frame magic number range (inclusive).
pub const LZ4F_SKIPPABLE_MAGIC_END: u32 = 0x184D2A5F;

/// Size of the 4-byte magic number.
pub const MAGIC_NUMBER_SIZE: usize = 4;

/// Minimum serialized frame header size (4 magic + 1 FLG + 1 BD + 1 HC = 7 bytes).
pub const MIN_FRAME_INFO_SIZE: usize = 7;

/// Maximum serialized frame header size (7 + 8 content_size + 4 dict_id = 19 bytes).
pub const MAX_FRAME_INFO_SIZE: usize = 19;

/// Size of a block info header (4 bytes).
pub const BLOCK_INFO_SIZE: usize = 4;

/// Predefined maximum block sizes for LZ4 frames.
///
/// Mirrors `lz4_flex::frame::BlockSize`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BlockSize {
    /// Detect optimal block size based on the size of the first write call.
    Auto,
    /// 64 KiB block size (wire code 4).
    Max64KB,
    /// 256 KiB block size (wire code 5).
    Max256KB,
    /// 1 MiB block size (wire code 6).
    Max1MB,
    /// 4 MiB block size (wire code 7).
    Max4MB,
    /// 8 MiB block size (wire code 8, legacy frame format read-only).
    Max8MB,

    /// Selects an optimal block size based on the first buffer write length.
    ///
    /// Mirrors `BlockSize::from_buf_length`.
    pub static fn fromBufLength(buf_len: usize): BlockSize {
        if (buf_len > 256 * 1024) {
            return .Max4MB;
        }
        if (buf_len > 64 * 1024) {
            return .Max256KB;
        }
        return .Max64KB;
    }

    /// Returns the wire-format BD code (0, 4, 5, 6, 7, 8).
    pub fn toCode(): u8 {
        match (_) {
            .Auto => return 0,
            .Max64KB => return 4,
            .Max256KB => return 5,
            .Max1MB => return 6,
            .Max4MB => return 7,
            .Max8MB => return 8,
        }
    }

    /// Returns the maximum uncompressed block size in bytes.
    ///
    /// Panics if called on `BlockSize.Auto`.
    pub fn getSize(): usize {
        match (_) {
            .Auto => @panic("BlockSize.Auto has no concrete size before beginFrame"),
            .Max64KB => return 64 * 1024,
            .Max256KB => return 256 * 1024,
            .Max1MB => return 1024 * 1024,
            .Max4MB => return 4 * 1024 * 1024,
            .Max8MB => return 8 * 1024 * 1024,
        }
    }
}

/// Block dependency mode for LZ4 frames.
///
/// Mirrors `lz4_flex::frame::BlockMode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BlockMode {
    /// Every block is compressed independently (default).
    Independent,
    /// Blocks may reference up to 64 KiB of data from previous blocks.
    Linked,
}

/// Result of parsing a `FrameInfo` header from a byte slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FrameInfoResult {
    /// True if parsing succeeded.
    pub is_ok: bool,
    /// Parsed `FrameInfo` when `is_ok == true`.
    pub value: FrameInfo = FrameInfo.default(),
    /// Error detail when `is_ok == false`.
    pub err: FrameError = FrameError.wrongMagicNumber(),

    /// Creates a successful `FrameInfoResult`.
    pub static fn ok(info: FrameInfo): FrameInfoResult {
        return FrameInfoResult{ is_ok: true, value: info };
    }

    /// Creates a failed `FrameInfoResult`.
    pub static fn fail(e: FrameError): FrameInfoResult {
        return FrameInfoResult{ is_ok: false, err: e };
    }
}

/// Metadata describing an LZ4 frame header for compression and decompression.
///
/// Mirrors `lz4_flex::frame::FrameInfo`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FrameInfo {
    /// Optional total uncompressed content size in bytes.
    pub content_size: u64? = null,
    /// Optional dictionary ID (currently unsupported for decoding).
    pub dict_id: u32? = null,
    /// Maximum uncompressed size of each data block.
    pub block_size: BlockSize = .Auto,
    /// Block independence mode (`Independent` or `Linked`).
    pub block_mode: BlockMode = .Independent,
    /// If true, includes a 4-byte XXH32 checksum after each data block.
    pub block_checksums: bool = false,
    /// If true, includes a 4-byte XXH32 content checksum after the EndMark.
    pub content_checksum: bool = false,
    /// If true, represents a legacy LZ4 frame (8 MiB blocks, no header descriptor).
    pub legacy_frame: bool = false,

    /// Creates a default `FrameInfo`.
    pub static fn default(): FrameInfo {
        return FrameInfo{
            content_size: null,
            dict_id: null,
            block_size: .Auto,
            block_mode: .Independent,
            block_checksums: false,
            content_checksum: false,
            legacy_frame: false,
        };
    }

    /// Alias for `FrameInfo.default()` (mirrors `FrameInfo::new`).
    pub static fn init(): FrameInfo {
        return FrameInfo.default();
    }

    /// Builder method setting `content_size`.
    pub fn withContentSize(sz: u64?): FrameInfo {
        let copy = _;
        copy.content_size = sz;
        return copy;
    }

    /// Builder method setting `block_size`.
    pub fn withBlockSize(bs: BlockSize): FrameInfo {
        let copy = _;
        copy.block_size = bs;
        return copy;
    }

    /// Builder method setting `block_mode`.
    pub fn withBlockMode(bm: BlockMode): FrameInfo {
        let copy = _;
        copy.block_mode = bm;
        return copy;
    }

    /// Builder method setting `block_checksums`.
    pub fn withBlockChecksums(enabled: bool): FrameInfo {
        let copy = _;
        copy.block_checksums = enabled;
        return copy;
    }

    /// Builder method setting `content_checksum`.
    pub fn withContentChecksum(enabled: bool): FrameInfo {
        let copy = _;
        copy.content_checksum = enabled;
        return copy;
    }

    /// Builder method setting `legacy_frame`.
    pub fn withLegacyFrame(enabled: bool): FrameInfo {
        let copy = _;
        copy.legacy_frame = enabled;
        return copy;
    }

    /// Inspects the first bytes of an LZ4 frame header to determine the total header length in bytes.
    ///
    /// Mirrors `FrameInfo::read_size`.
    pub static fn readSize(input: []const u8): FrameSizeResult {
        if (input.len < 4) {
            return FrameSizeResult.ok(MIN_FRAME_INFO_SIZE);
        }
        const magic_num = readU32LE(input, 0) ?? 0;
        if (magic_num == LZ4F_LEGACY_MAGIC_NUMBER) {
            return FrameSizeResult.ok(MAGIC_NUMBER_SIZE);
        }
        if (input.len < MIN_FRAME_INFO_SIZE) {
            return FrameSizeResult.ok(MIN_FRAME_INFO_SIZE);
        }
        if (magic_num >= LZ4F_SKIPPABLE_MAGIC_START && magic_num <= LZ4F_SKIPPABLE_MAGIC_END) {
            return FrameSizeResult.ok(8);
        }
        if (magic_num != LZ4F_MAGIC_NUMBER) {
            return FrameSizeResult.fail(FrameError.wrongMagicNumber());
        }

        let required: usize = MIN_FRAME_INFO_SIZE;
        if ((input[4] & FLG_CONTENT_SIZE) != 0) {
            required += 8;
        }
        if ((input[4] & FLG_DICTIONARY_ID) != 0) {
            required += 4;
        }
        return FrameSizeResult.ok(required);
    }

    /// Returns the serialized size in bytes of this `FrameInfo` header.
    ///
    /// Mirrors `FrameInfo::write_size`.
    pub fn writeSize(): usize {
        let required: usize = MIN_FRAME_INFO_SIZE;
        if (_.content_size != null) {
            required += 8;
        }
        if (_.dict_id != null) {
            required += 4;
        }
        return required;
    }

    /// Serializes this `FrameInfo` header (including 4-byte magic and 1-byte XXH32 checksum)
    /// into `output`, returning the number of bytes written.
    ///
    /// Mirrors `FrameInfo::write`.
    pub fn write(output: []u8): FrameSizeResult {
        const w_size = _.writeSize();
        if (output.len < w_size) {
            return FrameSizeResult.fail(FrameError.ioError(.UnexpectedEof));
        }

        let buffer: [MAX_FRAME_INFO_SIZE]u8 = [0; MAX_FRAME_INFO_SIZE];
        * = writeU32LE(buffer[0..4], 0, LZ4F_MAGIC_NUMBER);

        let flg: u8 = FLG_SUPPORTED_VERSION_BITS;
        if (_.block_checksums) {
            flg |= FLG_BLOCK_CHECKSUMS;
        }
        if (_.content_checksum) {
            flg |= FLG_CONTENT_CHECKSUM;
        }
        if (_.block_mode == .Independent) {
            flg |= FLG_INDEPENDENT_BLOCKS;
        }
        buffer[4] = flg;
        buffer[5] = _.block_size.toCode() << BD_BLOCK_SIZE_MASK_RSHIFT;

        let offset: usize = 6;
        if (_.content_size != null) {
            buffer[4] |= FLG_CONTENT_SIZE;
            * = writeU64LE(buffer[offset..(offset + 8)], 0, _.content_size.?);
            offset += 8;
        }
        if (_.dict_id != null) {
            buffer[4] |= FLG_DICTIONARY_ID;
            * = writeU32LE(buffer[offset..(offset + 4)], 0, _.dict_id.?);
            offset += 4;
        }

        // 1-byte header checksum: (XXH32(descriptor, seed=0) >> 8) & 0xFF
        const h32 = xxh32(buffer[4..offset], 0);
        buffer[offset] = @as(u8, @truncate(h32 >> 8));
        offset += 1;

        @memcpy(output[0..w_size], buffer[0..w_size]);
        return FrameSizeResult.ok(w_size);
    }

    /// Parses and validates an LZ4 frame header from `input`.
    ///
    /// Mirrors `FrameInfo::read`.
    pub static fn read(input: []const u8): FrameInfoResult {
        if (input.len < 4) {
            return FrameInfoResult.fail(FrameError.ioError(.UnexpectedEof));
        }
        const magic_num = readU32LE(input, 0) ?? 0;

        if (magic_num == LZ4F_LEGACY_MAGIC_NUMBER) {
            let legacy = FrameInfo.default();
            legacy.block_size = .Max8MB;
            legacy.legacy_frame = true;
            return FrameInfoResult.ok(legacy);
        }

        if (magic_num >= LZ4F_SKIPPABLE_MAGIC_START && magic_num <= LZ4F_SKIPPABLE_MAGIC_END) {
            if (input.len < 8) {
                return FrameInfoResult.fail(FrameError.ioError(.UnexpectedEof));
            }
            const user_data_len = readU32LE(input, 4) ?? 0;
            return FrameInfoResult.fail(FrameError.skippableFrame(user_data_len));
        }

        if (magic_num != LZ4F_MAGIC_NUMBER) {
            return FrameInfoResult.fail(FrameError.wrongMagicNumber());
        }

        if (input.len < MIN_FRAME_INFO_SIZE) {
            return FrameInfoResult.fail(FrameError.ioError(.UnexpectedEof));
        }

        const flg_byte = input[4];
        const bd_byte = input[5];

        if ((flg_byte & FLG_VERSION_MASK) != FLG_SUPPORTED_VERSION_BITS) {
            return FrameInfoResult.fail(FrameError.unsupportedVersion(flg_byte & FLG_VERSION_MASK));
        }

        if ((flg_byte & FLG_RESERVED_MASK) != 0 || (bd_byte & BD_RESERVED_MASK) != 0) {
            return FrameInfoResult.fail(FrameError.reservedBitsSet());
        }

        const block_mode: BlockMode = if ((flg_byte & FLG_INDEPENDENT_BLOCKS) != 0) .Independent else .Linked;
        const content_checksum = (flg_byte & FLG_CONTENT_CHECKSUM) != 0;
        const block_checksums = (flg_byte & FLG_BLOCK_CHECKSUMS) != 0;

        const bs_code: u8 = (bd_byte & BD_BLOCK_SIZE_MASK) >> BD_BLOCK_SIZE_MASK_RSHIFT;
        let block_size: BlockSize = .Max64KB;
        if (bs_code == 4) {
            block_size = .Max64KB;
        } else if (bs_code == 5) {
            block_size = .Max256KB;
        } else if (bs_code == 6) {
            block_size = .Max1MB;
        } else if (bs_code == 7) {
            block_size = .Max4MB;
        } else {
            return FrameInfoResult.fail(FrameError.unsupportedBlocksize(bs_code));
        }

        let pos: usize = 6;
        let content_size: u64? = null;
        if ((flg_byte & FLG_CONTENT_SIZE) != 0) {
            if (pos + 8 > input.len) {
                return FrameInfoResult.fail(FrameError.ioError(.UnexpectedEof));
            }
            content_size = readU64LE(input, pos);
            pos += 8;
        }

        let dict_id: u32? = null;
        if ((flg_byte & FLG_DICTIONARY_ID) != 0) {
            if (pos + 4 > input.len) {
                return FrameInfoResult.fail(FrameError.ioError(.UnexpectedEof));
            }
            dict_id = readU32LE(input, pos);
            pos += 4;
        }

        if (pos >= input.len) {
            return FrameInfoResult.fail(FrameError.ioError(.UnexpectedEof));
        }
        const expected_checksum = input[pos];
        const header_hash: u8 = @as(u8, @truncate(xxh32(input[4..pos], 0) >> 8));
        if (header_hash != expected_checksum) {
            return FrameInfoResult.fail(FrameError.headerChecksumError());
        }

        return FrameInfoResult.ok(FrameInfo{
            content_size: content_size,
            dict_id: dict_id,
            block_size: block_size,
            block_mode: block_mode,
            block_checksums: block_checksums,
            content_checksum: content_checksum,
            legacy_frame: false,
        });
    }
}

/// Tag identifying a frame data block header variant.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BlockInfoKind {
    /// Compressed LZ4 block of `len` bytes.
    Compressed,
    /// Uncompressed raw block of `len` bytes.
    Uncompressed,
    /// Zero-length EndMark terminating the frame.
    EndMark,
}

/// Result of reading a 4-byte `BlockInfo` header.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BlockInfoResult {
    /// True if parsing succeeded.
    pub is_ok: bool,
    /// Parsed `BlockInfo` when `is_ok == true`.
    pub value: BlockInfo = BlockInfo.endMark(),
    /// Error detail when `is_ok == false`.
    pub err: FrameError = FrameError.invalidBlockInfo(),

    /// Creates a successful `BlockInfoResult`.
    pub static fn ok(info: BlockInfo): BlockInfoResult {
        return BlockInfoResult{ is_ok: true, value: info };
    }

    /// Creates a failed `BlockInfoResult`.
    pub static fn fail(e: FrameError): BlockInfoResult {
        return BlockInfoResult{ is_ok: false, err: e };
    }
}

/// 4-byte block size header preceding each data block in an LZ4 frame.
///
/// Mirrors `lz4_flex::frame::header::BlockInfo`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BlockInfo {
    /// Variant (`Compressed`, `Uncompressed`, or `EndMark`).
    pub kind: BlockInfoKind,
    /// Payload length in bytes (`0` for `EndMark`).
    pub len: u32 = 0,

    /// Constructs `BlockInfo::Compressed(len)`.
    pub static fn compressed(n: u32): BlockInfo {
        return BlockInfo{ kind: .Compressed, len: n };
    }

    /// Constructs `BlockInfo::Uncompressed(len)`.
    pub static fn uncompressed(n: u32): BlockInfo {
        return BlockInfo{ kind: .Uncompressed, len: n };
    }

    /// Constructs `BlockInfo::EndMark`.
    pub static fn endMark(): BlockInfo {
        return BlockInfo{ kind: .EndMark, len: 0 };
    }

    /// Decodes a 4-byte little-endian `BlockInfo` header from `input`.
    ///
    /// Mirrors `BlockInfo::read`.
    pub static fn read(input: []const u8): BlockInfoResult {
        const size_opt = readU32LE(input, 0);
        if (size_opt == null) {
            return BlockInfoResult.fail(FrameError.ioError(.UnexpectedEof));
        }
        const raw = size_opt.?;
        if (raw == 0) {
            return BlockInfoResult.ok(BlockInfo.endMark());
        }
        if ((raw & BLOCK_UNCOMPRESSED_SIZE_BIT) != 0) {
            return BlockInfoResult.ok(BlockInfo.uncompressed(raw & (~BLOCK_UNCOMPRESSED_SIZE_BIT)));
        }
        return BlockInfoResult.ok(BlockInfo.compressed(raw));
    }

    /// Encodes this `BlockInfo` as 4 little-endian bytes into `output`.
    ///
    /// Mirrors `BlockInfo::write`.
    pub fn write(output: []u8): FrameSizeResult {
        if (output.len < BLOCK_INFO_SIZE) {
            return FrameSizeResult.fail(FrameError.ioError(.WriteZero));
        }
        let wire: u32 = 0;
        match (_.kind) {
            .Compressed => {
                if (_.len == 0 || (_.len & BLOCK_UNCOMPRESSED_SIZE_BIT) != 0) {
                    return FrameSizeResult.fail(FrameError.invalidBlockInfo());
                }
                wire = _.len;
            }
            .Uncompressed => {
                if ((_.len & BLOCK_UNCOMPRESSED_SIZE_BIT) != 0) {
                    return FrameSizeResult.fail(FrameError.invalidBlockInfo());
                }
                wire = _.len | BLOCK_UNCOMPRESSED_SIZE_BIT;
            }
            .EndMark => {
                wire = 0;
            }
        }
        if (!writeU32LE(output[0..4], 0, wire)) {
            return FrameSizeResult.fail(FrameError.ioError(.WriteZero));
        }
        return FrameSizeResult.ok(BLOCK_INFO_SIZE);
    }
}
