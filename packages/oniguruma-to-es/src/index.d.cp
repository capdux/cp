// Type definitions for CP

import { parse, optimizeAst, getOptionalOptimizations, TokenizeOptions, TokenizeRules } from "../../oniguruma-parser/src/index.cp";
import { Accuracy, Target, OnigToEsRules, ToRegExpOptions, ResolvedOptions, EsFlagsState, InlineFlagState, targetOrder, isMinTarget, resolveTarget, getOptions, formatEsFlags, applyInlineFlagMods, areInlineFlagsEqual, isValidJsGroupName, sanitizeJsGroupName } from "./options.cp";
import { CodePointRange, PosixEsMapping, UnicodeSpecialProp, CaseFoldPair, POSIX_ES_TABLE, ONIG_SPECIAL_PROPS, ES_SCRIPTS, ES_BINARY_PROPS, UNICODE_CASE_FOLD_EXTRAS, charHasCase, getIgnoreCaseMatchChars, posixToEsFragment, isEsScript, isEsBinaryProp, unicodePropertyToEs, getCodePointRangesFromChars } from "./unicode.cp";
import { CaptureInfo, CaptureTransferEntry, TransformStrategy, EsNodeKind, EsNode, TransformResult, transform } from "./transform.cp";
import { GeneratedEsRegex, appendEsChar, generateEs } from "./generate.cp";
import { CaptureMapEntry, CaptureMap, NameMapEntry, NameMap, MatchSpan, EmulatedMatch, EmulatedRegExpOptions, EmulatedRegExp, createCaptureMap, createNameMap, remapRawCaptures, adjustMatchDetailsForOffset, resolveOriginalGroupName, lookupNamedCaptureValue, buildEmulatedRegExp } from "./subclass.cp";
export class RegExpDetails {
    pattern: []u8,
    flags: []u8,
    options: EmulatedRegExpOptions,
    captures: []CaptureInfo,
    strategy: TransformStrategy,
}

export fn toRegExpDetails(alloc: std.mem.Allocator, pattern: &[]u8, options: ToRegExpOptions): !RegExpDetails;
export fn toRegExp(alloc: std.mem.Allocator, pattern: &[]u8, options: ToRegExpOptions): !EmulatedRegExp;
