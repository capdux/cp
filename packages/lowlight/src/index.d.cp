// Type definitions for CP

import { strEq, eqIgnoreCase, isSpace, isAlpha, isDigit } from "cap:ascii";
import { tokenize, Token, TOK_PLAIN, TOK_KEYWORD, TOK_STRING, TOK_NUMBER, TOK_COMMENT, TOK_OPERATOR, TOK_TYPE, TOK_PUNCT, LANG_CODE, LANG_JSON, LANG_SQL } from "highlight.js";
import { ALL_LANGUAGES } from "./all.cp";
import { COMMON_LANGUAGES } from "./common.cp";
import { HastNode, HastEmitter } from "./hast_emitter.cp";
export class HighlightOptions {
    prefix: &[]u8,
}

export class AutoOptions {
    prefix: &[]u8,
    subset: (&[]&[]u8)?,
}

export enum GrammarKind {
    Code,
    Json,
    Sql,
    Css,
    Xml,
    Diff,
    Yaml,
    Markdown,
    Plaintext
}

export class AliasEntry {
    alias: &[]u8,
    target: &[]u8,
}

export class DefaultAlias {
    alias: &[]u8,
    target: &[]u8,
}

export fn classifyGrammar(lang: &[]u8): GrammarKind;
export fn scopeForTokenKind(kind: u8): (&[]u8)?;
export fn highlightCss(emitter: &mut HastEmitter, src: &[]u8): !usize;
export fn highlightXml(emitter: &mut HastEmitter, src: &[]u8): !usize;
export fn highlightDiff(emitter: &mut HastEmitter, src: &[]u8): !usize;
export fn highlightYaml(emitter: &mut HastEmitter, src: &[]u8): !usize;
export fn highlightMarkdown(emitter: &mut HastEmitter, src: &[]u8): !usize;
export fn highlightWithHljs(emitter: &mut HastEmitter, src: &[]u8, lang_code: u8): !usize;
export class Lowlight {
    alloc: std.mem.Allocator,
    languages: std.ArrayList([]const u8),
    aliases: std.ArrayList(AliasEntry),
    fn init(alloc: std.mem.Allocator, initial_grammars: (&[]&[]u8)?): !Lowlight;
    fn deinit(_: auto);
    fn register(_: auto, name: &[]u8): !void;
    fn registerMany(_: auto, names: &[]&[]u8): !void;
    fn registerAlias(_: auto, language: &[]u8, alias: &[]u8): !void;
    fn registerAliases(_: auto, language: &[]u8, alias_list: &[]&[]u8): !void;
    fn resolveLanguage(alias_or_name: &[]u8): (&[]u8)?;
    fn registered(alias_or_name: &[]u8): bool;
    fn listLanguages(): &[]&[]u8;
    fn highlight(language: &[]u8, value: &[]u8, options: HighlightOptions): !&mut HastNode;
    fn highlightAuto(value: &[]u8, options: AutoOptions): !&mut HastNode;
}

export fn createLowlight(alloc: std.mem.Allocator, grammars: (&[]&[]u8)?): !Lowlight;
