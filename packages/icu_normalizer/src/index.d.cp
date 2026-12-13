// Type definitions for CP

export fn fdfaNfkdTailAt(idx: usize): u16;
export class CanonicalCombiningClass {
    value: u8,
    fn fromIcu4cValue(v: u8): CanonicalCombiningClass;
    fn toIcu4cValue(): u8;
    fn isStarter(): bool;
    fn isVirama(): bool;
    fn isAbove(): bool;
    fn isBelow(): bool;
    fn cmpValue(other: CanonicalCombiningClass): i8;
    fn aliasName(): string;
}

export fn cccNotReordered(): CanonicalCombiningClass;
export fn cccOverlay(): CanonicalCombiningClass;
export fn cccHanReading(): CanonicalCombiningClass;
export fn cccNukta(): CanonicalCombiningClass;
export fn cccKanaVoicing(): CanonicalCombiningClass;
export fn cccVirama(): CanonicalCombiningClass;
export fn cccAttachedBelow(): CanonicalCombiningClass;
export fn cccAttachedAbove(): CanonicalCombiningClass;
export fn cccAttachedAboveRight(): CanonicalCombiningClass;
export fn cccBelow(): CanonicalCombiningClass;
export fn cccAbove(): CanonicalCombiningClass;
export fn cccAboveRight(): CanonicalCombiningClass;
export fn cccDoubleBelow(): CanonicalCombiningClass;
export fn cccDoubleAbove(): CanonicalCombiningClass;
export fn cccIotaSubscript(): CanonicalCombiningClass;
export enum IgnorableBehavior {
    Unsupported,
    Ignored,
    ReplacementCharacter
}

export fn trieValueHasCcc(trie_value: u32): bool;
export fn trieValueIndicatesSpecialNonStarterDecomposition(trie_value: u32): bool;
export fn decompositionStartsWithNonStarter(trie_value: u32): bool;
export fn cccFromTrieValue(trie_value: u32): CanonicalCombiningClass;
export fn starterAndDecomposesToSelfImpl(trie_val: u32): bool;
export fn potentialPassthroughAndCannotCombineBackwardsImpl(trie_val: u32): bool;
export fn inInclusiveRange(c: u32, start: u32, end: u32): bool;
export fn inInclusiveRange16(u: u16, start: u16, end: u16): bool;
export fn charFromU32(u: u32): u32;
export fn charFromU16(u: u16): u32;
export class CharacterAndTrieValue {
    character: u32,
    trie_val: u32,
    fn new(c: u32, trie_value: u32): CharacterAndTrieValue;
    fn starterAndDecomposesToSelf(): bool;
    fn potentialPassthrough(): bool;
    fn canCombineBackwards(): bool;
    fn combiningClass(): CanonicalCombiningClass;
}

export class CharacterAndClass {
    character: u32,
    ccc: CanonicalCombiningClass,
    fn new(c: u32, ccc_val: u8): CharacterAndClass;
    fn scalar(): u32;
    fn cccValue(): u8;
}

export enum NormalizerMarkerKind {
    NormalizerNfdDataV1,
    NormalizerNfdTablesV1,
    NormalizerNfkdDataV1,
    NormalizerNfkdTablesV1,
    NormalizerUts46DataV1,
    NormalizerNfcV1,
    NormalizerNfdSupplementV1
}

export class DataMarkerInfo {
    kind: NormalizerMarkerKind,
    path: string,
    is_singleton: bool,
    fn forKind(kind: NormalizerMarkerKind): DataMarkerInfo;
}

export enum DataErrorKind {
    None,
    MarkerNotFound,
    MissingData,
    InvalidFormat
}

export class DataError {
    kind: DataErrorKind,
    marker: NormalizerMarkerKind,
    fn ok(): DataError;
    fn markerNotFound(m: NormalizerMarkerKind): DataError;
    fn isOk(): bool;
}

export class DecompositionData {
    passthrough_cap: u16,
    compat_mode: bool,
    uts46_mode: bool,
    fn nfd(): DecompositionData;
    fn nfkd(): DecompositionData;
    fn uts46(): DecompositionData;
}

export class DecompositionTables {
    bmp_entry_count: usize,
    non_bmp_entry_count: usize,
    fn nfdCompiled(): DecompositionTables;
    fn nfkdCompiled(): DecompositionTables;
}

export class CanonicalCompositions {
    pair_count: usize,
    includes_hangul: bool,
    fn compiled(): CanonicalCompositions;
}

