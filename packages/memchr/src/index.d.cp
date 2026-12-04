// Type definitions for CP

import { Memchr, memchr } from "./memchr_iter.cp";
import { find, rfind } from "./memmem.cp";
export fn memchrCount(needle: u8, haystack: &[]u8): usize;
export fn countByte(needle: u8, haystack: &[]u8): usize;
export fn memchrFindAll(needle: u8, haystack: &[]u8, out_offsets: []usize): usize;
export fn memmemFind(haystack: &[]u8, needle: &[]u8): i64;
export fn memmemRfind(haystack: &[]u8, needle: &[]u8): i64;
export fn memchrI64(needle: u8, haystack: &[]u8): i64;
