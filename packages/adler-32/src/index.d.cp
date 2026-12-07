// Type definitions for CP

import { Adler32 } from "adler2";
export fn toSignedI32(u: u32): i32;
export fn initWithSeed(seed: i32?): Adler32;
export fn bstr(data: &[]u8, seed: i32?): i32;
export fn buf(data: &[]u8, seed: i32?): i32;
export fn str(data: &[]u8, seed: i32?): i32;
export fn strUtf16(units: &[]u16, seed: i32?): i32;
export fn bufUnsigned(data: &[]u8, seed: u32?): u32;
