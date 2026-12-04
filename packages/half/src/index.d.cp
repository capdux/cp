// Type definitions for CP

import { f32_to_bits, bits_to_f32 } from "./leading_zeros.cp";
import { convert_f32_slice_to_f16_bits, convert_f16_bits_slice_to_f32 } from "./slice.cp";
export fn f32ToBits(x: f32): u32;
export fn bitsToF32(b: u32): f32;
export fn f32SliceToF16(src: &[]f32, dst: []u16): usize;
export fn f16SliceToF32(src: &[]u16, dst: []f32): usize;
