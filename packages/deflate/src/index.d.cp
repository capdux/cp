// Type definitions for CP

import { reverseBits, reverseBitsFast, LsbWriter } from "./bitstream.cp";
import { NoChecksum, Adler32Checksum, Crc32Checksum, CompressionLevel, getZlibHeader, isValidZlibHeader, getGzipHeader } from "./checksum.cp";
import { HIGH_MAX_HASH_CHECKS, HIGH_LAZY_IF_LESS_THAN, MAX_HASH_CHECKS, DEFAULT_MAX_HASH_CHECKS, DEFAULT_LAZY_IF_LESS_THAN, FAST_MAX_HASH_CHECKS, FAST_LAZY_IF_LESS_THAN, Compression, MatchingType, SpecialOptions, CompressionOptions, DEFAULT_OPTIONS } from "./compression_options.cp";
import { NUM_LENGTH_CODES, NUM_DISTANCE_CODES, NUM_LITERALS_AND_LENGTHS, MAX_CODE_LENGTH, MIN_MATCH, MAX_MATCH, MIN_DISTANCE, MAX_DISTANCE, END_OF_BLOCK_POSITION, LENGTH_BITS_START, LENGTH_EXTRA_BITS, LENGTH_BASE, DISTANCE_EXTRA_BITS, DISTANCE_BASE, fixedLitLenLengths, FIXED_CODE_LENGTHS_DISTANCE, numExtraBitsForLengthCode, numExtraBitsForDistanceCode, getLengthCode, getDistanceCode, HuffmanCode, LengthAndDistanceBits, createCodesInPlace, HuffmanTable } from "./huffman_table.cp";
import { MIN_NUM_LITERALS_AND_LENGTHS, MIN_NUM_DISTANCES, NUM_CODE_LENGTH_CODES, MAX_CODE_LENGTH_BITS, CODE_LENGTH_ORDER, BlockType, EncodedLength, removeTrailingZeroes, genHuffmanLengths, encodeLengths, DynamicBlockHeader, buildDynamicBlockHeader, calculatePayloadBits, selectBestBlockType } from "./huffman_lengths.cp";
import { StoredLength, LZType, LZValue, lit, ld, FrequencyType, MAX_BUFFER_LENGTH, BufferStatus, DynamicWriter } from "./lzvalue.cp";
import { WINDOW_SIZE, WINDOW_MASK, HASH_BYTES, BUFFER_SIZE, updateHash, hash3Bytes, ChainedHashTable, filledHashTable, InputBuffer } from "./chained_hash_table.cp";
import { MatchResult, getMatchLength, longestMatch, longestMatchFast, ProcessStatus, LZ77Result, processChunkGreedyRle, lz77CompressBlock } from "./lz77.cp";
import { STORED_FIRST_BYTE_FINAL, MAX_STORED_BLOCK_LENGTH, BType, Flush, EncoderState, writeStoredHeader, writeStoredBlock, compressDataStored, flushToBitstream, compressDataFixed, flushDynamicBlock, DeflateState } from "./compress.cp";
import { DeflateEncoder, ZlibEncoder, GzipEncoder } from "./writer.cp";
import { LsbReader, HuffmanDecoder, inflateBytes, inflateBytesZlib, inflateBytesGzip } from "./inflate.cp";
import { GZIP_FLAG_FTEXT, GZIP_FLAG_FHCRC, GZIP_FLAG_FEXTRA, GZIP_FLAG_FNAME, GZIP_FLAG_FCOMMENT, GzipHeader, ParsedGzipHeader, parseGzipHeader, deflateBytesGzipWithHeader } from "./gzip_header.cp";
import { DeflateStreamStats, validateKraftInequality, countActiveSymbols, maxBitLength, inspectDeflateStream, inspectZlibStream, inspectGzipStream } from "./stats.cp";
import { DeflateDecoder, ZlibDecoder, GzipDecoder, isGzipStream, isZlibStream, inflateBytesBounded, inflateBytesZlibBounded, inflateBytesGzipBounded } from "./decoder.cp";
export fn deflateBytesConf(allocator: std.mem.Allocator, input: &[]u8, options: CompressionOptions): ![]u8;
export fn deflateBytes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn deflateBytesZlibConf(allocator: std.mem.Allocator, input: &[]u8, options: CompressionOptions): ![]u8;
export fn deflateBytesZlib(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn deflateBytesGzipConf(allocator: std.mem.Allocator, input: &[]u8, options: CompressionOptions): ![]u8;
export fn deflateBytesGzip(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
