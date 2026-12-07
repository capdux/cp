// Type definitions for CP

import { indexOfBytes, findByteInBytes, bytesEq } from "cap:bin";
export fn normalizeForwardOffset(len: usize, offset: isize): usize;
export fn normalizeBackwardOffset(len: usize, needle_len: usize, offset: isize?): isize;
export fn initBufferByte(value: u8): [1]u8;
export fn initBuffer(value: &[]u8): &[]u8;
export fn indexOf(haystack: &[]u8, value: &[]u8, offset: isize): isize;
export fn indexOfByte(haystack: &[]u8, value: u8, offset: isize): isize;
export fn lastIndexOf(haystack: &[]u8, value: &[]u8, offset: isize?): isize;
export fn lastIndexOfByte(haystack: &[]u8, value: u8, offset: isize?): isize;
export fn includes(haystack: &[]u8, value: &[]u8, offset: isize): bool;
