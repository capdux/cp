// Source: npm/stream-json@3.9.0 (https://github.com/uhop/stream-json, BSD-3-Clause) | Upstream LOC: 4682 -> CP LOC: 3754 (80.2%)
import {
    DEFAULT_MAX_DEPTH,
    DEFAULT_MAX_PACKED_LENGTH,
    TokenName,
    Token,
    ValueKind,
    ObjectField,
    StreamValue,
    PathPartKind,
    PathPart,
    PathStack,
    writeJsonEscaped,
} from "./tokens.cp";
import { ParserOptions, Parser } from "./parser.cp";
import { JsoncOptions, JsoncPreprocessResult, JsoncParser, JsonlParser, stripJsoncCommentsAndTrailingCommas } from "./jsonc_parser.cp";
import { AssemblerOptions, Assembler, DisassemblerOptions, Disassembler } from "./assembler.cp";
import { StringerOptions, Stringer, Batcher } from "./stringer.cp";
import { PathMatcher, FilterMode, FilterOptions, TokenFilter } from "./filters.cp";
import {
    StreamArrayItem,
    StreamObjectItem,
    StreamValueItem,
    StreamArray,
    StreamObject,
    StreamValues,
    TokenStats,
    countTokenStats,
} from "./streamers.cp";
import { VerifierOptions, VerifyReport, Verifier } from "./verifier.cp";
import { FlexAssemblerOptions, FlexAssembler, TokenEventCounts, TokenEmitter } from "./flex_assembler.cp";
import { JsoncVerifierOptions, JsoncVerifyReport, JsoncVerifier, JsoncStringer } from "./jsonc_verifier.cp";
import { JsonlOptions, JsonlRecord, JsonlParseResult, JsonlWriter, parseJsonl, stringifyJsonl, parseTokensChunked } from "./jsonl.cp";
import {
    StageKind,
    ChainStage,
    StreamChain,
    DrainSummary,
    TokenDiff,
    drainTokens,
    compareTokenStreams,
    withParserPickArray,
    withParserPickObject,
    withParserIgnoreAndStringify,
    reformatJson,
    minifyJson,
    extractAllKeys,
    extractAllStrings,
    extractAllNumbers,
    filterPackedTokensOnly,
    wrapValuesAsJsonArray,
    countTopLevelValues,
} from "./pipe.cp";
const std = @import("std");

pub const SjTokenName = TokenName;
pub const SjToken = Token;
pub const SjValueKind = ValueKind;
pub const SjObjectField = ObjectField;
pub const SjStreamValue = StreamValue;
pub const SjParserOptions = ParserOptions;
pub const SjParser = Parser;
pub const SjJsoncOptions = JsoncOptions;
pub const SjJsoncParser = JsoncParser;
pub const SjJsonlParser = JsonlParser;
pub const SjAssemblerOptions = AssemblerOptions;
pub const SjAssembler = Assembler;
pub const SjDisassemblerOptions = DisassemblerOptions;
pub const SjDisassembler = Disassembler;
pub const SjStringerOptions = StringerOptions;
pub const SjStringer = Stringer;
pub const SjBatcher = Batcher;
pub const SjPathMatcher = PathMatcher;
pub const SjFilterMode = FilterMode;
pub const SjFilterOptions = FilterOptions;
pub const SjTokenFilter = TokenFilter;
pub const SjStreamArray = StreamArray;
pub const SjStreamObject = StreamObject;
pub const SjStreamValues = StreamValues;
pub const SjVerifierOptions = VerifierOptions;
pub const SjVerifyReport = VerifyReport;
pub const SjVerifier = Verifier;
pub const SjFlexAssemblerOptions = FlexAssemblerOptions;
pub const SjFlexAssembler = FlexAssembler;
pub const SjTokenEmitter = TokenEmitter;
pub const SjJsoncVerifierOptions = JsoncVerifierOptions;
pub const SjJsoncVerifyReport = JsoncVerifyReport;
pub const SjJsoncVerifier = JsoncVerifier;
pub const SjJsoncStringer = JsoncStringer;
pub const SjJsonlOptions = JsonlOptions;
pub const SjJsonlWriter = JsonlWriter;
pub const SjStreamChain = StreamChain;
pub const SjChainStage = ChainStage;

pub fn parseTokens(alloc: std.mem.Allocator, json_src: []const u8, opts: ParserOptions): ![]Token {
    let p = Parser.init(opts);
    defer p.deinit(alloc);
    let toks: std.ArrayList(Token) = .empty;
    try p.write(alloc, json_src, &toks);
    try p.end(alloc, &toks);
    return toks.toOwnedSlice(alloc);
}

pub fn parseJsoncTokens(alloc: std.mem.Allocator, jsonc_src: []const u8, opts: JsoncOptions): ![]Token {
    let p = JsoncParser.init(opts);
    defer p.deinit(alloc);
    try p.write(alloc, jsonc_src);
    let toks: std.ArrayList(Token) = .empty;
    try p.end(alloc, &toks);
    return toks.toOwnedSlice(alloc);
}

