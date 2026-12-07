// Type definitions for CP

import { Error, ErrorKind, errorDescription } from "./error.cp";
import { DecompressOptions, DecompressUnpackedSize, CompressOptions, CompressUnpackedSize } from "./options.cp";
import { Vec2D, ByteCursor, ByteSink } from "./util.cp";
import { XZ_MAGIC, XZ_MAGIC_FOOTER, CheckMethod, StreamFlags, StreamHeader, crc32Checksum, crc64Checksum, sha256Checksum } from "./xz_format.cp";
import { LzAccumBuffer, LzCircularBuffer, LzBuffer } from "./lzbuffer.cp";
import { RangeDecoder, BitTree, LenDecoder } from "./decode_rangecoder.cp";
import { MAX_REQUIRED_INPUT, ProcessingMode, ProcessingStatus, LzmaProperties, LzmaParams, DecoderState, LzmaDecoder } from "./decode_lzma.cp";
import { Lzma2Decoder } from "./decode_lzma2.cp";
import { decodeXzStream, getMultibyte } from "./decode_xz.cp";
import { Stream } from "./decode_stream.cp";
import { RangeEncoder } from "./encode_rangecoder.cp";
import { LzmaEncoder, encodeLzma2Stream } from "./encode_lzma.cp";
import { encodeXzStream, encodeXzStreamWithCheck, writeMultibyte } from "./encode_xz.cp";
export fn lzmaDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;
export fn lzmaDecompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &DecompressOptions): []u8 ! Error;
export fn lzmaCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;
export fn lzmaCompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &CompressOptions): []u8 ! Error;
export fn lzma2Decompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;
export fn lzma2Compress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;
export fn xzDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;
export fn xzCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;
export fn xzCompressWithCheck(allocator: std.mem.Allocator, input: &[]u8, check_method: CheckMethod): []u8 ! Error;
