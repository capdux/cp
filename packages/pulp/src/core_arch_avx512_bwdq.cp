// x86 AVX-512BW / AVX-512DQ / AVX-512CD masked integer intrinsics (pure CP).
// Port of crates.io/pulp/src/core_arch/x86/avx512{bw,dq,cd}.rs.

import { I16x32, I32x16, I64x8, I8x64, U16x32, U32x16, U64x8, U8x64 } from "./types.cp";

pub struct Avx512BwDqArch {
    pub static fn tryNew(): Avx512BwDqArch { return Avx512BwDqArch {}; }

    pub fn _mm512_mask_add_epi8(src: I8x64, k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epi8(k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epi8(src: I8x64, k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epi8(k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epi8(src: I8x64, k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epi8(k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epi8(src: I8x64, k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epi8(k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epi8(src: I8x64, k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epi8(k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epi8(src: I8x64, k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epi8(k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epi8(k: u64, a: I8x64, b: I8x64): I8x64 {
        let r = I8x64 { v: a.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epi8_mask(a: I8x64, b: I8x64): u64 {
        let mask: u64 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u64, 1) << @as(u6, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epi8_mask(a: I8x64, b: I8x64): u64 {
        let mask: u64 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u64, 1) << @as(u6, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epi8_mask(a: I8x64, b: I8x64): u64 {
        let mask: u64 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u64, 1) << @as(u6, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_mask_add_epu8(src: U8x64, k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epu8(k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epu8(src: U8x64, k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epu8(k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epu8(src: U8x64, k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epu8(k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epu8(src: U8x64, k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epu8(k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epu8(src: U8x64, k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epu8(k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epu8(src: U8x64, k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64 { v: src.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epu8(k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64.zero();
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epu8(k: u64, a: U8x64, b: U8x64): U8x64 {
        let r = U8x64 { v: a.v };
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (((k >> @as(u6, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epu8_mask(a: U8x64, b: U8x64): u64 {
        let mask: u64 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u64, 1) << @as(u6, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epu8_mask(a: U8x64, b: U8x64): u64 {
        let mask: u64 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u64, 1) << @as(u6, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epu8_mask(a: U8x64, b: U8x64): u64 {
        let mask: u64 = 0;
        let i: usize = 0;
        while (i < 64) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u64, 1) << @as(u6, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_mask_add_epi16(src: I16x32, k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epi16(k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epi16(src: I16x32, k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epi16(k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epi16(src: I16x32, k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epi16(k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epi16(src: I16x32, k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epi16(k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epi16(src: I16x32, k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epi16(k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epi16(src: I16x32, k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epi16(k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epi16(k: u32, a: I16x32, b: I16x32): I16x32 {
        let r = I16x32 { v: a.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epi16_mask(a: I16x32, b: I16x32): u32 {
        let mask: u32 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epi16_mask(a: I16x32, b: I16x32): u32 {
        let mask: u32 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epi16_mask(a: I16x32, b: I16x32): u32 {
        let mask: u32 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_mask_add_epu16(src: U16x32, k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epu16(k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epu16(src: U16x32, k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epu16(k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epu16(src: U16x32, k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epu16(k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epu16(src: U16x32, k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epu16(k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epu16(src: U16x32, k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epu16(k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epu16(src: U16x32, k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32 { v: src.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epu16(k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32.zero();
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epu16(k: u32, a: U16x32, b: U16x32): U16x32 {
        let r = U16x32 { v: a.v };
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (((k >> @as(u5, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epu16_mask(a: U16x32, b: U16x32): u32 {
        let mask: u32 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epu16_mask(a: U16x32, b: U16x32): u32 {
        let mask: u32 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epu16_mask(a: U16x32, b: U16x32): u32 {
        let mask: u32 = 0;
        let i: usize = 0;
        while (i < 32) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u32, 1) << @as(u5, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_mask_add_epi32(src: I32x16, k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epi32(k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epi32(src: I32x16, k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epi32(k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epi32(src: I32x16, k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epi32(k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epi32(src: I32x16, k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epi32(k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epi32(src: I32x16, k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epi32(k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epi32(src: I32x16, k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epi32(k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epi32(k: u16, a: I32x16, b: I32x16): I32x16 {
        let r = I32x16 { v: a.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epi32_mask(a: I32x16, b: I32x16): u16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u16, 1) << @as(u4, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epi32_mask(a: I32x16, b: I32x16): u16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u16, 1) << @as(u4, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epi32_mask(a: I32x16, b: I32x16): u16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u16, 1) << @as(u4, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_mask_add_epu32(src: U32x16, k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epu32(k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epu32(src: U32x16, k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epu32(k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epu32(src: U32x16, k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epu32(k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epu32(src: U32x16, k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epu32(k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epu32(src: U32x16, k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epu32(k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epu32(src: U32x16, k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16 { v: src.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epu32(k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16.zero();
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epu32(k: u16, a: U32x16, b: U32x16): U32x16 {
        let r = U32x16 { v: a.v };
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (((k >> @as(u4, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epu32_mask(a: U32x16, b: U32x16): u16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u16, 1) << @as(u4, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epu32_mask(a: U32x16, b: U32x16): u16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u16, 1) << @as(u4, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epu32_mask(a: U32x16, b: U32x16): u16 {
        let mask: u16 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u16, 1) << @as(u4, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_mask_add_epi64(src: I64x8, k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epi64(k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epi64(src: I64x8, k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epi64(k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epi64(src: I64x8, k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epi64(k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epi64(src: I64x8, k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epi64(k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epi64(src: I64x8, k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epi64(k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epi64(src: I64x8, k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epi64(k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epi64(k: u8, a: I64x8, b: I64x8): I64x8 {
        let r = I64x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epi64_mask(a: I64x8, b: I64x8): u8 {
        let mask: u8 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u8, 1) << @as(u3, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epi64_mask(a: I64x8, b: I64x8): u8 {
        let mask: u8 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u8, 1) << @as(u3, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epi64_mask(a: I64x8, b: I64x8): u8 {
        let mask: u8 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u8, 1) << @as(u3, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_mask_add_epu64(src: U64x8, k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_add_epu64(k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] +% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_sub_epu64(src: U64x8, k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_sub_epu64(k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] -% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_mullo_epu64(src: U64x8, k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_mullo_epu64(k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] *% b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_and_epu64(src: U64x8, k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_and_epu64(k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] & b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_or_epu64(src: U64x8, k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_or_epu64(k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] | b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_xor_epu64(src: U64x8, k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8 { v: src.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_maskz_xor_epu64(k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8.zero();
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = a.v[i] ^ b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_mask_blend_epu64(k: u8, a: U64x8, b: U64x8): U64x8 {
        let r = U64x8 { v: a.v };
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (((k >> @as(u3, @truncate(i))) & 1) != 0) {
                r.v[i] = b.v[i];
            }
        }
        return r;
    }
    pub fn _mm512_cmpeq_epu64_mask(a: U64x8, b: U64x8): u8 {
        let mask: u8 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (a.v[i] == b.v[i]) {
                mask |= (@as(u8, 1) << @as(u3, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmplt_epu64_mask(a: U64x8, b: U64x8): u8 {
        let mask: u8 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (a.v[i] < b.v[i]) {
                mask |= (@as(u8, 1) << @as(u3, @truncate(i)));
            }
        }
        return mask;
    }
    pub fn _mm512_cmpgt_epu64_mask(a: U64x8, b: U64x8): u8 {
        let mask: u8 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (a.v[i] > b.v[i]) {
                mask |= (@as(u8, 1) << @as(u3, @truncate(i)));
            }
        }
        return mask;
    }
}
