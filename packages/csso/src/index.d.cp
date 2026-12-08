// Type definitions for CP

import { strEq, eqIgnoreCase } from "cap:ascii";
import { Specificity, Declaration, SelectorEntry, NodeKind, CssNode, StyleSheet, UsageData, computeSpecificity, parseStyleSheet, parseDeclarationList, generateStyleSheet, generateDeclarationBlock } from "./ast.cp";
import { compressHexColor, compressNamedColor, compressRgbFunction, compressNumber, compressDimensionToken, compressUrlFunction, compressDeclarationValue, compressAttributeSelector, replacePassNodes } from "./replace.cp";
import { CommentsMode, CleanStats, cleanPass, restructurePass, passRestructBlock, passRestructShorthand } from "./restructure.cp";
import { DeclarationIndexer, passShorthandOverrideElimination, passCollapseBorderShorthand, passCollapseOverflowShorthand, passCollapseGapShorthand, passRejoinIdenticalBlocks, passRemoveDuplicateSelectors } from "./shorthand.cp";
import { ScopeGroup, UsageIndex, StyleSheetMetrics, analyzeStyleSheet, filterNodesByUsageIndex } from "./usage.cp";
export class MinifyOptions {
    restructure: bool,
    force_media_merge: bool,
    comments: CommentsMode,
    usage: UsageData?,
    filename: &[]u8,
}

export class MinifyResult {
    css: &[]u8,
    original_len: usize,
    compressed_len: usize,
    stats: CleanStats,
}

export fn syntaxParse(alloc: std.mem.Allocator, source: &[]u8): !StyleSheet;
export fn syntaxGenerate(alloc: std.mem.Allocator, sheet: StyleSheet): ![]u8;
export fn compress(alloc: std.mem.Allocator, sheet: &mut StyleSheet, opts: MinifyOptions): !CleanStats;
export fn minify(alloc: std.mem.Allocator, source: &[]u8, opts: MinifyOptions): !MinifyResult;
export fn minifyBlock(alloc: std.mem.Allocator, source: &[]u8, opts: MinifyOptions): !MinifyResult;