pub fn assembleJson(alloc: std.mem.Allocator, json_src: []const u8, opts: AssemblerOptions): !StreamValue {
    const toks = try parseTokens(alloc, json_src, ParserOptions{});
    defer { unsafe { alloc.free(toks); } }
    let a = Assembler.init(opts);
    defer a.deinit(alloc);
    for (t of toks) {
        const res = try a.consume(alloc, t);
        if (res != null) return res.?;
    }
    return error.EmptyJsonInput;
}

pub fn disassembleValue(alloc: std.mem.Allocator, val: StreamValue, opts: DisassemblerOptions): ![]Token {
    let d = Disassembler.init(opts);
    let toks: std.ArrayList(Token) = .empty;
    try d.disassemble(alloc, val, &toks);
    return toks.toOwnedSlice(alloc);
}

pub fn stringifyTokens(alloc: std.mem.Allocator, tokens: []const Token, opts: StringerOptions): ![]u8 {
    let s = Stringer.init(opts);
    defer s.deinit(alloc);
    for (t of tokens) try s.consume(alloc, t);
    return s.finish(alloc);
}

pub fn verifyJson(alloc: std.mem.Allocator, json_src: []const u8, opts: VerifierOptions): !VerifyReport {
    let v = Verifier.init(opts);
    defer v.deinit(alloc);
    const err_rep = try v.write(alloc, json_src);
    if (err_rep != null) return err_rep.?;
    return v.end();
}

pub fn verifyJsonc(alloc: std.mem.Allocator, jsonc_src: []const u8, opts: JsoncVerifierOptions): !JsoncVerifyReport {
    let v = JsoncVerifier.init(opts);
    defer v.deinit(alloc);
    const err_rep = try v.write(alloc, jsonc_src);
    if (err_rep != null) return err_rep.?;
    return v.end();
}

pub fn pickJson(alloc: std.mem.Allocator, json_src: []const u8, path_pattern: []const u8): ![]u8 {
    const toks = try parseTokens(alloc, json_src, ParserOptions{});
    defer { unsafe { alloc.free(toks); } }
    const m = try PathMatcher.compile(alloc, path_pattern, '.');
    let f = TokenFilter.init(m, FilterOptions{ .mode = FilterMode.pick });
    defer f.deinit(alloc);
    const out_toks = try f.processTokens(alloc, toks);
    defer { unsafe { alloc.free(out_toks); } }
    return stringifyTokens(alloc, out_toks, StringerOptions{});
}

pub fn ignoreJson(alloc: std.mem.Allocator, json_src: []const u8, path_pattern: []const u8): ![]u8 {
    const toks = try parseTokens(alloc, json_src, ParserOptions{});
    defer { unsafe { alloc.free(toks); } }
    const m = try PathMatcher.compile(alloc, path_pattern, '.');
    let f = TokenFilter.init(m, FilterOptions{ .mode = FilterMode.ignore });
    defer f.deinit(alloc);
    const out_toks = try f.processTokens(alloc, toks);
    defer { unsafe { alloc.free(out_toks); } }
    return stringifyTokens(alloc, out_toks, StringerOptions{});
}

pub fn replaceJson(alloc: std.mem.Allocator, json_src: []const u8, path_pattern: []const u8, replacement: []const Token): ![]u8 {
    const toks = try parseTokens(alloc, json_src, ParserOptions{});
    defer { unsafe { alloc.free(toks); } }
    const m = try PathMatcher.compile(alloc, path_pattern, '.');
    let f = TokenFilter.init(m, FilterOptions{ .mode = FilterMode.replace, .replacement = replacement });
    defer f.deinit(alloc);
    const out_toks = try f.processTokens(alloc, toks);
    defer { unsafe { alloc.free(out_toks); } }
    return stringifyTokens(alloc, out_toks, StringerOptions{});
}

pub fn streamArrayJson(alloc: std.mem.Allocator, json_src: []const u8): ![]StreamArrayItem {
    const toks = try parseTokens(alloc, json_src, ParserOptions{});
    defer { unsafe { alloc.free(toks); } }
    let sa = StreamArray.init(AssemblerOptions{});
    defer sa.deinit(alloc);
    return sa.processTokens(alloc, toks);
}

pub fn streamObjectJson(alloc: std.mem.Allocator, json_src: []const u8): ![]StreamObjectItem {
    const toks = try parseTokens(alloc, json_src, ParserOptions{});
    defer { unsafe { alloc.free(toks); } }
    let so = StreamObject.init(AssemblerOptions{});
    defer so.deinit(alloc);
    return so.processTokens(alloc, toks);
}

pub fn streamValuesJson(alloc: std.mem.Allocator, json_src: []const u8): ![]StreamValueItem {
    const toks = try parseTokens(alloc, json_src, ParserOptions{ .json_streaming = true });
    defer { unsafe { alloc.free(toks); } }
    let sv = StreamValues.init(AssemblerOptions{});
    defer sv.deinit(alloc);
    return sv.processTokens(alloc, toks);
}
