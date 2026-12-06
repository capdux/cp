// Type definitions for CP

import { DecodeVariableLengthBytesError, DecodeFixedLengthBytesError, InvalidLengthError } from "./error.cp";
import { HexToBytesIter } from "./iter.cp";
export class DecodeVecResult {
    data: []u8,
    decode_err: DecodeVariableLengthBytesError,
    is_ok: bool,
}

export class DecodeFixedSliceResult {
    decode_err: DecodeFixedLengthBytesError,
    is_ok: bool,
}

export class DecodeArrayResult {
    value: T,
    decode_err: DecodeFixedLengthBytesError,
    is_ok: bool,
}

export fn decodeToVec(alloc: std.mem.Allocator, hex: &[]u8): !DecodeVecResult;
export fn decodeToSlice(hex: &[]u8, dest: []u8): DecodeFixedSliceResult;
export fn decodeToArray4(hex: &[]u8): DecodeArrayResult<[4]u8>;
export fn decodeToArray16(hex: &[]u8): DecodeArrayResult<[16]u8>;
export fn decodeToArray20(hex: &[]u8): DecodeArrayResult<[20]u8>;
export fn decodeToArray32(hex: &[]u8): DecodeArrayResult<[32]u8>;
export fn decodeToArray64(hex: &[]u8): DecodeArrayResult<[64]u8>;