export class NonRecursiveDecompositionSupplement {
    supplement_count: usize,
    fn compiled(): NonRecursiveDecompositionSupplement;
}

export trait NormalizerDataProvider {
    fn supportsMarker(marker: NormalizerMarkerKind): bool;
    fn loadNfdData(): DecompositionData;
    fn loadNfkdData(): DecompositionData;
    fn loadUts46Data(): DecompositionData;
    fn loadNfcCompositions(): CanonicalCompositions;
}

export class Baked {
    version_major: u16,
    version_minor: u16,
    fn new(): Baked;
}

import { HANGUL_SBASE, HANGUL_LBASE, HANGUL_VBASE, HANGUL_TBASE, HANGUL_LCOUNT, HANGUL_VCOUNT, HANGUL_TCOUNT, HANGUL_NCOUNT, HANGUL_SCOUNT, REPLACEMENT_CHARACTER, FDFA_NFKD_TAIL_LEN, fdfaNfkdTailAt } from "./provider.cp";
export class UtfDecodeResult {
    cp: u32,
    next_pos: usize,
    valid: bool,
}

export fn decodeUtf8Str(s: string, pos: usize): UtfDecodeResult;
export fn decodeUtf8Bytes(bytes: &[]u8, pos: usize): UtfDecodeResult;
export fn decodeUtf16Units(units: &[]u16, pos: usize): UtfDecodeResult;
export fn utf8EncodedLen(cp: u32): usize;
export fn utf16EncodedLen(cp: u32): usize;
export fn encodeUtf8Scalar(cp: u32, out: []u8, pos: usize): usize;
export fn encodeUtf16Scalar(cp: u32, out: []u16, pos: usize): usize;
export fn canonicalCombiningClass(cp: u32): u8;
export fn isHangulSyllable(cp: u32): bool;
export fn isHangulLead(cp: u32): bool;
export fn isHangulVowel(cp: u32): bool;
export fn isHangulTrail(cp: u32): bool;
export fn hangulDecompose(cp: u32, out: []u32): usize;
export fn hangulCompose(l: u32, v: u32, t: u32): u32;
export fn hangulComposePair(first: u32, second: u32): u32;
export fn writePair(out: []u32, a: u32, b: u32): usize;
export fn writeSingle(out: []u32, a: u32): usize;
export fn isCompositionExclusion(cp: u32): bool;
export fn latinCanonicalDecompose(cp: u32, out: []u32): usize;
export fn latinCanonicalCompose(base: u32, comb: u32): u32;
export fn compatibilityDecompose(cp: u32, out: []u32): usize;
export fn canonicalOrder(cps: []u32);
export fn composeInPlace(cps: []u32, count: usize): usize;
export fn extendedCanonicalDecompose(cp: u32, out: []u32): usize;
export fn extendedCanonicalCompose(base: u32, comb: u32): u32;
export class Utf8CharsCursor {
    pos: usize,
    total_len: usize,
    fn new(total_len: usize): Utf8CharsCursor;
    fn remainingBytes(): usize;
    fn isDone(): bool;
    fn nextFrom(_: auto, bytes: &[]u8): UtfDecodeResult;
}

export class Utf16CharsCursor {
    pos: usize,
    total_len: usize,
    fn new(total_len: usize): Utf16CharsCursor;
    fn remainingUnits(): usize;
    fn isDone(): bool;
    fn nextFrom(_: auto, units: &[]u16): UtfDecodeResult;
}

export fn isWellFormedUtf8(bytes: &[]u8): bool;
export fn isWellFormedUtf16(units: &[]u16): bool;
export fn countScalarsUtf8(bytes: &[]u8): usize;
export fn countScalarsUtf16(units: &[]u16): usize;
import { HANGUL_SBASE, HANGUL_LBASE, HANGUL_VBASE, HANGUL_TBASE, HANGUL_TCOUNT, HANGUL_NCOUNT, HANGUL_SCOUNT, CanonicalCombiningClass, CanonicalCompositions, DecompositionData, DecompositionTables, NonRecursiveDecompositionSupplement, DataError, Baked } from "./provider.cp";
import { canonicalCombiningClass, hangulComposePair, latinCanonicalCompose, latinCanonicalDecompose, isHangulSyllable, isCompositionExclusion } from "./tables.cp";
export enum DecomposedKind {
    Default,
    Singleton,
    Expansion
}

