// Type definitions for CP

import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";
export error Utf8ByteLengthError { ExpectedString, InvalidUtf8 }

export fn isHighSurrogate(codeUnit: u16): bool;
export fn isLowSurrogate(codeUnit: u16): bool;
export fn utf8ByteLength(input: &[]u8): usize;
export fn utf8ByteLengthOpt(input: (&[]u8)?): !usize;
export fn validatedByteLength(input: &[]u8): !usize;
export fn codepointByteLength(cp: u32): usize;
export fn codepointsByteLength(cps: &[]u32): usize;
export fn utf16ByteLength(units: &[]u16): usize;
