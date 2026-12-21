// Source: npm/csso@5.0.5 (https://github.com/css/csso, MIT) | Upstream LOC: 3266 -> CP LOC: 2647 (81.0%)
import { strEq, eqIgnoreCase } from "cap:ascii";
import {
    Specificity,
    Declaration,
    SelectorEntry,
    NodeKind,
    CssNode,
    StyleSheet,
    UsageData,
    computeSpecificity,
    parseStyleSheet,
    parseDeclarationList,
    generateStyleSheet,
    generateDeclarationBlock,
} from "./ast.cp";
import {
    compressHexColor,
    compressNamedColor,
    compressRgbFunction,
    compressNumber,
    compressDimensionToken,
    compressUrlFunction,
    compressDeclarationValue,
    compressAttributeSelector,
    replacePassNodes,
} from "./replace.cp";
import {
    CommentsMode,
    CleanStats,
    cleanPass,
    restructurePass,
    passRestructBlock,
    passRestructShorthand,
} from "./restructure.cp";
import {
    DeclarationIndexer,
    passShorthandOverrideElimination,
    passCollapseBorderShorthand,
    passCollapseOverflowShorthand,
    passCollapseGapShorthand,
    passRejoinIdenticalBlocks,
    passRemoveDuplicateSelectors,
} from "./shorthand.cp";
import {
    ScopeGroup,
    UsageIndex,
    StyleSheetMetrics,
    analyzeStyleSheet,
    filterNodesByUsageIndex,
} from "./usage.cp";
const std = @import("std");

pub const version: []const u8 = "5.0.5";

pub const CssSpecificity = Specificity;
pub const CssDeclaration = Declaration;
pub const CssSelectorEntry = SelectorEntry;
pub const CssNodeKind = NodeKind;
pub const CssAstNode = CssNode;
pub const CssStyleSheet = StyleSheet;
pub const CssUsageData = UsageData;
pub const CssCommentsMode = CommentsMode;
pub const CssCleanStats = CleanStats;

pub struct MinifyOptions {
    pub restructure: bool = true,
    pub force_media_merge: bool = false,
    pub comments: CommentsMode = CommentsMode.exclamation,
    pub usage: UsageData? = null,
    pub filename: []const u8 = "<unknown>",
}

pub struct MinifyResult {
    pub css: []const u8,
    pub original_len: usize,
    pub compressed_len: usize,
    pub stats: CleanStats,
}

pub fn syntaxParse(alloc: std.mem.Allocator, source: []const u8): !StyleSheet {
    return parseStyleSheet(alloc, source);
}

pub fn syntaxGenerate(alloc: std.mem.Allocator, sheet: StyleSheet): ![]u8 {
    return generateStyleSheet(alloc, sheet);
}

pub fn compress(alloc: std.mem.Allocator, sheet: *StyleSheet, opts: MinifyOptions): !CleanStats {
    let stats = CleanStats{};
    let seen_first_comment = false;

    cleanPass(sheet.nodes, opts.comments, opts.usage, &stats, &seen_first_comment);
    try replacePassNodes(alloc, sheet.nodes, false);
    if (opts.restructure) {
        let indexer = DeclarationIndexer.init();
        indexer.indexNodes(sheet.nodes);
        passRemoveDuplicateSelectors(sheet.nodes);
        try restructurePass(alloc, sheet, opts.force_media_merge, &stats);
        passShorthandOverrideElimination(sheet.nodes, &stats);
        try passCollapseBorderShorthand(alloc, sheet.nodes, &stats);
        try passCollapseOverflowShorthand(alloc, sheet.nodes, &stats);
        try passCollapseGapShorthand(alloc, sheet.nodes, &stats);
        try passRejoinIdenticalBlocks(alloc, sheet.nodes, &stats);
    }
    cleanPass(sheet.nodes, opts.comments, opts.usage, &stats, &seen_first_comment);
    return stats;
}

pub fn minify(alloc: std.mem.Allocator, source: []const u8, opts: MinifyOptions): !MinifyResult {
    let sheet = try parseStyleSheet(alloc, source);
    const stats = try compress(alloc, &sheet, opts);
    const css = try generateStyleSheet(alloc, sheet);
    return MinifyResult{
        .css = css,
        .original_len = source.len,
        .compressed_len = css.len,
        .stats = stats,
    };
}

pub fn minifyBlock(alloc: std.mem.Allocator, source: []const u8, opts: MinifyOptions): !MinifyResult {
    let decls = try parseDeclarationList(alloc, source);
    let stats = CleanStats{};
    for (i of 0..decls.len) {
        decls[i].value = try compressDeclarationValue(alloc, decls[i].property, decls[i].value);
    }
    if (opts.restructure) {
        let single_slice = try unsafe { alloc.alloc(CssNode, 1) };
        single_slice[0] = CssNode{
            .kind = NodeKind.rule,
            .declarations = decls,
            .has_block = true,
        };
        passRestructBlock(single_slice, &stats);
        try passRestructShorthand(alloc, single_slice, &stats);
        decls = single_slice[0].declarations;
    }
    const css = try generateDeclarationBlock(alloc, decls);
    return MinifyResult{
        .css = css,
        .original_len = source.len,
        .compressed_len = css.len,
        .stats = stats,
    };
}
