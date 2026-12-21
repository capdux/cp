import { strEq } from "cap:ascii";
import { TokenName, Token, StreamValue, DEFAULT_MAX_DEPTH } from "./tokens.cp";
import { Parser, ParserOptions } from "./parser.cp";
import { JsoncParser, JsoncOptions } from "./jsonc_parser.cp";
import { Assembler, AssemblerOptions, Disassembler, DisassemblerOptions } from "./assembler.cp";
import { Stringer, StringerOptions } from "./stringer.cp";
import { PathMatcher, FilterMode, FilterOptions, TokenFilter } from "./filters.cp";
import { StreamArray, StreamObject, StreamValues, StreamArrayItem, StreamObjectItem, StreamValueItem } from "./streamers.cp";
const std = @import("std");

pub enum StageKind {
    pick_stage,
    filter_stage,
    ignore_stage,
    replace_stage,
}

pub struct ChainStage {
    pub kind: StageKind,
    pub path_pattern: []const u8,
    pub separator: u8 = '.',
    pub once: bool = false,
    pub replacement: []const Token = &.{},
    pub allow_empty_replacement: bool = false,

    pub static fn pick(pattern: []const u8): ChainStage {
        return ChainStage{ .kind = StageKind.pick_stage, .path_pattern = pattern };
    }

    pub static fn filter(pattern: []const u8): ChainStage {
        return ChainStage{ .kind = StageKind.filter_stage, .path_pattern = pattern };
    }

    pub static fn ignore(pattern: []const u8): ChainStage {
        return ChainStage{ .kind = StageKind.ignore_stage, .path_pattern = pattern };
    }

    pub static fn replace(pattern: []const u8, repl: []const Token): ChainStage {
        return ChainStage{
            .kind = StageKind.replace_stage,
            .path_pattern = pattern,
            .replacement = repl,
        };
    }

    pub fn toFilterMode(): FilterMode {
        return switch (_.kind) {
            .pick_stage => FilterMode.pick,
            .filter_stage => FilterMode.filter,
            .ignore_stage => FilterMode.ignore,
            .replace_stage => FilterMode.replace,
        };
    }
}

pub struct StreamChain {
    pub stages: std.ArrayList(ChainStage),
    pub parser_opts: ParserOptions = ParserOptions{},
    pub stringer_opts: StringerOptions = StringerOptions{},
    pub use_jsonc: bool = false,
    pub jsonc_opts: JsoncOptions = JsoncOptions{},

