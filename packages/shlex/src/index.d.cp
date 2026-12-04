// Type definitions for CP

import { writeStr } from "cap:fmt";
export fn shlexBuildCharLut(): [256]u8;
export fn unquotedOk(c: u8): bool;
export fn shlexBuildUnquotedLut(): [128]u8;
export fn unquotedOkFast(c: u8): bool;
export fn singleQuotedOk(c: u8): bool;
export fn doubleQuotedOk(c: u8): bool;
export fn shlexFindByteSimd(s: string, target: u8, start: usize): usize;
export fn shlexFindTwoBytesSimd(s: string, a: u8, b: u8, start: usize): usize;
export fn shlexContainsNul(bytes: &[]u8): bool;
export enum ShlexError {
    None,
    UnclosedSingleQuote,
    UnclosedDoubleQuote,
    TrailingBackslash,
    TooManyTokens,
    BufferOverflow
}

export enum QuoteError {
    None,
    Nul,
    BufferOverflow
}

export enum QuotingStrategy {
    Unquoted,
    SingleQuoted,
    DoubleQuoted
}

export class QuotingStrategyResult {
    len: usize,
    strategy: QuotingStrategy,
}

export class QuoteOutcome {
    len: usize,
    ok: bool,
    err: QuoteError,
    borrowed: bool,
    fn okBorrowed(n: usize): QuoteOutcome;
    fn okOwned(n: usize): QuoteOutcome;
    fn errNul(): QuoteOutcome;
    fn errOverflow(): QuoteOutcome;
    fn isOk(): bool;
    fn isErr(): bool;
}

export trait Display {
    fn fmt(out: []u8): string;
}

export trait From {
    fn from(val: T): Self;
}

export trait WordIterator {
    fn remainingBytes(): usize;
    fn isExhausted(): bool;
}

export class SplitResult {
    pool: [MAX_POOL_BYTES]u8,
    starts: [MAX_TOKENS]usize,
    lens: [MAX_TOKENS]usize,
    count: usize,
    ok: bool,
    err: ShlexError,
    fn empty(): SplitResult;
    fn tokenAt(idx: usize): string;
}

export fn needsQuote(arg: string): bool;
export fn hasShellMetachars(s: string): bool;
export fn appendByte(out: []u8, pos: usize, c: u8): usize;
export fn appendSlice(out: []u8, pos: usize, src: string): usize;
export fn appendBytesChecked(out: []u8, pos: usize, src: &[]u8): usize?;
export fn quotingStrategy(in_bytes: &[]u8): QuotingStrategyResult;
export fn appendQuotedChunk(out: []u8, pos: usize, cur_chunk: &[]u8, strategy: QuotingStrategy): usize?;
export class BytesQuoter {
    allow_nul: bool,
    fn init(): BytesQuoter;
    fn allowNul(allow: bool): BytesQuoter;
    fn quoteBytes(in_bytes: &[]u8, out: []u8): QuoteOutcome;
    fn joinBytes(words: []&[]u8, out: []u8): QuoteOutcome;
}

export class Quoter {
    inner: BytesQuoter,
    fn init(): Quoter;
    fn allowNul(allow: bool): Quoter;
    fn quote(in_str: string, out: []u8): QuoteOutcome;
    fn join(words: []string, out: []u8): QuoteOutcome;
}

export fn tryQuote(in_str: string, out: []u8): QuoteOutcome;
export fn tryJoin(words: []string, out: []u8): QuoteOutcome;
export fn bytesTryQuote(in_bytes: &[]u8, out: []u8): QuoteOutcome;
export fn bytesTryJoin(words: []&[]u8, out: []u8): QuoteOutcome;
export class BytesShlex {
    input: &[]u8,
    pos: usize,
    line_no: usize,
    had_error: bool,
    last_err: ShlexError,
    fn init(in_bytes: &[]u8): BytesShlex;
    fn nextChar(_: auto): u8?;
    fn parseSingle(_: auto, out: []u8, w_start: usize): usize?;
    fn parseDouble(_: auto, out: []u8, w_start: usize): usize?;
    fn parseWord(_: auto, first_ch: u8, out: []u8): usize?;
    fn nextWord(_: auto, out: []u8): usize?;
    fn lineNo(): usize;
    fn hasError(): bool;
}

export class Shlex {
    inner: BytesShlex,
    fn init(in_str: string): Shlex;
    fn fromBytes(bytes: BytesShlex): Shlex;
    fn asBytes(): BytesShlex;
    fn nextWord(_: auto, out: []u8): string?;
    fn lineNo(): usize;
    fn hadError(): bool;
}

export fn bytesSplit(in_bytes: &[]u8): SplitResult;
export fn split(in_str: string): SplitResult;
export fn quoteArg(arg: string, out: []u8): string;
export fn joinArgs(args: []string, out: []u8): string;
export fn splitShell(cmd: string): SplitResult;
