// Type definitions for CP

import { DEFAULT_MAX_DEPTH, DEFAULT_MAX_PACKED_LENGTH, TokenName, Token, ValueKind, ObjectField, StreamValue, PathPartKind, PathPart, PathStack, writeJsonEscaped } from "./tokens.cp";
import { ParserOptions, Parser } from "./parser.cp";
import { JsoncOptions, JsoncPreprocessResult, JsoncParser, JsonlParser, stripJsoncCommentsAndTrailingCommas } from "./jsonc_parser.cp";
import { AssemblerOptions, Assembler, DisassemblerOptions, Disassembler } from "./assembler.cp";
import { StringerOptions, Stringer, Batcher } from "./stringer.cp";
import { PathMatcher, FilterMode, FilterOptions, TokenFilter } from "./filters.cp";
import { StreamArrayItem, StreamObjectItem, StreamValueItem, StreamArray, StreamObject, StreamValues, TokenStats, countTokenStats } from "./streamers.cp";
import { VerifierOptions, VerifyReport, Verifier } from "./verifier.cp";
import { FlexAssemblerOptions, FlexAssembler, TokenEventCounts, TokenEmitter } from "./flex_assembler.cp";
import { JsoncVerifierOptions, JsoncVerifyReport, JsoncVerifier, JsoncStringer } from "./jsonc_verifier.cp";
import { JsonlOptions, JsonlRecord, JsonlParseResult, JsonlWriter, parseJsonl, stringifyJsonl, parseTokensChunked } from "./jsonl.cp";
import { StageKind, ChainStage, StreamChain, DrainSummary, TokenDiff, drainTokens, compareTokenStreams, withParserPickArray, withParserPickObject, withParserIgnoreAndStringify, reformatJson, minifyJson, extractAllKeys, extractAllStrings, extractAllNumbers, filterPackedTokensOnly, wrapValuesAsJsonArray, countTopLevelValues } from "./pipe.cp";
export fn parseTokens(alloc: std.mem.Allocator, json_src: &[]u8, opts: ParserOptions): ![]Token;
export fn parseJsoncTokens(alloc: std.mem.Allocator, jsonc_src: &[]u8, opts: JsoncOptions): ![]Token;
export fn assembleJson(alloc: std.mem.Allocator, json_src: &[]u8, opts: AssemblerOptions): !StreamValue;
export fn disassembleValue(alloc: std.mem.Allocator, val: StreamValue, opts: DisassemblerOptions): ![]Token;
export fn stringifyTokens(alloc: std.mem.Allocator, tokens: &[]Token, opts: StringerOptions): ![]u8;
export fn verifyJson(alloc: std.mem.Allocator, json_src: &[]u8, opts: VerifierOptions): !VerifyReport;
export fn verifyJsonc(alloc: std.mem.Allocator, jsonc_src: &[]u8, opts: JsoncVerifierOptions): !JsoncVerifyReport;
export fn pickJson(alloc: std.mem.Allocator, json_src: &[]u8, path_pattern: &[]u8): ![]u8;
export fn ignoreJson(alloc: std.mem.Allocator, json_src: &[]u8, path_pattern: &[]u8): ![]u8;
export fn replaceJson(alloc: std.mem.Allocator, json_src: &[]u8, path_pattern: &[]u8, replacement: &[]Token): ![]u8;
export fn streamArrayJson(alloc: std.mem.Allocator, json_src: &[]u8): ![]StreamArrayItem;
export fn streamObjectJson(alloc: std.mem.Allocator, json_src: &[]u8): ![]StreamObjectItem;
export fn streamValuesJson(alloc: std.mem.Allocator, json_src: &[]u8): ![]StreamValueItem;
