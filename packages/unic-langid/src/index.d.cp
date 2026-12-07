// Type definitions for CP

import {  } from "./subtags.cp";
import {  } from "./layout_table.cp";
export class SubtagIter {
    data: &[]u8,
    pos: usize,
    done: bool,
    fn init(input: &[]u8): SubtagIter;
    fn peek(): (&[]u8)?;
    fn next(_: auto): (&[]u8)?;
}

export fn sortAndDedupVariants(items: []Variant): usize;
export class Parts {
    language: Language,
    script: Script?,
    region: Region?,
    variants: []Variant,
}

export class LanguageIdentifier {
    language: Language,
    script: Script?,
    region: Region?,
    variants_buf: ([]Variant)?,
    fn default(): LanguageIdentifier;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): LanguageIdentifier ! LanguageIdentifierError;
    fn fromBytes(alloc: std.mem.Allocator, v: &[]u8): LanguageIdentifier ! LanguageIdentifierError;
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): LanguageIdentifier ! LanguageIdentifierError;
    fn fromParts(alloc: std.mem.Allocator, language_in: Language, script_in: Script?, region_in: Region?, variants_in: &[]Variant): LanguageIdentifier ! LanguageIdentifierError;
    fn fromRawPartsUnchecked(language_in: Language, script_in: Script?, region_in: Region?, variants_in: ([]Variant)?): LanguageIdentifier;
    fn tryFromIter(alloc: std.mem.Allocator, iter: &mut SubtagIter, allow_extension: bool): LanguageIdentifier ! LanguageIdentifierError;
    fn intoParts(alloc: std.mem.Allocator): Parts ! LanguageIdentifierError;
    fn variants(): &[]Variant;
    fn setVariants(_: auto, alloc: std.mem.Allocator, variants_in: &[]Variant): void ! LanguageIdentifierError;
    fn hasVariant(v: Variant): bool;
    fn clearVariants(_: auto, alloc: std.mem.Allocator);
    fn eql(other: LanguageIdentifier): bool;
    fn matches(other: LanguageIdentifier, self_as_range: bool, other_as_range: bool): bool;
    fn characterDirection(): CharacterDirection;
    fn toString(alloc: std.mem.Allocator): ![]u8;
    fn eqlStr(alloc: std.mem.Allocator, expected: &[]u8): !bool;
}

export fn optScriptEql(a: Script?, b: Script?): bool;
export fn optRegionEql(a: Region?, b: Region?): bool;
export fn variantSlicesEql(a: &[]Variant, b: &[]Variant): bool;
export fn optScriptMatches(a: Script?, b: Script?, as_range1: bool, as_range2: bool): bool;
export fn optRegionMatches(a: Region?, b: Region?, as_range1: bool, as_range2: bool): bool;
export fn variantSlicesMatch(a: &[]Variant, b: &[]Variant, as_range1: bool, as_range2: bool): bool;
export fn parseLanguageIdentifierFromIter(alloc: std.mem.Allocator, iter: &mut SubtagIter, allow_extension: bool): LanguageIdentifier ! LanguageIdentifierError;
export fn parseLanguageIdentifier(alloc: std.mem.Allocator, input: &[]u8): LanguageIdentifier ! LanguageIdentifierError;
export fn canonicalize(alloc: std.mem.Allocator, input: &[]u8): []u8 ! LanguageIdentifierError;
export fn langid(alloc: std.mem.Allocator, s: &[]u8): LanguageIdentifier ! LanguageIdentifierError;
export fn lang(s: &[]u8): Language ! ParserError;
export fn script(s: &[]u8): Script ! ParserError;
export fn region(s: &[]u8): Region ! ParserError;
export fn variant(s: &[]u8): Variant ! ParserError;
