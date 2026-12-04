// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// LZ4 Frame Format errors and streaming I/O traits (1:1 port of Rust `lz4_flex::frame::Error`
/// plus `Read`, `Write`, and `BufRead` abstractions).

import { CompressError, DecompressError, Display } from "../block/types.cp";

/// Compile-time feature flag mirroring Cargo `frame`.
pub const FEATURE_FRAME: bool = true;

/// Compile-time feature flag mirroring Cargo `std`.
pub const FEATURE_STD: bool = true;

/// I/O error classification mirroring `std::io::ErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IoErrorKind {
    /// No error.
    None,
    /// An unexpected end-of-file was encountered before filling the requested buffer.
    UnexpectedEof,
    /// Data was malformed or failed validation.
    InvalidData,
    /// Destination buffer did not have enough space for a write.
    WriteZero,
    /// The operation was interrupted and may be retried.
    Interrupted,
    /// Any other I/O or codec error.
    Other,
}

/// Tag identifying the specific `FrameError` variant.
///
/// Mirrors `lz4_flex::frame::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum FrameErrorKind {
    /// Block compression error.
    CompressionError,
    /// Block decompression error.
    DecompressionError,
    /// Underlying I/O error.
    IoError,
    /// Unsupported block size code in frame header BD byte.
    UnsupportedBlocksize,
    /// Unsupported frame version bits in frame header FLG byte.
    UnsupportedVersion,
    /// Wrong 4-byte magic number for the LZ4 frame format.
    WrongMagicNumber,
    /// Reserved bits were non-zero in FLG or BD byte.
    ReservedBitsSet,
    /// Block header info is malformed (e.g. zero compressed length or MSB set).
    InvalidBlockInfo,
    /// Encoded block size exceeds the maximum block size declared in the frame header.
    BlockTooBig,
    /// Frame header XXH32 checksum mismatch.
    HeaderChecksumError,
    /// Block XXH32 checksum mismatch.
    BlockChecksumError,
    /// Content XXH32 checksum mismatch.
    ContentChecksumError,
    /// Encountered an LZ4 skippable frame; `skippable_len` holds the user data length to skip.
    SkippableFrame,
    /// Frame declares a dictionary ID, which is currently unsupported.
    DictionaryNotSupported,
    /// Decoded or encoded content length does not match `FrameInfo.content_size`.
    ContentLengthError,
}

