// Type definitions for CP

import { readU32LE, writeU32LE } from "cap:bin";
import { compressInto } from "./block/compress.cp";
import { decompressInto } from "./block/decompress_safe.cp";
export fn maxCompressedLen(input_len: usize): usize;
export fn compressBlock(src: &[]u8, dst: []u8): i64;
export fn decompressBlock(src: &[]u8, dst: []u8): i64;
export fn compressWithSize(src: &[]u8, dst: []u8): i64;
export fn decompressWithSize(src: &[]u8, dst: []u8): i64;
