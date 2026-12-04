// Type definitions for CP

export enum WordMode {
    Boundary,
    Lowercase,
    Uppercase
}

export enum CaseStyle {
    UpperCamel,
    LowerCamel,
    Snake,
    ShoutySnake,
    Kebab,
    ShoutyKebab,
    Title,
    Train
}

export class FmtBuffer {
    buf: []u8,
    pos: usize,
    fn new(out: []u8): FmtBuffer;
    fn written(): usize;
    fn remaining(): usize;
    fn isFull(): bool;
    fn writeByte(_: auto, b: u8): bool;
    fn writeStr(_: auto, s: string): usize;
    fn writeCodepoint(_: auto, cp: u32): usize;
    fn asSlice(): &[]u8;
}

export class HckRune {
    cp: u32,
    len: usize,
}

export fn hckBuildAsciiClsLut(): [256]u8;
export fn hckBuildLowerLut(): [256]u8;
export fn hckBuildUpperLut(): [256]u8;
export fn hckDecodeUtf8(src: string, offset: usize): HckRune;
export fn hckClassifyUnicode(cp: u32): u8;
export fn hckClassifyUnicode(cp: u32): u8;
export fn hckClassify(cp: u32): u8;
export fn hckToLowerCp(cp: u32): u32;
export fn hckToUpperCp(cp: u32): u32;
export fn hckEncodeUtf8(cp: u32, out: []u8, pos: usize): usize;
export fn hckEmitWord(src: string, start: usize, end: usize, out: []u8, wpos: usize, word_idx: usize, sep: u8, style: u8): usize;
export fn hckConvert(src: string, out: []u8, sep: u8, style: u8): usize;
export fn lowercaseWord(word: string, f: &mut FmtBuffer): usize;
export fn uppercaseWord(word: string, f: &mut FmtBuffer): usize;
export fn capitalizeWord(word: string, f: &mut FmtBuffer): usize;
export fn nextWordMode(cp: u32, current: WordMode): WordMode;
export fn toCaseStyle(src: string, style: CaseStyle, out: []u8): usize;
export fn toUpperCamelCase(src: string, out: []u8): usize;
export fn toPascalCase(src: string, out: []u8): usize;
export fn toLowerCamelCase(src: string, out: []u8): usize;
export fn toSnakeCase(src: string, out: []u8): usize;
export fn toSnekCase(src: string, out: []u8): usize;
export fn toShoutySnakeCase(src: string, out: []u8): usize;
export fn toShoutySnekCase(src: string, out: []u8): usize;
export fn toKebabCase(src: string, out: []u8): usize;
export fn toShoutyKebabCase(src: string, out: []u8): usize;
export fn toTitleCase(src: string, out: []u8): usize;
export fn toTrainCase(src: string, out: []u8): usize;
export trait Display {
    fn fmt(out: []u8): usize;
}

export trait ToLowerCamelCase {
    fn to_lower_camel_case(out: []u8): usize;
}

export trait ToUpperCamelCase {
    fn to_upper_camel_case(out: []u8): usize;
}

export trait ToPascalCase {
    fn to_pascal_case(out: []u8): usize;
}

export trait ToKebabCase {
    fn to_kebab_case(out: []u8): usize;
}

export trait ToShoutyKebabCase {
    fn to_shouty_kebab_case(out: []u8): usize;
}

export trait ToSnakeCase {
    fn to_snake_case(out: []u8): usize;
}

export trait ToSnekCase {
    fn to_snek_case(out: []u8): usize;
}

export trait ToShoutySnakeCase {
    fn to_shouty_snake_case(out: []u8): usize;
}

export trait ToShoutySnekCase {
    fn TO_SHOUTY_SNEK_CASE(out: []u8): usize;
}

export trait ToTitleCase {
    fn to_title_case(out: []u8): usize;
}

export trait ToTrainCase {
    fn to_train_case(out: []u8): usize;
}

export class HeckStr {
    inner: string,
    fn new(s: string): HeckStr;
    fn asStr(): string;
    fn len(): usize;
    fn isEmpty(): bool;
}

export class AsKebabCase {
    inner: string,
    fn new(s: string): AsKebabCase;
}

export class AsLowerCamelCase {
    inner: string,
    fn new(s: string): AsLowerCamelCase;
}

export class AsUpperCamelCase {
    inner: string,
    fn new(s: string): AsUpperCamelCase;
}

export class AsShoutyKebabCase {
    inner: string,
    fn new(s: string): AsShoutyKebabCase;
}

export class AsSnakeCase {
    inner: string,
    fn new(s: string): AsSnakeCase;
}

export class AsShoutySnakeCase {
    inner: string,
    fn new(s: string): AsShoutySnakeCase;
}

export class AsTitleCase {
    inner: string,
    fn new(s: string): AsTitleCase;
}

export class AsTrainCase {
    inner: string,
    fn new(s: string): AsTrainCase;
}

export fn hckSliceEq(a: &[]u8, b: string): bool;
export fn assertKebabCase(input: string, expected: string): bool;
export fn assertLowerCamelCase(input: string, expected: string): bool;
export fn assertUpperCamelCase(input: string, expected: string): bool;
export fn assertSnakeCase(input: string, expected: string): bool;
export fn assertShoutyKebabCase(input: string, expected: string): bool;
export fn assertShoutySnakeCase(input: string, expected: string): bool;
export fn assertTitleCase(input: string, expected: string): bool;
export fn assertTrainCase(input: string, expected: string): bool;
export fn assertUnicodeCaseConversion(style: CaseStyle, input: string, expected: string): bool;