/// Errors that can occur when compressing or decompressing the LZ4 frame format.
///
/// Mirrors `lz4_flex::frame::Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FrameError {
    /// Specific error variant.
    pub kind: FrameErrorKind,
    /// Underlying block compression error when `kind == .CompressionError`.
    pub compress_err: CompressError = .OutputTooSmall,
    /// Underlying block decompression error when `kind == .DecompressionError`.
    pub decompress_err: DecompressError = DecompressError.expectedAnotherByte(),
    /// Underlying I/O error kind when `kind == .IoError`.
    pub io_kind: IoErrorKind = .None,
    /// Invalid block size or version byte when `kind == .UnsupportedBlocksize` / `.UnsupportedVersion`.
    pub code_byte: u8 = 0,
    /// Length of user data in a skippable frame when `kind == .SkippableFrame`.
    pub skippable_len: u32 = 0,
    /// Expected content length when `kind == .ContentLengthError`.
    pub expected_len: u64 = 0,
    /// Actual content length when `kind == .ContentLengthError`.
    pub actual_len: u64 = 0,

    /// Constructs `FrameError::CompressionError`.
    pub static fn compressionError(e: CompressError): FrameError {
        return FrameError{ kind: .CompressionError, compress_err: e };
    }

    /// Constructs `FrameError::DecompressionError`.
    pub static fn decompressionError(e: DecompressError): FrameError {
        return FrameError{ kind: .DecompressionError, decompress_err: e };
    }

    /// Constructs `FrameError::IoError`.
    pub static fn ioError(k: IoErrorKind): FrameError {
        return FrameError{ kind: .IoError, io_kind: k };
    }

    /// Constructs `FrameError::UnsupportedBlocksize`.
    pub static fn unsupportedBlocksize(code: u8): FrameError {
        return FrameError{ kind: .UnsupportedBlocksize, code_byte: code };
    }

    /// Constructs `FrameError::UnsupportedVersion`.
    pub static fn unsupportedVersion(ver: u8): FrameError {
        return FrameError{ kind: .UnsupportedVersion, code_byte: ver };
    }

    /// Constructs `FrameError::WrongMagicNumber`.
    pub static fn wrongMagicNumber(): FrameError {
        return FrameError{ kind: .WrongMagicNumber };
    }

    /// Constructs `FrameError::ReservedBitsSet`.
    pub static fn reservedBitsSet(): FrameError {
        return FrameError{ kind: .ReservedBitsSet };
    }

    /// Constructs `FrameError::InvalidBlockInfo`.
    pub static fn invalidBlockInfo(): FrameError {
        return FrameError{ kind: .InvalidBlockInfo };
    }

    /// Constructs `FrameError::BlockTooBig`.
    pub static fn blockTooBig(): FrameError {
        return FrameError{ kind: .BlockTooBig };
    }

    /// Constructs `FrameError::HeaderChecksumError`.
    pub static fn headerChecksumError(): FrameError {
        return FrameError{ kind: .HeaderChecksumError };
    }

    /// Constructs `FrameError::BlockChecksumError`.
    pub static fn blockChecksumError(): FrameError {
        return FrameError{ kind: .BlockChecksumError };
    }

    /// Constructs `FrameError::ContentChecksumError`.
    pub static fn contentChecksumError(): FrameError {
        return FrameError{ kind: .ContentChecksumError };
    }

    /// Constructs `FrameError::SkippableFrame`.
    pub static fn skippableFrame(user_data_len: u32): FrameError {
        return FrameError{ kind: .SkippableFrame, skippable_len: user_data_len };
    }

    /// Constructs `FrameError::DictionaryNotSupported`.
    pub static fn dictionaryNotSupported(): FrameError {
        return FrameError{ kind: .DictionaryNotSupported };
    }

    /// Constructs `FrameError::ContentLengthError`.
    pub static fn contentLengthError(expected: u64, actual: u64): FrameError {
        return FrameError{
            kind: .ContentLengthError,
            expected_len: expected,
            actual_len: actual,
        };
    }

    /// Maps this `FrameError` to its corresponding `IoErrorKind` (mirrors `From<Error> for io::Error`).
    pub fn toIoErrorKind(): IoErrorKind {
        match (_.kind) {
            .IoError => return _.io_kind,
            .CompressionError => return .Other,
            .DecompressionError => return .Other,
            .SkippableFrame => return .Other,
            .DictionaryNotSupported => return .Other,
            .WrongMagicNumber => return .InvalidData,
            .UnsupportedBlocksize => return .InvalidData,
            .UnsupportedVersion => return .InvalidData,
            .ReservedBitsSet => return .InvalidData,
            .InvalidBlockInfo => return .InvalidData,
            .BlockTooBig => return .InvalidData,
            .HeaderChecksumError => return .InvalidData,
            .ContentChecksumError => return .InvalidData,
            .BlockChecksumError => return .InvalidData,
            .ContentLengthError => return .InvalidData,
        }
    }
}

impl Display for FrameError {
    fn description(): string {
        match (_.kind) {
            .CompressionError => return "LZ4 block compression error",
            .DecompressionError => return "LZ4 block decompression error",
            .IoError => return "I/O error during LZ4 frame operation",
            .UnsupportedBlocksize => return "unsupported LZ4 frame block size",
            .UnsupportedVersion => return "unsupported LZ4 frame version",
            .WrongMagicNumber => return "wrong magic number for LZ4 frame format",
            .ReservedBitsSet => return "reserved bits set in LZ4 frame header",
            .InvalidBlockInfo => return "malformed LZ4 frame block header",
            .BlockTooBig => return "LZ4 frame block larger than declared maximum block size",
            .HeaderChecksumError => return "LZ4 frame header checksum mismatch",
            .BlockChecksumError => return "LZ4 frame block checksum mismatch",
            .ContentChecksumError => return "LZ4 frame content checksum mismatch",
            .SkippableFrame => return "encountered LZ4 skippable frame",
            .DictionaryNotSupported => return "external dictionaries are not supported in LZ4 frames",
            .ContentLengthError => return "LZ4 frame content length mismatch",
        }
    }
}