    pub static fn init(): StreamChain {
        return StreamChain{
            .stages = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.stages.deinit(alloc);
    }

    pub fn addStage(*_, alloc: std.mem.Allocator, stage: ChainStage): !void {
        try _.stages.append(alloc, stage);
    }

    pub fn addPick(*_, alloc: std.mem.Allocator, pattern: []const u8): !void {
        try _.stages.append(alloc, ChainStage.pick(pattern));
    }

    pub fn addFilter(*_, alloc: std.mem.Allocator, pattern: []const u8): !void {
        try _.stages.append(alloc, ChainStage.filter(pattern));
    }

    pub fn addIgnore(*_, alloc: std.mem.Allocator, pattern: []const u8): !void {
        try _.stages.append(alloc, ChainStage.ignore(pattern));
    }

    pub fn addReplace(*_, alloc: std.mem.Allocator, pattern: []const u8, repl: []const Token): !void {
        try _.stages.append(alloc, ChainStage.replace(pattern, repl));
    }

    pub fn runToTokens(alloc: std.mem.Allocator, input: []const u8): ![]Token {
        let cur_toks: []Token = try unsafe { alloc.alloc(Token, 0) };
        if (_.use_jsonc) {
            let jp = JsoncParser.init(_.jsonc_opts);
            defer jp.deinit(alloc);
            try jp.write(alloc, input);
            let tlist: std.ArrayList(Token) = .empty;
            try jp.end(alloc, &tlist);
            cur_toks = try tlist.toOwnedSlice(alloc);
        } else {
            let p = Parser.init(_.parser_opts);
            defer p.deinit(alloc);
            let tlist: std.ArrayList(Token) = .empty;
            try p.write(alloc, input, &tlist);
            try p.end(alloc, &tlist);
            cur_toks = try tlist.toOwnedSlice(alloc);
        }

        for (st of _.stages.items) {
            const matcher = try PathMatcher.compile(alloc, st.path_pattern, st.separator);
            let tf = TokenFilter.init(matcher, FilterOptions{
                .mode = st.toFilterMode(),
                .once = st.once,
                .replacement = st.replacement,
                .allow_empty_replacement = st.allow_empty_replacement,
            });
            defer tf.deinit(alloc);
            const next_toks = try tf.processTokens(alloc, cur_toks);
            unsafe { alloc.free(cur_toks); }
            cur_toks = next_toks;
        }
        return cur_toks;
    }

    pub fn runToJson(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
        const toks = try _.runToTokens(alloc, input);
        defer { unsafe { alloc.free(toks); } }
        let s = Stringer.init(_.stringer_opts);
        defer s.deinit(alloc);
        for (t of toks) try s.consume(alloc, t);
        return s.finish(alloc);
    }

    pub fn runToValues(alloc: std.mem.Allocator, input: []const u8): ![]StreamValue {
        const toks = try _.runToTokens(alloc, input);
        defer { unsafe { alloc.free(toks); } }
        let a = Assembler.init(AssemblerOptions{});
        defer a.deinit(alloc);
        let out: std.ArrayList(StreamValue) = .empty;
        for (t of toks) {
            const v = try a.consume(alloc, t);
            if (v != null) try out.append(alloc, v.?);
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn runToArrayItems(alloc: std.mem.Allocator, input: []const u8): ![]StreamArrayItem {
        const toks = try _.runToTokens(alloc, input);
        defer { unsafe { alloc.free(toks); } }
        let sa = StreamArray.init(AssemblerOptions{});
        defer sa.deinit(alloc);
        return sa.processTokens(alloc, toks);
    }

    pub fn runToObjectItems(alloc: std.mem.Allocator, input: []const u8): ![]StreamObjectItem {
        const toks = try _.runToTokens(alloc, input);
        defer { unsafe { alloc.free(toks); } }
        let so = StreamObject.init(AssemblerOptions{});
        defer so.deinit(alloc);
        return so.processTokens(alloc, toks);
    }
}

pub struct DrainSummary {
    pub token_count: usize = 0,
    pub value_count: usize = 0,
    pub max_depth: usize = 0,
    pub byte_estimate: usize = 0,
}

pub fn drainTokens(tokens: []const Token): DrainSummary {
    let summary = DrainSummary{};
    let depth: usize = 0;
    for (t of tokens) {
        summary.token_count += 1;
        summary.byte_estimate += t.value.len + 2;
        if (t.name == TokenName.startObject or t.name == TokenName.startArray) {
            depth += 1;
            if (depth > summary.max_depth) summary.max_depth = depth;
        } else if (t.name == TokenName.endObject or t.name == TokenName.endArray) {
            if (depth > 0) depth -= 1;
            if (depth == 0) summary.value_count += 1;
        } else if (depth == 0 and (t.name == TokenName.stringValue or t.name == TokenName.numberValue or t.name == TokenName.trueValue or t.name == TokenName.falseValue or t.name == TokenName.nullValue)) {
            summary.value_count += 1;
        }
    }
    return summary;
}

pub struct TokenDiff {
    pub equal: bool,
    pub first_diff_index: usize = 0,
    pub left_len: usize = 0,
    pub right_len: usize = 0,
}

pub fn compareTokenStreams(a: []const Token, b: []const Token): TokenDiff {
    const min_len = @min(a.len, b.len);
    for (i of 0..min_len) {
        const ui: usize = @intCast(i);
        if (!a[ui].equal(b[ui])) {
            return TokenDiff{
                .equal = false,
                .first_diff_index = ui,
                .left_len = a.len,
                .right_len = b.len,
            };
        }
    }
    if (a.len != b.len) {
        return TokenDiff{
            .equal = false,
            .first_diff_index = min_len,
            .left_len = a.len,
            .right_len = b.len,
        };
    }
    return TokenDiff{
        .equal = true,
        .first_diff_index = 0,
        .left_len = a.len,
        .right_len = b.len,
    };
}

pub fn withParserPickArray(alloc: std.mem.Allocator, json_src: []const u8, path_pattern: []const u8): ![]StreamArrayItem {
    let chain = StreamChain.init();
    defer chain.deinit(alloc);
    try chain.addPick(alloc, path_pattern);
    return chain.runToArrayItems(alloc, json_src);
}

pub fn withParserPickObject(alloc: std.mem.Allocator, json_src: []const u8, path_pattern: []const u8): ![]StreamObjectItem {
    let chain = StreamChain.init();
    defer chain.deinit(alloc);
    try chain.addPick(alloc, path_pattern);
    return chain.runToObjectItems(alloc, json_src);
}

pub fn withParserIgnoreAndStringify(alloc: std.mem.Allocator, json_src: []const u8, path_pattern: []const u8, indent: usize): ![]u8 {
    let chain = StreamChain.init();
    defer chain.deinit(alloc);
    chain.stringer_opts.indent = indent;
    try chain.addIgnore(alloc, path_pattern);
    return chain.runToJson(alloc, json_src);
}

pub fn reformatJson(alloc: std.mem.Allocator, json_src: []const u8, indent: usize): ![]u8 {
    let chain = StreamChain.init();
    defer chain.deinit(alloc);
    chain.stringer_opts.indent = indent;
    return chain.runToJson(alloc, json_src);
}

pub fn minifyJson(alloc: std.mem.Allocator, json_src: []const u8): ![]u8 {
    return reformatJson(alloc, json_src, 0);
}

pub fn extractAllKeys(alloc: std.mem.Allocator, tokens: []const Token): ![][]const u8 {
    let keys: std.ArrayList([]const u8) = .empty;
    for (t of tokens) {
        if (t.name == TokenName.keyValue) {
            try keys.append(alloc, t.value);
        }
    }
    return keys.toOwnedSlice(alloc);
}

pub fn extractAllStrings(alloc: std.mem.Allocator, tokens: []const Token): ![][]const u8 {
    let strs: std.ArrayList([]const u8) = .empty;
    for (t of tokens) {
        if (t.name == TokenName.stringValue) {
            try strs.append(alloc, t.value);
        }
    }
    return strs.toOwnedSlice(alloc);
}

pub fn extractAllNumbers(alloc: std.mem.Allocator, tokens: []const Token): ![]f64 {
    let nums: std.ArrayList(f64) = .empty;
    for (t of tokens) {
        if (t.name == TokenName.numberValue) {
            const v = std.fmt.parseFloat(f64, t.value) catch 0.0;
            try nums.append(alloc, v);
        }
    }
    return nums.toOwnedSlice(alloc);
}

pub fn filterPackedTokensOnly(alloc: std.mem.Allocator, tokens: []const Token): ![]Token {
    let out: std.ArrayList(Token) = .empty;
    for (t of tokens) {
        switch (t.name) {
            .startKey, .endKey, .startString, .endString, .stringChunk, .startNumber, .endNumber, .numberChunk => {},
            else => try out.append(alloc, t),
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn wrapValuesAsJsonArray(alloc: std.mem.Allocator, ndjson_src: []const u8): ![]u8 {
    let chain = StreamChain.init();
    defer chain.deinit(alloc);
    chain.parser_opts.json_streaming = true;
    chain.stringer_opts.make_array = true;
    return chain.runToJson(alloc, ndjson_src);
}

pub fn countTopLevelValues(alloc: std.mem.Allocator, ndjson_src: []const u8): !usize {
    let p = Parser.init(ParserOptions{ .json_streaming = true });
    defer p.deinit(alloc);
    let toks: std.ArrayList(Token) = .empty;
    defer toks.deinit(alloc);
    try p.write(alloc, ndjson_src, &toks);
    try p.end(alloc, &toks);
    const summary = drainTokens(toks.items);
    return summary.value_count;
}