export class Decomposed {
    kind: DecomposedKind,
    first: u32,
    second: u32,
    fn defaultSelf(): Decomposed;
    fn singleton(c: u32): Decomposed;
    fn expansion(first: u32, second: u32): Decomposed;
    fn isDefault(): bool;
    fn isSingleton(): bool;
    fn isExpansion(): bool;
}

export class ComposedOption {
    ok: bool,
    value: u32,
    fn some(cp: u32): ComposedOption;
    fn none(): ComposedOption;
}

export trait ComposeFunc {
    fn hbCompose(a: u32, b: u32): u32;
}

export trait DecomposeFunc {
    fn hbDecompose(ab: u32): Decomposed;
}

export trait CombiningClassFunc {
    fn hbCombiningClass(ch: u32): u8;
}

export class CanonicalCompositionBorrowed {
    data: CanonicalCompositions,
    fn new(): CanonicalCompositionBorrowed;
    fn staticToOwned(): CanonicalComposition;
    fn compose(starter: u32, second: u32): ComposedOption;
}

export class CanonicalComposition {
    data: CanonicalCompositions,
    fn new(): CanonicalComposition;
    fn tryNewUnstable(provider: Baked): CanonicalComposition;
    fn asBorrowed(): CanonicalCompositionBorrowed;
    fn compose(starter: u32, second: u32): ComposedOption;
}

export class CanonicalDecompositionBorrowed {
    decompositions: DecompositionData,
    tables: DecompositionTables,
    non_recursive: NonRecursiveDecompositionSupplement,
    fn new(): CanonicalDecompositionBorrowed;
    fn staticToOwned(): CanonicalDecomposition;
    fn decompose(c: u32): Decomposed;
}

export class CanonicalDecomposition {
    decompositions: DecompositionData,
    tables: DecompositionTables,
    non_recursive: NonRecursiveDecompositionSupplement,
    fn new(): CanonicalDecomposition;
    fn tryNewUnstable(provider: Baked): CanonicalDecomposition;
    fn asBorrowed(): CanonicalDecompositionBorrowed;
    fn decompose(c: u32): Decomposed;
}

export class CanonicalCombiningClassMapBorrowed {
    decompositions: DecompositionData,
    fn new(): CanonicalCombiningClassMapBorrowed;
    fn staticToOwned(): CanonicalCombiningClassMap;
    fn getU8(c: u32): u8;
    fn get32U8(c: u32): u8;
    fn get(c: u32): CanonicalCombiningClass;
    fn get32(c: u32): CanonicalCombiningClass;
    fn isVirama(c: u32): bool;
}

export class CanonicalCombiningClassMap {
    decompositions: DecompositionData,
    fn new(): CanonicalCombiningClassMap;
    fn tryNewUnstable(provider: Baked): CanonicalCombiningClassMap;
    fn asBorrowed(): CanonicalCombiningClassMapBorrowed;
    fn getU8(c: u32): u8;
    fn get(c: u32): CanonicalCombiningClass;
}

export fn propertyDataErrorOk(err: DataError): bool;
import { isAscii } from "cap:ascii";
import { bytesEq } from "cap:bin";
import { NFD_PASSTHROUGH_BOUND, NFC_PASSTHROUGH_BOUND, NFKD_PASSTHROUGH_BOUND, IgnorableBehavior, DecompositionData, DecompositionTables, CanonicalCompositions, Baked } from "./provider.cp";
import { decodeUtf8Str, decodeUtf8Bytes, decodeUtf16Units, encodeUtf8Scalar, encodeUtf16Scalar, canonicalCombiningClass, hangulDecompose, latinCanonicalDecompose, compatibilityDecompose, canonicalOrder, composeInPlace } from "./tables.cp";
export class SplitNormalizedResult {
    prefix_len: usize,
    total_len: usize,
    fn isFullyNormalized(): bool;
    fn suffixLen(): usize;
}

export trait NormalizationSink {
    fn sinkRemaining(): usize;
    fn sinkFailed(): bool;
}

export class IsNormalizedSinkStr {
    cursor: usize,
    total_len: usize,
    mismatched: bool,
    fn new(total_len: usize): IsNormalizedSinkStr;
    fn remainingLen(): usize;
    fn checkChar(_: auto, expect: string, cp: u32): bool;
}

