// Type definitions for CP

export class UnicodeVersion {
    major: u8,
    minor: u8,
    patch: u8,
}

export class MirrorPair {
    first: u21,
    second: u21,
}

export fn binarySearchFirst(c: u21): usize?;
export fn binarySearchSecond(c: u21): usize?;
export fn binarySearchOther(c: u21): bool;
export fn getMirrored(c: u21): u21?;
export fn isMirroring(c: u21): bool;
export fn get_mirrored(c: u21): u21?;
export fn is_mirroring(c: u21): bool;
