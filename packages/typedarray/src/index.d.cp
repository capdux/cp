// Type definitions for CP

import { MAX_ARRAY_LENGTH, clampIsize, asSigned, asUnsigned, clampUint8, packI8, unpackI8, packU8, unpackU8, packU8Clamped, packI16, unpackI16, packU16, unpackU16, packI32, unpackI32, packU32, unpackU32, packF32, unpackF32, packF64, unpackF64, readU16Endian, writeU16Endian, readU32Endian, writeU32Endian, readU64Endian, writeU64Endian } from "./codec.cp";
import { TypedArrayError, SubarrayRange, normalizeSubarrayRange, ArrayBuffer } from "./buffer.cp";
import { validateViewBounds, TypedArray, Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array, Float32Array, Float64Array } from "./views.cp";
import { DataView } from "./dataview.cp";
