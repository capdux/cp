// Type definitions for CP

import { InputScanner } from "./core/input_scanner.cp";
import { Token, TokenType, TokenStream, DirectivesInfo, DirectivePair, NO_TOKEN } from "./core/token.cp";
import { BraceStyle, OperatorPosition, WrapAttributes, IndentScripts, TemplatingConfig, BaseOptions, JsOptions, CssOptions, HtmlOptions } from "./core/options.cp";
import { Output, OutputLine, IndentStringCache } from "./core/output.cp";
import { Directives, WhitespaceScanner, TemplatableReader } from "./core/directives.cp";
import { JsTokenizer, isPositionableOperator, isLineStarter, isReservedWord, unescapeJsString } from "./javascript/tokenizer.cp";
import { JsBeautifier, JsMode, JsFlags, jsBeautify, defaultJsOptions } from "./javascript/beautifier.cp";
import { CssBeautifier, cssBeautify, defaultCssOptions } from "./css/beautifier.cp";
import { HtmlTokenizer } from "./html/tokenizer.cp";
import { HtmlBeautifier, HtmlPrinter, TagStack, TagOpenParserToken, CustomBeautifierKind, htmlBeautify, defaultHtmlOptions } from "./html/beautifier.cp";
import { jsUnescape, UrlencodedUnpacker, JavascriptObfuscatorUnpacker, PackerUnpacker, MyObfuscateUnpacker, unpackAll } from "./unpackers/unpackers.cp";
export fn beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: JsOptions): ![]u8;
export fn js(allocator: std.mem.Allocator, source_text: &[]u8, options: JsOptions): ![]u8;
export fn css(allocator: std.mem.Allocator, source_text: &[]u8, options: CssOptions): ![]u8;
export fn html(allocator: std.mem.Allocator, source_text: &[]u8, options: HtmlOptions): ![]u8;
export fn js_beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: JsOptions): ![]u8;
export fn css_beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: CssOptions): ![]u8;
export fn html_beautify(allocator: std.mem.Allocator, source_text: &[]u8, options: HtmlOptions): ![]u8;
