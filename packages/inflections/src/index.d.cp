// Type definitions for CP

import {  } from "./case.cp";
export class Inflect {
    text: &[]u8,
    fn of(s: &[]u8): Inflect;
    fn toUpperCase(alloc: std.mem.Allocator): ![]u8;
    fn isUpperCase(): bool;
    fn toLowerCase(alloc: std.mem.Allocator): ![]u8;
    fn isLowerCase(): bool;
    fn toSentenceCase(alloc: std.mem.Allocator): ![]u8;
    fn isSentenceCase(alloc: std.mem.Allocator): !bool;
    fn toTitleCase(alloc: std.mem.Allocator): ![]u8;
    fn isTitleCase(alloc: std.mem.Allocator): !bool;
    fn toCamelCase(alloc: std.mem.Allocator): ![]u8;
    fn isCamelCase(alloc: std.mem.Allocator): !bool;
    fn toPascalCase(alloc: std.mem.Allocator): ![]u8;
    fn isPascalCase(alloc: std.mem.Allocator): !bool;
    fn toKebabCase(alloc: std.mem.Allocator): ![]u8;
    fn isKebabCase(alloc: std.mem.Allocator): !bool;
    fn toTrainCase(alloc: std.mem.Allocator): ![]u8;
    fn isTrainCase(alloc: std.mem.Allocator): !bool;
    fn toSnakeCase(alloc: std.mem.Allocator): ![]u8;
    fn isSnakeCase(alloc: std.mem.Allocator): !bool;
    fn toConstantCase(alloc: std.mem.Allocator): ![]u8;
    fn isConstantCase(alloc: std.mem.Allocator): !bool;
    fn ordinalize(alloc: std.mem.Allocator): ![]u8;
    fn deordinalize(alloc: std.mem.Allocator): ![]u8;
}

export enum CaseStyle {
    Lower,
    Upper,
    Sentence,
    Title,
    Camel,
    Pascal,
    Kebab,
    Train,
    Snake,
    Constant
}

export fn convertCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): ![]u8;
export fn isCase(alloc: std.mem.Allocator, input: &[]u8, style: CaseStyle): !bool;