export class IsNormalizedSinkUtf8 {
    cursor: usize,
    total_len: usize,
    mismatched: bool,
    fn new(total_len: usize): IsNormalizedSinkUtf8;
    fn remainingLen(): usize;
    fn checkChar(_: auto, expect: &[]u8, cp: u32): bool;
}

export class IsNormalizedSinkUtf16 {
    cursor: usize,
    total_len: usize,
    mismatched: bool,
    fn new(total_len: usize): IsNormalizedSinkUtf16;
    fn remainingLen(): usize;
    fn checkChar(_: auto, expect: &[]u16, cp: u32): bool;
}

export class ScalarOption {
    ok: bool,
    cp: u32,
    fn some(cp: u32): ScalarOption;
    fn none(): ScalarOption;
}

export class DecompositionIter {
    buf: [512]u32,
    count: usize,
    pos: usize,
    compat: bool,
    ignorable_behavior: IgnorableBehavior,
    fn fromStr(input: string, compat: bool): DecompositionIter;
    fn next(_: auto): ScalarOption;
    fn remaining(): usize;
    fn isEmpty(): bool;
}

export class CompositionIter {
    buf: [512]u32,
    count: usize,
    pos: usize,
    compat: bool,
    fn fromStr(input: string, compat: bool): CompositionIter;
    fn next(_: auto): ScalarOption;
    fn remaining(): usize;
    fn isEmpty(): bool;
}

export fn normalizeStrCore(input: string, compat: bool, compose: bool, out: []u8): usize;
export fn normalizeUtf8BytesCore(input: &[]u8, compat: bool, compose: bool, out: []u8): usize;
export fn normalizeUtf16UnitsCore(input: &[]u16, compat: bool, compose: bool, out: []u16): usize;
export fn decomposingNormalizeToStr(text: string, compat: bool, out: []u8): usize;
export fn decomposingNormalizeToUtf8(text: &[]u8, compat: bool, out: []u8): usize;
export fn decomposingNormalizeToUtf16(text: &[]u16, compat: bool, out: []u16): usize;
export fn composingNormalizeToStr(text: string, compat: bool, out: []u8): usize;
export fn composingNormalizeToUtf8(text: &[]u8, compat: bool, out: []u8): usize;
export fn composingNormalizeToUtf16(text: &[]u16, compat: bool, out: []u16): usize;
export fn normalizedPrefixLenStr(text: string, compat: bool, compose: bool): usize;
export fn normalizedPrefixLenUtf8(text: &[]u8, compat: bool, compose: bool): usize;
export fn normalizedPrefixLenUtf16(text: &[]u16, compat: bool, compose: bool): usize;
export class DecomposingNormalizerBorrowed {
    decompositions: DecompositionData,
    tables: DecompositionTables,
    decomposition_passthrough_bound: u8,
    composition_passthrough_bound: u16,
    fn newNfd(): DecomposingNormalizerBorrowed;
    fn newNfkd(): DecomposingNormalizerBorrowed;
    fn staticToOwned(): DecomposingNormalizer;
    fn normalizeIter(input: string): DecompositionIter;
    fn normalizeTo(text: string, out: []u8): usize;
    fn normalizeUtf8To(text: &[]u8, out: []u8): usize;
    fn normalizeUtf16To(text: &[]u16, out: []u16): usize;
    fn isNormalizedUpTo(text: string): usize;
    fn splitNormalized(text: string): SplitNormalizedResult;
    fn isNormalized(text: string): bool;
    fn isNormalizedUtf8UpTo(text: &[]u8): usize;
    fn splitNormalizedUtf8(text: &[]u8): SplitNormalizedResult;
    fn isNormalizedUtf8(text: &[]u8): bool;
    fn isNormalizedUtf16UpTo(text: &[]u16): usize;
    fn splitNormalizedUtf16(text: &[]u16): SplitNormalizedResult;
    fn isNormalizedUtf16(text: &[]u16): bool;
}

export class DecomposingNormalizer {
    decompositions: DecompositionData,
    tables: DecompositionTables,
    decomposition_passthrough_bound: u8,
    composition_passthrough_bound: u16,
    fn newNfd(): DecomposingNormalizer;
    fn newNfkd(): DecomposingNormalizer;
    fn tryNewNfdUnstable(provider: Baked): DecomposingNormalizer;
    fn tryNewNfkdUnstable(provider: Baked): DecomposingNormalizer;
    fn asBorrowed(): DecomposingNormalizerBorrowed;
    fn normalizeTo(text: string, out: []u8): usize;
    fn isNormalized(text: string): bool;
    fn splitNormalized(text: string): SplitNormalizedResult;
}

