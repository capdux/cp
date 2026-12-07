// Source: crates.io/cranelift-bitset@0.138.1 (https://github.com/bytecodealliance/wasmtime, Apache-2.0 WITH LLVM-exception) | Upstream LOC: 1239 -> CP LOC: 1246 (100.6%)
//
// Bitsets for Cranelift.
//
// This package provides two bitset families:
//   1. ScalarBitSet{U8,U16,U32,U64,U128,Usize}: Small bitsets built on a single primitive integer.
//   2. CompoundBitSet / CompoundBitSetU32: Dynamically-sized bitsets backed by heap-allocated scalar words.

export {
    ScalarBitSetU8,
    ScalarIterU8,
    ScalarBitSetU16,
    ScalarIterU16,
    ScalarBitSetU32,
    ScalarIterU32,
    ScalarBitSetU64,
    ScalarIterU64,
    ScalarBitSetU128,
    ScalarIterU128,
    ScalarBitSetUsize,
    ScalarIterUsize,
} from "./scalar.cp";

export {
    CompoundBitSet,
    CompoundIter,
    CompoundScalarIter,
    CompoundBitSetU32,
    CompoundIterU32,
    CompoundScalarIterU32,
} from "./compound.cp";
