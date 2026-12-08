// Type definitions for CP

import { ErrorParser, ErrorInput, ParsedError, StackFrame, FrameType, FileType, Chunk, SourceFile, SourceContent, YouchParserOptions, SourceLoaderFn, ParserFn, TransformerFn } from "../../youch-core/src/index.cp";
import { BaseComponent, htmlEscape, htmlAttributeEscape, stripAnsi, stripHtmlTags, wordWrap, WordWrapOptions, buildEditorHref, detectLanguage, parseCookieHeader, CookiePair, relativeFileName, Metadata, MetadataGroup, MetadataSection, MetadataRow, RenderProps, renderLayoutHTML, renderHeaderHTML, renderErrorInfoHTML, renderErrorInfoANSI, renderErrorStackHTML, renderErrorStackANSI, renderStackSourceHTML, renderStackSourceANSI, renderErrorCauseHTML, renderErrorCauseANSI, renderErrorMetadataHTML, buildErrorWithStacktrace, getFirstExpandedFrameIndex } from "./templates.cp";
export class StyleBucket {
    name: &[]u8,
    content: &[]u8,
}

export class AssetTags {
    styles: []u8,
    scripts: []u8,
    global_script: []u8,
}

export class Templates {
    dev_mode: bool,
    styles: std.ArrayList(StyleBucket),
    scripts: std.ArrayList(StyleBucket),
    injected_styles: std.ArrayList(u8),
    fn init(allocator: std.mem.Allocator, dev_mode: bool): !Templates;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn injectStyles(_: auto, allocator: std.mem.Allocator, css_fragment: &[]u8): !void;
    fn appendNonce(allocator: std.mem.Allocator, buf: &mut std.ArrayList(u8), csp_nonce: (&[]u8)?): !void;
    fn buildAssetTags(allocator: std.mem.Allocator, csp_nonce: (&[]u8)?): !AssetTags;
    fn toHTML(_: auto, allocator: std.mem.Allocator, err: &ParsedError, metadata: &Metadata, props: RenderProps): ![]u8;
    fn toANSI(allocator: std.mem.Allocator, err: &ParsedError, props: RenderProps): ![]u8;
}

export fn replaceOnce(allocator: std.mem.Allocator, haystack: &[]u8, needle: &[]u8, replacement: &[]u8): ![]u8;
export class HeaderEntry {
    key: &[]u8,
    value: &[]u8,
}

export class RequestInfo {
    url: (&[]u8)?,
    method: (&[]u8)?,
    headers: &[]HeaderEntry,
}

export class YouchOptions {
    title: &[]u8,
    ide: &[]u8,
    cwd: &[]u8,
    csp_nonce: (&[]u8)?,
    offset: usize,
    terminal_width: usize,
    display_raw: bool,
    request: RequestInfo?,
}

export class Youch {
    templates: Templates,
    metadata: Metadata,
    source_loader: SourceLoaderFn?,
    parsers: std.ArrayList(ParserFn),
    transformers: std.ArrayList(TransformerFn),
    owned_strings: std.ArrayList([]u8),
    fn init(allocator: std.mem.Allocator): !Youch;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn defineSourceLoader(_: auto, loader: SourceLoaderFn);
    fn useParser(_: auto, allocator: std.mem.Allocator, parser: ParserFn): !void;
    fn useTransformer(_: auto, allocator: std.mem.Allocator, transformer: TransformerFn): !void;
    fn createErrorParser(allocator: std.mem.Allocator, offset: usize): !ErrorParser;
    fn defineRequestMetadata(_: auto, allocator: std.mem.Allocator, req: RequestInfo): !void;
    fn toJSON(allocator: std.mem.Allocator, input: ErrorInput, options: YouchOptions): !ParsedError;
    fn toHTML(_: auto, allocator: std.mem.Allocator, input: ErrorInput, options: YouchOptions): ![]u8;
    fn toANSI(allocator: std.mem.Allocator, input: ErrorInput, options: YouchOptions): ![]u8;
}