/// Result of a frame operation returning no payload value or `FrameError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FrameUnitResult {
    /// True on success.
    pub is_ok: bool,
    /// Error detail when `is_ok == false`.
    pub err: FrameError = FrameError.wrongMagicNumber(),

    /// Creates a successful unit result.
    pub static fn ok(): FrameUnitResult {
        return FrameUnitResult{ is_ok: true };
    }

    /// Creates a failed unit result.
    pub static fn fail(e: FrameError): FrameUnitResult {
        return FrameUnitResult{ is_ok: false, err: e };
    }
}

/// Result of a frame operation returning a `usize` byte count or `FrameError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FrameSizeResult {
    /// True on success.
    pub is_ok: bool,
    /// Byte count when `is_ok == true`.
    pub value: usize = 0,
    /// Error detail when `is_ok == false`.
    pub err: FrameError = FrameError.wrongMagicNumber(),

    /// Creates a successful size result.
    pub static fn ok(n: usize): FrameSizeResult {
        return FrameSizeResult{ is_ok: true, value: n };
    }

    /// Creates a failed size result.
    pub static fn fail(e: FrameError): FrameSizeResult {
        return FrameSizeResult{ is_ok: false, err: e };
    }

    /// Unwraps the byte count or panics on error.
    pub fn unwrap(): usize {
        if (!_.is_ok) {
            @panic("FrameSizeResult.unwrap() called on error");
        }
        return _.value;
    }
}

/// Result of a `BufRead.fillBuf` call returning a read-only byte slice or `FrameError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BufSliceResult {
    /// True on success.
    pub is_ok: bool,
    /// Buffered slice when `is_ok == true` (empty slice indicates EOF).
    pub data: []const u8 = "",
    /// Error detail when `is_ok == false`.
    pub err: FrameError = FrameError.wrongMagicNumber(),

    /// Creates a successful slice result.
    pub static fn ok(data: []const u8): BufSliceResult {
        return BufSliceResult{ is_ok: true, data: data };
    }

    /// Creates a failed slice result.
    pub static fn fail(e: FrameError): BufSliceResult {
        return BufSliceResult{ is_ok: false, err: e };
    }
}

/// Streaming byte reader trait mirroring `std::io::Read` for `FrameDecoder`.
pub trait Read {
    /// Reads up to `buf.len` bytes into `buf`, returning bytes read (`0` on EOF).
    fn read(*_, buf: []u8): FrameSizeResult;

    /// Reads the exact number of bytes required to fill `buf`, or returns `UnexpectedEof`.
    fn readExact(*_, buf: []u8): FrameUnitResult;
}

/// Buffered streaming reader trait mirroring `std::io::BufRead` for `FrameDecoder`.
pub trait BufRead {
    /// Returns the contents of the internal buffer, filling it with more data if empty.
    fn fillBuf(*_): BufSliceResult;

    /// Marks `amt` bytes as consumed from the internal buffer.
    fn consume(*_, amt: usize);
}

/// Streaming byte writer trait mirroring `std::io::Write` for `FrameEncoder`.
pub trait Write {
    /// Writes bytes from `buf`, returning the number of bytes written.
    fn write(*_, buf: []const u8): FrameSizeResult;

    /// Writes all bytes from `buf` to the underlying sink.
    fn writeAll(*_, buf: []const u8): FrameUnitResult;

    /// Flushes any buffered data to the underlying writer.
    fn flush(*_): FrameUnitResult;
}

/// In-memory byte slice reader implementing `Read`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SliceReader {
    /// Underlying input slice.
    pub data: []const u8,
    /// Current read cursor.
    pub cursor: usize,

    /// Creates a new `SliceReader` positioned at offset `0`.
    pub static fn init(data: []const u8): SliceReader {
        return SliceReader{ data: data, cursor: 0 };
    }

    /// Returns the number of unread bytes remaining.
    pub fn remaining(): usize {
        return _.data.len - _.cursor;
    }
}

