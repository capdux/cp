// Type definitions for CP

import { Vec } from "cap:collections";
import { update_adler32, MZ_ADLER32_INIT } from "./shared.cp";
import { TDEFLFlush, TDEFLStatus, create_comp_flags_from_zip_params } from "./deflate_buffer.cp";
import { CompressorOxide, compress } from "./deflate_core.cp";
import { compress_to_vec, compress_to_vec_zlib } from "./deflate_stream.cp";
import { TINFLStatus } from "./inflate_output_buffer.cp";
import { TINFL_FLAG_PARSE_ZLIB_HEADER, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF, DecompressorOxide } from "./inflate_tables.cp";
import { decompress } from "./inflate_core.cp";
import { decompress_to_vec, decompress_to_vec_zlib, decompress_to_vec_with_limit, decompress_to_vec_zlib_with_limit } from "./inflate_stream.cp";
export error MinizError { OutOfMemory, CompressFailed, DecompressFailed, BufferTooSmall, InvalidLevel, OutputLimitExceeded }

export fn versionString(): string;
export fn compressBound(source_len: usize): usize;
export fn adler32(data: &[]u8): u32;
export fn adler32Update(prev: u32, data: &[]u8): u32;
export fn compressToVec(input: &[]u8, level: u8): []u8 ! MinizError;
export fn compressToVecZlib(input: &[]u8, level: u8): []u8 ! MinizError;
export fn decompressToVec(input: &[]u8): []u8 ! MinizError;
export fn decompressToVecZlib(input: &[]u8): []u8 ! MinizError;
export fn decompressToVecWithLimit(input: &[]u8, max_size: usize): []u8 ! MinizError;
export fn decompressToVecZlibWithLimit(input: &[]u8, max_size: usize): []u8 ! MinizError;
export fn compressToSlice(input: &[]u8, out: []u8, level: u8): usize ! MinizError;
export fn compressToSliceZlib(input: &[]u8, out: []u8, level: u8): usize ! MinizError;
export fn decompressToSlice(input: &[]u8, out: []u8): usize ! MinizError;
export fn decompressToSliceZlib(input: &[]u8, out: []u8): usize ! MinizError;
