// Source: crates.io/inflections@1.1.1 (https://docs.rs/inflections, MIT) | Upstream LOC: 700 -> CP LOC: 755 (107.9%)
//
// String case & inflection transformations: lower case, UPPER CASE, sentence case,
// Title Case, camelCase, PascalCase, kebab-case, Train-Case, snake_case,
// CONSTANT_CASE, plus ordinalize/deordinalize helpers.

const std = @import("std");
import * as case_mod from "./case.cp";

pub const isLowerCodepoint = case_mod.isLowerCodepoint;
pub const isUpperCodepoint = case_mod.isUpperCodepoint;
pub const toLowerCodepoint = case_mod.toLowerCodepoint;
pub const toUpperCodepoint = case_mod.toUpperCodepoint;
pub const isSeparator = case_mod.isSeparator;
pub const swapSeparator = case_mod.swapSeparator;
pub const CharIter = case_mod.CharIter;
pub const BreakCamelIter = case_mod.BreakCamelIter;

pub const toLowerCase = case_mod.toLowerCase;
pub const isLowerCase = case_mod.isLowerCase;
pub const toUpperCase = case_mod.toUpperCase;
pub const isUpperCase = case_mod.isUpperCase;
pub const toSentenceCase = case_mod.toSentenceCase;
pub const isSentenceCase = case_mod.isSentenceCase;
pub const toTitleCase = case_mod.toTitleCase;
pub const isTitleCase = case_mod.isTitleCase;
pub const toCamelCase = case_mod.toCamelCase;
pub const isCamelCase = case_mod.isCamelCase;
pub const toPascalCase = case_mod.toPascalCase;
pub const isPascalCase = case_mod.isPascalCase;
pub const toKebabCase = case_mod.toKebabCase;
pub const isKebabCase = case_mod.isKebabCase;
pub const toTrainCase = case_mod.toTrainCase;
pub const isTrainCase = case_mod.isTrainCase;
pub const toSnakeCase = case_mod.toSnakeCase;
pub const isSnakeCase = case_mod.isSnakeCase;
pub const toConstantCase = case_mod.toConstantCase;
pub const isConstantCase = case_mod.isConstantCase;
pub const ordinalSuffix = case_mod.ordinalSuffix;
pub const ordinalize = case_mod.ordinalize;
pub const deordinalize = case_mod.deordinalize;

/// Fluent wrapper around a string slice providing all `Inflect` trait methods.
pub struct Inflect {
    text: []const u8,

    pub static fn of(s: []const u8): Inflect {
        return Inflect{ text: s };
    }

    pub fn toUpperCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toUpperCase(alloc, _.text);
    }

    pub fn isUpperCase(): bool {
        return case_mod.isUpperCase(_.text);
    }

    pub fn toLowerCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toLowerCase(alloc, _.text);
    }

    pub fn isLowerCase(): bool {
        return case_mod.isLowerCase(_.text);
    }

    pub fn toSentenceCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toSentenceCase(alloc, _.text);
    }

    pub fn isSentenceCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isSentenceCase(alloc, _.text);
    }

    pub fn toTitleCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toTitleCase(alloc, _.text);
    }

    pub fn isTitleCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isTitleCase(alloc, _.text);
    }

    pub fn toCamelCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toCamelCase(alloc, _.text);
    }

    pub fn isCamelCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isCamelCase(alloc, _.text);
    }

    pub fn toPascalCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toPascalCase(alloc, _.text);
    }

    pub fn isPascalCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isPascalCase(alloc, _.text);
    }

    pub fn toKebabCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toKebabCase(alloc, _.text);
    }

    pub fn isKebabCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isKebabCase(alloc, _.text);
    }

    pub fn toTrainCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toTrainCase(alloc, _.text);
    }

    pub fn isTrainCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isTrainCase(alloc, _.text);
    }

    pub fn toSnakeCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toSnakeCase(alloc, _.text);
    }

    pub fn isSnakeCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isSnakeCase(alloc, _.text);
    }

    pub fn toConstantCase(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.toConstantCase(alloc, _.text);
    }

    pub fn isConstantCase(alloc: std.mem.Allocator): !bool {
        return try case_mod.isConstantCase(alloc, _.text);
    }

    pub fn ordinalize(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.ordinalize(alloc, _.text);
    }

    pub fn deordinalize(alloc: std.mem.Allocator): ![]u8 {
        return try case_mod.deordinalize(alloc, _.text);
    }
}

/// Enumerates all 10 case styles supported by `inflections`.
pub enum CaseStyle: u8 {
    Lower,
    Upper,
    Sentence,
    Title,
    Camel,
    Pascal,
    Kebab,
    Train,
    Snake,
    Constant,
}

/// Converts `input` into the specified `CaseStyle`.
pub fn convertCase(alloc: std.mem.Allocator, input: []const u8, style: CaseStyle): ![]u8 {
    return switch (style) {
        .Lower => try case_mod.toLowerCase(alloc, input),
        .Upper => try case_mod.toUpperCase(alloc, input),
        .Sentence => try case_mod.toSentenceCase(alloc, input),
        .Title => try case_mod.toTitleCase(alloc, input),
        .Camel => try case_mod.toCamelCase(alloc, input),
        .Pascal => try case_mod.toPascalCase(alloc, input),
        .Kebab => try case_mod.toKebabCase(alloc, input),
        .Train => try case_mod.toTrainCase(alloc, input),
        .Snake => try case_mod.toSnakeCase(alloc, input),
        .Constant => try case_mod.toConstantCase(alloc, input),
    };
}

/// Checks whether `input` matches the specified `CaseStyle`.
pub fn isCase(alloc: std.mem.Allocator, input: []const u8, style: CaseStyle): !bool {
    return switch (style) {
        .Lower => case_mod.isLowerCase(input),
        .Upper => case_mod.isUpperCase(input),
        .Sentence => try case_mod.isSentenceCase(alloc, input),
        .Title => try case_mod.isTitleCase(alloc, input),
        .Camel => try case_mod.isCamelCase(alloc, input),
        .Pascal => try case_mod.isPascalCase(alloc, input),
        .Kebab => try case_mod.isKebabCase(alloc, input),
        .Train => try case_mod.isTrainCase(alloc, input),
        .Snake => try case_mod.isSnakeCase(alloc, input),
        .Constant => try case_mod.isConstantCase(alloc, input),
    };
}