impl Read for SliceReader {
    fn read(*_, buf: []u8): FrameSizeResult {
        const avail = _.data.len - _.cursor;
        if (avail == 0 || buf.len == 0) {
            return FrameSizeResult.ok(0);
        }
        const n = if (avail < buf.len) avail else buf.len;
        @memcpy(buf[0..n], _.data[_.cursor..(_.cursor + n)]);
        _.cursor += n;
        return FrameSizeResult.ok(n);
    }

    fn readExact(*_, buf: []u8): FrameUnitResult {
        const avail = _.data.len - _.cursor;
        if (avail < buf.len) {
            return FrameUnitResult.fail(FrameError.ioError(.UnexpectedEof));
        }
        if (buf.len > 0) {
            @memcpy(buf[0..buf.len], _.data[_.cursor..(_.cursor + buf.len)]);
            _.cursor += buf.len;
        }
        return FrameUnitResult.ok();
    }
}

/// Fixed-buffer in-memory slice writer implementing `Write`.
@[Debug]
pub struct SliceWriter {
    /// Destination mutable slice.
    pub data: []u8,
    /// Current write position.
    pub cursor: usize,

    /// Creates a new `SliceWriter` positioned at offset `0`.
    pub static fn init(data: []u8): SliceWriter {
        return SliceWriter{ data: data, cursor: 0 };
    }

    /// Returns the written prefix slice `[0..cursor]`.
    pub fn written(): []const u8 {
        return _.data[0.._.cursor];
    }
}

impl Write for SliceWriter {
    fn write(*_, buf: []const u8): FrameSizeResult {
        const avail = _.data.len - _.cursor;
        if (buf.len == 0) {
            return FrameSizeResult.ok(0);
        }
        if (avail == 0) {
            return FrameSizeResult.fail(FrameError.ioError(.WriteZero));
        }
        const n = if (avail < buf.len) avail else buf.len;
        @memcpy(_.data[_.cursor..(_.cursor + n)], buf[0..n]);
        _.cursor += n;
        return FrameSizeResult.ok(n);
    }

    fn writeAll(*_, buf: []const u8): FrameUnitResult {
        const avail = _.data.len - _.cursor;
        if (buf.len > avail) {
            return FrameUnitResult.fail(FrameError.ioError(.WriteZero));
        }
        if (buf.len > 0) {
            @memcpy(_.data[_.cursor..(_.cursor + buf.len)], buf[0..buf.len]);
            _.cursor += buf.len;
        }
        return FrameUnitResult.ok();
    }

    fn flush(*_): FrameUnitResult {
        return FrameUnitResult.ok();
    }
}

/// Growable in-memory byte writer backed by `std.ArrayListUnmanaged(u8)` implementing `Write`.
@cfg(FEATURE_STD)
@[Debug]
pub struct VecWriter {
    /// Allocator used for buffer growth.
    pub allocator: std.mem.Allocator,
    /// Dynamic byte storage.
    pub buf: std.ArrayListUnmanaged(u8),

    /// Creates an empty `VecWriter`.
    pub static fn init(allocator: std.mem.Allocator): VecWriter {
        return VecWriter{
            allocator: allocator,
            buf: .empty,
        };
    }

    /// Frees the underlying dynamic buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    /// Returns a read-only slice of all written bytes.
    pub fn written(): []const u8 {
        return _.buf.items;
    }
}

@cfg(FEATURE_STD)
impl Write for VecWriter {
    fn write(*_, data: []const u8): FrameSizeResult {
        if (data.len > 0) {
            _.buf.appendSlice(_.allocator, data) catch {
                return FrameSizeResult.fail(FrameError.ioError(.Other));
            };
        }
        return FrameSizeResult.ok(data.len);
    }

    fn writeAll(*_, data: []const u8): FrameUnitResult {
        if (data.len > 0) {
            _.buf.appendSlice(_.allocator, data) catch {
                return FrameUnitResult.fail(FrameError.ioError(.Other));
            };
        }
        return FrameUnitResult.ok();
    }

    fn flush(*_): FrameUnitResult {
        return FrameUnitResult.ok();
    }
}
