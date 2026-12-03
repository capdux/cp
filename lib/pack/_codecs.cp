// Source: Absorbed from /data/dev/bun/src/zlib/zlib.cp | Synced: 2026-11-23T01:34:34Z
// ============================================================================
// lib/pack/_codecs.cp — Zlib / Brotli / Zstd 底层 C-FFI 声明与状态枚举
// 吸收自 Bun src/zlib/zlib.cp, src/brotli/brotli.cp, src/zstd/zstd.cp
// ============================================================================

pub @c struct z_stream_s {
    next_in: [*c]const u8,
    avail_in: u32,
    total_in: usize,
    next_out: [*c]u8,
    avail_out: u32,
    total_out: usize,
    msg: [*c]const u8,
    state: *!?,
    zalloc: *!?,
    zfree: *!?,
    opaque_ctx: *!?,
    data_type: i32,
    adler: usize,
    reserved: usize,
}

pub type ZStream = z_stream_s;

pub @c struct BrotliDecoderStateStruct {
    _opaque: i32,
}

pub @c struct BrotliEncoderStateStruct {
    _opaque: i32,
}

pub @c {
    // Zlib C-FFI (One-shot wrappers)
    fn zlibVersion(): [*c]const u8;
    fn compress(dest: [*c]u8, destLen: *usize, source: [*c]const u8, sourceLen: usize): i32;
    fn compress2(dest: [*c]u8, destLen: *usize, source: [*c]const u8, sourceLen: usize, level: i32): i32;
    fn compressBound(sourceLen: usize): usize;
    fn uncompress(dest: [*c]u8, destLen: *usize, source: [*c]const u8, sourceLen: usize): i32;

    // Zstd C-FFI
    fn ZSTD_compress(dst: [*c]u8, dstCapacity: usize, src: [*c]const u8, srcSize: usize, compressionLevel: i32): usize;
    fn ZSTD_decompress(dst: [*c]u8, dstCapacity: usize, src: [*c]const u8, compressedSize: usize): usize;
    fn ZSTD_compressBound(srcSize: usize): usize;
    fn ZSTD_isError(code: usize): u32;
    fn ZSTD_getErrorName(code: usize): [*c]const u8;
    fn ZSTD_defaultCLevel(): i32;
    fn ZSTD_findDecompressedSize(src: *const !?, srcSize: usize): u64;

    // Brotli C-FFI
    fn BrotliDecoderCreateInstance(alloc_func: *!?, free_func: *!?, opaque_ctx: *!?): (*BrotliDecoderStateStruct)?;
    fn BrotliDecoderDestroyInstance(state: *BrotliDecoderStateStruct);
    fn BrotliEncoderMaxCompressedSize(input_size: usize): usize;
}

/// Zlib 原生流式压缩与解压 C-FFI 接口容器（避免与顶层高级 API 同名冲突）
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NativeZlib {
    pub static extern fn deflateInit2_(strm: *z_stream_s, level: i32, method: i32, windowBits: i32, memLevel: i32, strategy: i32, version: [*c]const u8, stream_size: i32): i32;
    pub static extern fn deflate(strm: *z_stream_s, flush: i32): i32;
    pub static extern fn deflateEnd(strm: *z_stream_s): i32;
    pub static extern fn deflateReset(strm: *z_stream_s): i32;
    pub static extern fn deflateBound(strm: *z_stream_s, sourceLen: usize): usize;
    pub static extern fn inflateInit2_(strm: *z_stream_s, windowBits: i32, version: [*c]const u8, stream_size: i32): i32;
    pub static extern fn inflate(strm: *z_stream_s, flush: i32): i32;
    pub static extern fn inflateEnd(strm: *z_stream_s): i32;
    pub static extern fn inflateReset(strm: *z_stream_s): i32;
    pub static extern fn crc32(crc: usize, buf: [*c]const u8, len: u32): usize;
}

pub const Z_MIN_WBITS: i32 = 8;
pub const Z_MAX_WBITS: i32 = 15;
pub const Z_DEFAULT_COMPRESSION: i32 = -1;
pub const Z_NO_COMPRESSION: i32 = 0;
pub const Z_BEST_SPEED: i32 = 1;
pub const Z_BEST_COMPRESSION: i32 = 9;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ZlibFlush: i32 {
    NoFlush = 0,
    PartialFlush = 1,
    SyncFlush = 2,
    FullFlush = 3,
    Finish = 4,
    Block = 5,
    Trees = 6,
}

pub enum ZlibStatus: i32 {
    Ok = 0,
    StreamEnd = 1,
    NeedDict = 2,
    Errno = -1,
    StreamError = -2,
    DataError = -3,
    MemError = -4,
    BufError = -5,
    VersionError = -6,

    static fn isSuccess(code: i32): bool {
        return code == 0 || code == 1;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BrotliOperation: i32 {
    Process = 0,
    Flush = 1,
    Finish = 2,
    EmitMetadata = 3,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CompressionFormat: u8 {
    RawDeflate = 0,
    Zlib = 1,
    Gzip = 2,
    Brotli = 3,
    Zstd = 4,

    static fn contentEncodingName(fmt: CompressionFormat): []const u8 {
        if (fmt == CompressionFormat.Gzip) { return "gzip"; }
        if (fmt == CompressionFormat.Zlib) { return "deflate"; }
        if (fmt == CompressionFormat.Brotli) { return "br"; }
        if (fmt == CompressionFormat.Zstd) { return "zstd"; }
        return "identity";
    }

    static fn fromAcceptEncoding(header: []const u8): CompressionFormat {
        // 优先级：zstd > br > gzip > deflate
        if (containsToken(header, "zstd")) { return CompressionFormat.Zstd; }
        if (containsToken(header, "br")) { return CompressionFormat.Brotli; }
        if (containsToken(header, "gzip")) { return CompressionFormat.Gzip; }
        if (containsToken(header, "deflate")) { return CompressionFormat.Zlib; }
        return CompressionFormat.RawDeflate;
    }
}

fn containsToken(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0 || haystack.len < needle.len) { return false; }
    let limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) {
        if (haystack[i .. i + needle.len] == needle) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// 纯算术计算 Zlib / Zstd / Brotli 压缩上界估计（无需链接底层 C 库即可预分配缓冲区）
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CompressBoundEstimator {
    pub static fn zlibBound(source_len: usize): usize {
        return source_len + (source_len >> 12) + (source_len >> 14) + (source_len >> 25) + 13;
    }

    pub static fn zstdBound(source_len: usize): usize {
        let margin: usize = if (source_len < 131072) (((131072 as usize) - source_len) >> 11) else (0 as usize);
        return source_len + (source_len >> 8) + margin + 64;
    }

    pub static fn brotliBound(source_len: usize): usize {
        if (source_len == 0) {
            return 2;
        }
        const num_large_blocks = source_len >> 14;
        const overhead = 2 + (4 * num_large_blocks) + 3 + 1;
        return source_len + overhead + 58;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Zlib {
    pub static fn bound(source_len: usize): usize {
        return CompressBoundEstimator.zlibBound(source_len);
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Deflate {
    pub static fn bound(source_len: usize): usize {
        return CompressBoundEstimator.zlibBound(source_len);
    }
}
