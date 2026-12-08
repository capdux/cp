// Source: npm/oniguruma-to-es@4.3.6 (https://github.com/slevithan/oniguruma-to-es, MIT) | Upstream LOC: 1878 -> CP LOC: 1613 (85.9%)
import {
    parse,
    optimizeAst,
    getOptionalOptimizations,
    TokenizeOptions,
    TokenizeRules,
} from "../../oniguruma-parser/src/index.cp";
import {
    Accuracy,
    Target,
    OnigToEsRules,
    ToRegExpOptions,
    ResolvedOptions,
    EsFlagsState,
    InlineFlagState,
    targetOrder,
    isMinTarget,
    resolveTarget,
    getOptions,
    formatEsFlags,
    applyInlineFlagMods,
    areInlineFlagsEqual,
    isValidJsGroupName,
    sanitizeJsGroupName,
} from "./options.cp";
import {
    CodePointRange,
    PosixEsMapping,
    UnicodeSpecialProp,
    CaseFoldPair,
    POSIX_ES_TABLE,
    ONIG_SPECIAL_PROPS,
    ES_SCRIPTS,
    ES_BINARY_PROPS,
    UNICODE_CASE_FOLD_EXTRAS,
    charHasCase,
    getIgnoreCaseMatchChars,
    posixToEsFragment,
    isEsScript,
    isEsBinaryProp,
    unicodePropertyToEs,
    getCodePointRangesFromChars,
} from "./unicode.cp";
import {
    CaptureInfo,
    CaptureTransferEntry,
    TransformStrategy,
    EsNodeKind,
    EsNode,
    TransformResult,
    transform,
} from "./transform.cp";
import {
    GeneratedEsRegex,
    appendEsChar,
    generateEs,
} from "./generate.cp";
import {
    CaptureMapEntry,
    CaptureMap,
    NameMapEntry,
    NameMap,
    MatchSpan,
    EmulatedMatch,
    EmulatedRegExpOptions,
    EmulatedRegExp,
    createCaptureMap,
    createNameMap,
    remapRawCaptures,
    adjustMatchDetailsForOffset,
    resolveOriginalGroupName,
    lookupNamedCaptureValue,
    buildEmulatedRegExp,
} from "./subclass.cp";
const std = @import("std");

pub struct RegExpDetails {
    pattern: []u8,
    flags: []u8,
    options: EmulatedRegExpOptions,
    captures: []CaptureInfo,
    strategy: TransformStrategy,
}

/// Converts an Oniguruma regex pattern into an ECMAScript RegExp pattern, flags,
/// and emulation metadata (`RegExpDetails`).
pub fn toRegExpDetails(alloc: std.mem.Allocator, pattern: []const u8, options: ToRegExpOptions): !RegExpDetails {
    const resolved = getOptions(options);
    const parse_opts = TokenizeOptions{
        flags: resolved.flags,
        rules: TokenizeRules{
            capture_group: resolved.rules.capture_group,
            singleline: resolved.rules.singleline,
        },
    };
    const raw_ast = try parse(alloc, pattern, parse_opts);
    const ast = if (resolved.verbose) raw_ast else try optimizeAst(alloc, raw_ast, getOptionalOptimizations(false));
    const tr = try transform(alloc, ast, resolved);
    const gen = try generateEs(alloc, tr, resolved);
    return RegExpDetails{
        pattern: gen.pattern,
        flags: gen.flags,
        options: EmulatedRegExpOptions{
            hidden_captures: tr.hidden_captures,
            transfers: tr.transfers,
            strategy: tr.strategy,
            has_indices: resolved.has_indices,
        },
        captures: tr.captures,
        strategy: tr.strategy,
    };
}

/// Converts an Oniguruma regex pattern into an `EmulatedRegExp` descriptor ready
/// for ECMAScript RegExp execution with capture/name remapping metadata.
pub fn toRegExp(alloc: std.mem.Allocator, pattern: []const u8, options: ToRegExpOptions): !EmulatedRegExp {
    const details = try toRegExpDetails(alloc, pattern, options);
    return buildEmulatedRegExp(
        alloc,
        details.pattern,
        details.flags,
        details.captures,
        details.options.transfers,
        details.strategy,
    );
}

export {
    Accuracy,
    Target,
    OnigToEsRules,
    ToRegExpOptions,
    ResolvedOptions,
    EsFlagsState,
    InlineFlagState,
    targetOrder,
    isMinTarget,
    resolveTarget,
    getOptions,
    formatEsFlags,
    applyInlineFlagMods,
    areInlineFlagsEqual,
    isValidJsGroupName,
    sanitizeJsGroupName,
    CodePointRange,
    PosixEsMapping,
    UnicodeSpecialProp,
    CaseFoldPair,
    POSIX_ES_TABLE,
    ONIG_SPECIAL_PROPS,
    ES_SCRIPTS,
    ES_BINARY_PROPS,
    UNICODE_CASE_FOLD_EXTRAS,
    charHasCase,
    getIgnoreCaseMatchChars,
    posixToEsFragment,
    isEsScript,
    isEsBinaryProp,
    unicodePropertyToEs,
    getCodePointRangesFromChars,
    CaptureInfo,
    CaptureTransferEntry,
    TransformStrategy,
    EsNodeKind,
    EsNode,
    TransformResult,
    transform,
    GeneratedEsRegex,
    appendEsChar,
    generateEs,
    CaptureMapEntry,
    CaptureMap,
    NameMapEntry,
    NameMap,
    MatchSpan,
    EmulatedMatch,
    EmulatedRegExpOptions,
    EmulatedRegExp,
    createCaptureMap,
    createNameMap,
    remapRawCaptures,
    adjustMatchDetailsForOffset,
    resolveOriginalGroupName,
    lookupNamedCaptureValue,
    buildEmulatedRegExp,
};
