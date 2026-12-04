// Type definitions for CP

export fn hasStdSupport(): bool;
export fn hasStdSupport(): bool;
export fn hasAllocSupport(): bool;
export fn hasAllocSupport(): bool;
export fn peBuildHexLut(): [256]u8;
export fn peFindByte(s: string, target: u8, start: usize): usize;
export fn peFindPctOrPlus(s: string, start: usize): usize;
export fn peAllowsAllAlnum(set: AsciiSet): bool;
export fn peSkipSafeAlnumSimd(input: &[]u8, start: usize): usize;
export fn peBitMask(byte: u8): u32;
export fn peHexUpper(nib: u8): u8;
export fn peHexVal(ch: u8): u8;
export class SizeHint {
    lower: usize,
    upper: usize?,
}

export trait SetAdd {
    fn addSet(other: Self): Self;
}

export trait SetNot {
    fn negate(): Self;
}

export trait StrIterator {
    fn next(_: auto): string?;
    fn sizeHint(): SizeHint;
}

export trait ByteIterator {
    fn next(_: auto): u8?;
    fn sizeHint(): SizeHint;
}

export trait DisplayFmt {
    fn fmtInto(out: []u8): usize;
}

export class AsciiSet {
    bits: [4]u32,
    fn empty(): AsciiSet;
    fn contains(byte: u8): bool;
    fn add(_: auto, byte: u8);
    fn remove(_: auto, byte: u8);
    fn withAdded(byte: u8): AsciiSet;
    fn withRemoved(byte: u8): AsciiSet;
    fn unionWith(other: AsciiSet): AsciiSet;
    fn complement(): AsciiSet;
    fn shouldPercentEncode(byte: u8): bool;
}

export fn peBuildControlsSet(): AsciiSet;
export fn peBuildFragmentSet(): AsciiSet;
export fn peBuildQuerySet(): AsciiSet;
export fn peBuildPathSet(): AsciiSet;
export fn peBuildUserinfoSet(): AsciiSet;
export fn peBuildComponentSet(): AsciiSet;
export fn peBuildNonAlphanumericSet(): AsciiSet;
export fn staticAssert(cond: bool): bool;
export fn verifyControlsStaticAssert(): bool;
export fn controlsSet(): AsciiSet;
export fn fragmentSet(): AsciiSet;
export fn querySet(): AsciiSet;
export fn pathSet(): AsciiSet;
export fn userinfoSet(): AsciiSet;
export fn componentSet(): AsciiSet;
export fn nonAlphanumericSet(): AsciiSet;
export fn percentEncodeByte(byte: u8): string;
export class PercentEncode {
    bytes: &[]u8,
    pos: usize,
    ascii_set: AsciiSet,
}

export fn percentEncodeIter(input: &[]u8, ascii_set: AsciiSet): PercentEncode;
export fn utf8PercentEncode(input: string, ascii_set: AsciiSet): PercentEncode;
export class PercentDecode {
    bytes: &[]u8,
    pos: usize,
}

export fn percentDecodeIter(input: &[]u8): PercentDecode;
export fn percentDecodeStr(input: string): PercentDecode;
export class CowStr {
    borrowed: bool,
    data: string,
}

export class CowBytes {
    borrowed: bool,
    data: &[]u8,
}

export class Utf8DecodeError {
    valid_up_to: usize,
    error_len: u8,
}

export class Utf8DecodeResult {
    ok: bool,
    value: CowStr,
    err: Utf8DecodeError,
}

export fn peValidateUtf8(data: &[]u8): Utf8DecodeError?;
export fn percentEncodeToCow(iter: PercentEncode, out: []u8): CowStr;
export fn percentDecodeIfAny(iter: PercentDecode, out: []u8): usize?;
export fn percentDecodeToCow(iter: PercentDecode, out: []u8): CowBytes;
export fn decodeUtf8(iter: PercentDecode, out: []u8): Utf8DecodeResult;
export fn decodeUtf8Lossy(iter: PercentDecode, tmp: []u8, out: []u8): CowStr;
export fn percentEncodeLen(input: &[]u8, set: AsciiSet): usize;
export fn percentEncode(input: &[]u8, set: AsciiSet, out: []u8): usize;
export fn percentDecode(input: string, out: []u8): usize;
export fn percentDecodeStrict(input: string, out: []u8): i64;
export fn percentDecodePlus(input: string, out: []u8): usize;
