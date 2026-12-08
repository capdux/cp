// Source: npm/js-beautify@2.0.3 (https://github.com/beautifier/js-beautify, MIT) | Upstream LOC: 7246 -> CP LOC: 6908 (95.3%)
const std = @import("std");

import { InputScanner } from "./core/input_scanner.cp";
export { InputScanner } from "./core/input_scanner.cp";

import { Token, TokenType, TokenStream, DirectivesInfo, DirectivePair, NO_TOKEN } from "./core/token.cp";
export { Token, TokenType, TokenStream, DirectivesInfo, DirectivePair, NO_TOKEN } from "./core/token.cp";

import {
    BraceStyle,
    OperatorPosition,
    WrapAttributes,
    IndentScripts,
    TemplatingConfig,
    BaseOptions,
    JsOptions,
    CssOptions,
    HtmlOptions,
} from "./core/options.cp";
export {
    BraceStyle,
    OperatorPosition,
    WrapAttributes,
    IndentScripts,
    TemplatingConfig,
    BaseOptions,
    JsOptions,
    CssOptions,
    HtmlOptions,
} from "./core/options.cp";

import { Output, OutputLine, IndentStringCache } from "./core/output.cp";
export { Output, OutputLine, IndentStringCache } from "./core/output.cp";

import { Directives, WhitespaceScanner, TemplatableReader } from "./core/directives.cp";
export { Directives, WhitespaceScanner, TemplatableReader } from "./core/directives.cp";

import {
    JsTokenizer,
    isPositionableOperator,
    isLineStarter,
    isReservedWord,
    unescapeJsString,
} from "./javascript/tokenizer.cp";
export {
    JsTokenizer,
    isPositionableOperator,
    isLineStarter,
    isReservedWord,
    unescapeJsString,
} from "./javascript/tokenizer.cp";

import { JsBeautifier, JsMode, JsFlags, jsBeautify, defaultJsOptions } from "./javascript/beautifier.cp";
export { JsBeautifier, JsMode, JsFlags, jsBeautify, defaultJsOptions } from "./javascript/beautifier.cp";

import { CssBeautifier, cssBeautify, defaultCssOptions } from "./css/beautifier.cp";
export { CssBeautifier, cssBeautify, defaultCssOptions } from "./css/beautifier.cp";

import { HtmlTokenizer } from "./html/tokenizer.cp";
export { HtmlTokenizer } from "./html/tokenizer.cp";

import { HtmlBeautifier, HtmlPrinter, TagStack, TagOpenParserToken, CustomBeautifierKind, htmlBeautify, defaultHtmlOptions } from "./html/beautifier.cp";
export { HtmlBeautifier, HtmlPrinter, TagStack, TagOpenParserToken, CustomBeautifierKind, htmlBeautify, defaultHtmlOptions } from "./html/beautifier.cp";

import {
    jsUnescape,
    UrlencodedUnpacker,
    JavascriptObfuscatorUnpacker,
    PackerUnpacker,
    MyObfuscateUnpacker,
    unpackAll,
} from "./unpackers/unpackers.cp";
export {
    jsUnescape,
    UrlencodedUnpacker,
    JavascriptObfuscatorUnpacker,
    PackerUnpacker,
    MyObfuscateUnpacker,
    unpackAll,
} from "./unpackers/unpackers.cp";

// Default beautify entry (JavaScript)
pub fn beautify(allocator: std.mem.Allocator, source_text: []const u8, options: JsOptions): ([]u8)! {
    return try jsBeautify(allocator, source_text, options);
}

// Short aliases matching npm js-beautify API
pub fn js(allocator: std.mem.Allocator, source_text: []const u8, options: JsOptions): ([]u8)! {
    return try jsBeautify(allocator, source_text, options);
}

pub fn css(allocator: std.mem.Allocator, source_text: []const u8, options: CssOptions): ([]u8)! {
    return try cssBeautify(allocator, source_text, options);
}

pub fn html(allocator: std.mem.Allocator, source_text: []const u8, options: HtmlOptions): ([]u8)! {
    return try htmlBeautify(allocator, source_text, options);
}

// Legacy aliases matching npm js-beautify API
pub fn js_beautify(allocator: std.mem.Allocator, source_text: []const u8, options: JsOptions): ([]u8)! {
    return try jsBeautify(allocator, source_text, options);
}

pub fn css_beautify(allocator: std.mem.Allocator, source_text: []const u8, options: CssOptions): ([]u8)! {
    return try cssBeautify(allocator, source_text, options);
}

pub fn html_beautify(allocator: std.mem.Allocator, source_text: []const u8, options: HtmlOptions): ([]u8)! {
    return try htmlBeautify(allocator, source_text, options);
}