export class ComposingNormalizerBorrowed {
    decomposing_normalizer: DecomposingNormalizerBorrowed,
    canonical_compositions: CanonicalCompositions,
    fn newNfc(): ComposingNormalizerBorrowed;
    fn newNfkc(): ComposingNormalizerBorrowed;
    fn staticToOwned(): ComposingNormalizer;
    fn normalizeIter(input: string): CompositionIter;
    fn normalizeTo(text: string, out: []u8): usize;
    fn normalizeUtf8To(text: &[]u8, out: []u8): usize;
    fn normalizeUtf16To(text: &[]u16, out: []u16): usize;
    fn isNormalizedUpTo(text: string): usize;
    fn splitNormalized(text: string): SplitNormalizedResult;
    fn isNormalized(text: string): bool;
    fn isNormalizedUtf8UpTo(text: &[]u8): usize;
    fn splitNormalizedUtf8(text: &[]u8): SplitNormalizedResult;
    fn isNormalizedUtf8(text: &[]u8): bool;
    fn isNormalizedUtf16UpTo(text: &[]u16): usize;
    fn splitNormalizedUtf16(text: &[]u16): SplitNormalizedResult;
    fn isNormalizedUtf16(text: &[]u16): bool;
}

export class ComposingNormalizer {
    decomposing_normalizer: DecomposingNormalizer,
    canonical_compositions: CanonicalCompositions,
    fn newNfc(): ComposingNormalizer;
    fn newNfkc(): ComposingNormalizer;
    fn tryNewNfcUnstable(provider: Baked): ComposingNormalizer;
    fn tryNewNfkcUnstable(provider: Baked): ComposingNormalizer;
    fn asBorrowed(): ComposingNormalizerBorrowed;
    fn normalizeTo(text: string, out: []u8): usize;
    fn isNormalized(text: string): bool;
    fn splitNormalized(text: string): SplitNormalizedResult;
}

export fn normalizeNfd(input: string, out: []u8): usize;
export fn normalizeNfc(input: string, out: []u8): usize;
export fn normalizeNfkd(input: string, out: []u8): usize;
export fn normalizeNfkc(input: string, out: []u8): usize;
export fn isNfc(input: string): bool;
export fn isNfd(input: string): bool;
export fn isNfkc(input: string): bool;
export fn isNfkd(input: string): bool;
export fn eqNfc(a: string, b: string): bool;
export fn eqNfkc(a: string, b: string): bool;
import { REPLACEMENT_CHARACTER, IgnorableBehavior, Baked } from "./provider.cp";
import { canonicalCombiningClass, decodeUtf8Str, encodeUtf8Scalar, hangulDecompose, latinCanonicalDecompose, compatibilityDecompose, canonicalOrder, composeInPlace } from "./tables.cp";
export enum Uts46Status {
    Valid,
    Ignored,
    Mapped,
    Disallowed,
    Deviation
}

export fn uts46Classify(cp: u32): Uts46Status;
export fn uts46MapScalar(cp: u32, behavior: IgnorableBehavior, out: []u32): usize;
export fn uts46ProcessUtf8(input: string, behavior: IgnorableBehavior, out: []u8): usize;
export class Uts46MapperBorrowed {
    passthrough_bound: u16,
    fn new(): Uts46MapperBorrowed;
    fn staticToOwned(): Uts46Mapper;
    fn isVirama(c: u32): bool;
    fn mapNormalize(input: string, out: []u8): usize;
    fn normalizeValidate(input: string, out: []u8): usize;
    fn isValidNormalized(label: string): bool;
}

export class Uts46Mapper {
    passthrough_bound: u16,
    fn new(): Uts46Mapper;
    fn tryNew(provider: Baked): Uts46Mapper;
    fn asBorrowed(): Uts46MapperBorrowed;
    fn isVirama(c: u32): bool;
    fn mapNormalize(input: string, out: []u8): usize;
    fn normalizeValidate(input: string, out: []u8): usize;
}

export fn uts46IsStd3AsciiAllowed(cp: u32): bool;
export fn uts46IsJoiner(cp: u32): bool;
export fn uts46CheckHyphens(label: string): bool;
export fn uts46CheckLeadingCombiningMark(label: string): bool;
export fn uts46MapNormalizeChecked(input: string, out: []u8): usize;
