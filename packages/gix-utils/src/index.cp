// Source: crates.io/gix-utils@0.5.3 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1377 -> CP LOC: 1210 (87.9%)
// Utilities shared by gitoxide crates: backoff, btoi, buffers, cache, decode, interrupt, io pipe, iter, progress, rng, str.

export { FastRng, highEntropySeed, usizeRange, usizeInclusive, nextU64 } from "./rng.cp";
export { DurationMs, Quadratic, UntilNoRemaining } from "./backoff.cp";
export { Buffers, SrcAndDest, WithForeignSource } from "./buffers.cp";
export {
    ParseIntegerErrorKind,
    ParseIntegerError,
    ParseResult,
    toUnsigned,
    toUnsignedWithRadix,
    toSigned,
    toSignedWithRadix,
    toU8,
    toU64,
    toUsize,
    toI32,
    toI64,
} from "./btoi.cp";
export { BStrView, asBStr, asBStrOpt } from "./bstr.cp";
export { CacheDebug, CacheDebugNoop } from "./cache.cp";
export { Leb64ErrorKind, Leb64Result, leb64FromSlice } from "./decode.cp";
export {
    AtomicFlag,
    InterruptSliceIter,
    InterruptIoResult,
    InterruptReader,
    InterruptWriter,
} from "./interrupt.cp";
export {
    PipeChannel,
    PipeWriter,
    PipeReader,
    PipeEnds,
    unidirectionalPipe,
} from "./io.cp";
export { Chunks } from "./iter.cp";
export {
    ByteSize,
    ProgressUnit,
    bytesUnit,
    countUnit,
    countUnitWithDecimals,
    stepsUnit,
    ProgressCounter,
    ProgressReader,
    ProgressWriter,
} from "./progress.cp";
export { CowStr, precompose, decompose, precomposePath } from "./str.cp";

/// Return whether `byte` is whitespace according to Git's locale-independent `sane_ctype` table.
/// Includes space, horizontal tab, newline, and carriage return; excludes vertical tab and form feed.
pub fn gitIsSpace(byte: u8): bool {
    return byte == ' ' or byte == '\t' or byte == '\n' or byte == '\r';
}
