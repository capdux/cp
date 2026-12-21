// Source: npm/youch@4.1.1 (https://github.com/poppinss/youch, MIT) | Upstream LOC: 803 -> CP LOC: 922 (114.8%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    ErrorParser, ErrorInput, ParsedError, StackFrame, FrameType, FileType, Chunk,
    SourceFile, SourceContent, YouchParserOptions, SourceLoaderFn, ParserFn, TransformerFn,
} from "../../youch-core/src/index.cp";
export {
    ErrorParser, ErrorInput, ParsedError, StackFrame, FrameType, FileType, Chunk,
    SourceFile, SourceContent, YouchParserOptions, SourceLoaderFn, ParserFn, TransformerFn,
} from "../../youch-core/src/index.cp";
import {
    BaseComponent, htmlEscape, htmlAttributeEscape, stripAnsi, stripHtmlTags, wordWrap,
    WordWrapOptions, buildEditorHref, detectLanguage, parseCookieHeader, CookiePair,
    relativeFileName, Metadata, MetadataGroup, MetadataSection, MetadataRow, RenderProps,
    renderLayoutHTML, renderHeaderHTML, renderErrorInfoHTML, renderErrorInfoANSI,
    renderErrorStackHTML, renderErrorStackANSI, renderStackSourceHTML, renderStackSourceANSI,
    renderErrorCauseHTML, renderErrorCauseANSI, renderErrorMetadataHTML,
    buildErrorWithStacktrace, getFirstExpandedFrameIndex,
} from "./templates.cp";
export {
    BaseComponent, htmlEscape, htmlAttributeEscape, stripAnsi, stripHtmlTags, wordWrap,
    WordWrapOptions, buildEditorHref, detectLanguage, parseCookieHeader, CookiePair,
    relativeFileName, Metadata, MetadataGroup, MetadataSection, MetadataRow, RenderProps,
    renderLayoutHTML, renderHeaderHTML, renderErrorInfoHTML, renderErrorInfoANSI,
    renderErrorStackHTML, renderErrorStackANSI, renderStackSourceHTML, renderStackSourceANSI,
    renderErrorCauseHTML, renderErrorCauseANSI, renderErrorMetadataHTML,
    buildErrorWithStacktrace, getFirstExpandedFrameIndex,
} from "./templates.cp";

pub const DEFAULT_GLOBAL_STYLES: []const u8 = "body{font-family:system-ui,sans-serif;margin:0;padding:1.5rem;background:#fafafa;color:#18181b}.card{background:#fff;border:1px solid #e4e4e7;border-radius:8px;margin-bottom:1rem;padding:1rem}";
pub const DEFAULT_GLOBAL_SCRIPT: []const u8 = "function copyErrorMessage(btn){if(navigator.clipboard){navigator.clipboard.writeText(btn.dataset.errorText||'')}}";

pub struct StyleBucket { pub name: []const u8, pub content: []const u8 }

pub struct AssetTags {
    pub styles: []u8,
    pub scripts: []u8,
    pub global_script: []u8,
}

pub struct Templates {
    pub dev_mode: bool = false,
    pub styles: std.ArrayList(StyleBucket) = .empty,
    pub scripts: std.ArrayList(StyleBucket) = .empty,
    pub injected_styles: std.ArrayList(u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator, dev_mode: bool): !Templates {
        let t = Templates{ dev_mode: dev_mode, styles: .empty, scripts: .empty, injected_styles: .empty };
        try t.styles.append(allocator, StyleBucket{ name: "global", content: DEFAULT_GLOBAL_STYLES });
        try t.scripts.append(allocator, StyleBucket{ name: "global", content: DEFAULT_GLOBAL_SCRIPT });
        return t;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.styles.deinit(allocator);
        _.scripts.deinit(allocator);
        _.injected_styles.deinit(allocator);
    }

    pub fn injectStyles(*_, allocator: std.mem.Allocator, css_fragment: []const u8): !void {
        try _.injected_styles.append(allocator, '\n');
        try _.injected_styles.appendSlice(allocator, css_fragment);
    }

    static fn appendNonce(allocator: std.mem.Allocator, buf: *std.ArrayList(u8), csp_nonce: ([]const u8)?): !void {
        if (nonce := csp_nonce) {
            try buf.appendSlice(allocator, " nonce=\"");
            try buf.appendSlice(allocator, nonce);
            try buf.append(allocator, '"');
        }
    }

    fn buildAssetTags(allocator: std.mem.Allocator, csp_nonce: ([]const u8)?): !AssetTags {
        let styles_out: std.ArrayList(u8) = .empty;
        errdefer styles_out.deinit(allocator);
        let scripts_out = OwnedBytes.init(allocator);
        let global_out = OwnedBytes.init(allocator);

        for (i of 0.._.styles.items.len) {
            if (i > 0) try styles_out.append(allocator, '\n');
            try styles_out.appendSlice(allocator, "<style id=\"");
            try styles_out.appendSlice(allocator, _.styles.items[i].name);
            try styles_out.appendSlice(allocator, "-styles\"");
            try Templates.appendNonce(allocator, &styles_out, csp_nonce);
            try styles_out.append(allocator, '>');
            try styles_out.appendSlice(allocator, _.styles.items[i].content);
            try styles_out.appendSlice(allocator, "</style>");
        }
        if (_.injected_styles.items.len > 0) {
            try styles_out.appendSlice(allocator, "\n<style id=\"injected-styles\"");
            try Templates.appendNonce(allocator, &styles_out, csp_nonce);
            try styles_out.append(allocator, '>');
            try styles_out.appendSlice(allocator, _.injected_styles.items);
            try styles_out.appendSlice(allocator, "</style>");
        }
        for (i of 0.._.scripts.items.len) {
            let tag: std.ArrayList(u8) = .empty;
            defer tag.deinit(allocator);
            try tag.appendSlice(allocator, "<script id=\"");
            try tag.appendSlice(allocator, _.scripts.items[i].name);
            try tag.appendSlice(allocator, "-script\"");
            try Templates.appendNonce(allocator, &tag, csp_nonce);
            try tag.append(allocator, '>');
            try tag.appendSlice(allocator, _.scripts.items[i].content);
            try tag.appendSlice(allocator, "</script>");
            if (std.mem.eql(u8, _.scripts.items[i].name, "global")) try global_out.appendSlice(tag.items);
            if (i > 0) try scripts_out.appendByte('\n');
            try scripts_out.appendSlice(tag.items);
        }
        return AssetTags{
            styles: try styles_out.toOwnedSlice(allocator),
            scripts: try scripts_out.toOwnedSlice(),
            global_script: try global_out.toOwnedSlice(),
        };
    }

    pub fn toHTML(*_, allocator: std.mem.Allocator, err: *const ParsedError, metadata: *const Metadata, props: RenderProps): ![]u8 {
        const h = try renderHeaderHTML(allocator); defer unsafe { allocator.free(h); }
        const info = try renderErrorInfoHTML(allocator, err, props); defer unsafe { allocator.free(info); }
        const stack = try renderErrorStackHTML(allocator, err, props); defer unsafe { allocator.free(stack); }
        const cause = try renderErrorCauseHTML(allocator, err); defer unsafe { allocator.free(cause); }
        const meta = try renderErrorMetadataHTML(allocator, metadata); defer unsafe { allocator.free(meta); }
        let body = OwnedBytes.init(allocator); defer body.deinit();
        try body.appendSlice(h);
        try body.appendSlice(info);
        try body.appendSlice(stack);
        try body.appendSlice(cause);
        try body.appendSlice(meta);
        const layout = try renderLayoutHTML(allocator, props.title, body.items); defer unsafe { allocator.free(layout); }
        const assets = try _.buildAssetTags(allocator, props.csp_nonce);
        defer { unsafe { allocator.free(assets.styles); } unsafe { allocator.free(assets.scripts); } unsafe { allocator.free(assets.global_script); } }
        const r1 = try replaceOnce(allocator, layout, "<!-- STYLES -->", assets.styles); defer unsafe { allocator.free(r1); }
        const r2 = try replaceOnce(allocator, r1, "<!-- SCRIPTS -->", assets.scripts); defer unsafe { allocator.free(r2); }
        return try replaceOnce(allocator, r2, "<!-- GLOBAL SCRIPT -->", assets.global_script);
    }

    pub static fn toANSI(allocator: std.mem.Allocator, err: *const ParsedError, props: RenderProps): ![]u8 {
        const info = try renderErrorInfoANSI(allocator, err, props); defer unsafe { allocator.free(info); }
        const stack = try renderErrorStackANSI(allocator, err, props); defer unsafe { allocator.free(stack); }
        const cause = try renderErrorCauseANSI(allocator, err); defer unsafe { allocator.free(cause); }
        let body = OwnedBytes.init(allocator); errdefer body.deinit();
        try body.appendByte('\n');
        try body.appendSlice(info);
        try body.appendSlice(stack);
        try body.appendSlice(cause);
        try body.appendByte('\n');
        return try body.toOwnedSlice();
    }
}

fn replaceOnce(allocator: std.mem.Allocator, haystack: []const u8, needle: []const u8, replacement: []const u8): ![]u8 {
    if (idx := std.mem.indexOf(u8, haystack, needle)) {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(haystack[0..idx]);
        try out.appendSlice(replacement);
        try out.appendSlice(haystack[idx + needle.len ..]);
        return try out.toOwnedSlice();
    }
    return try unsafe { allocator.dupe(u8, haystack) };
}

pub struct HeaderEntry { pub key: []const u8, pub value: []const u8 }
pub struct RequestInfo {
    pub url: ([]const u8)? = null,
    pub method: ([]const u8)? = null,
    pub headers: []const HeaderEntry = &.{},
}
pub struct YouchOptions {
    pub title: []const u8 = "An error has occurred",
    pub ide: []const u8 = "vscode",
    pub cwd: []const u8 = "",
    pub csp_nonce: ([]const u8)? = null,
    pub offset: usize = 0,
    pub terminal_width: usize = 80,
    pub display_raw: bool = false,
    pub request: RequestInfo? = null,
}

pub struct Youch {
    pub templates: Templates,
    pub metadata: Metadata,
    pub source_loader: SourceLoaderFn? = null,
    pub parsers: std.ArrayList(ParserFn) = .empty,
    pub transformers: std.ArrayList(TransformerFn) = .empty,
    pub owned_strings: std.ArrayList([]u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator): !Youch {
        return Youch{
            templates: try Templates.init(allocator, false),
            metadata: Metadata.init(),
            source_loader: null,
            parsers: .empty,
            transformers: .empty,
            owned_strings: .empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.templates.deinit(allocator);
        _.metadata.deinit(allocator);
        _.parsers.deinit(allocator);
        _.transformers.deinit(allocator);
        for (s of _.owned_strings.items) unsafe { allocator.free(s); }
        _.owned_strings.deinit(allocator);
    }

    pub fn defineSourceLoader(*_, loader: SourceLoaderFn) { _.source_loader = loader; }
    pub fn useParser(*_, allocator: std.mem.Allocator, parser: ParserFn): !void { try _.parsers.append(allocator, parser); }
    pub fn useTransformer(*_, allocator: std.mem.Allocator, transformer: TransformerFn): !void { try _.transformers.append(allocator, transformer); }

    fn createErrorParser(allocator: std.mem.Allocator, offset: usize): !ErrorParser {
        let ep = ErrorParser.init(allocator, YouchParserOptions{ offset: offset });
        if (loader := _.source_loader) ep.defineSourceLoader(loader);
        for (p of _.parsers.items) try ep.useParser(allocator, p);
        for (t of _.transformers.items) try ep.useTransformer(allocator, t);
        return ep;
    }

    fn defineRequestMetadata(*_, allocator: std.mem.Allocator, req: RequestInfo): !void {
        if (url := req.url) try _.metadata.addRow(allocator, "Request", "url", MetadataRow{ key: "URL", value: url });
        if (method := req.method) try _.metadata.addRow(allocator, "Request", "method", MetadataRow{ key: "Method", value: method });
        for (h of req.headers) {
            if (std.ascii.eqlIgnoreCase(h.key, "cookie")) {
                const cookies = try parseCookieHeader(allocator, h.value);
                defer { unsafe { allocator.free(cookies); } }
                let fmt = OwnedBytes.init(allocator);
                try fmt.appendByte('{');
                for (i of 0..cookies.len) {
                    if (i > 0) try fmt.appendSlice(", ");
                    try fmt.appendSlice(cookies[i].name);
                    try fmt.appendSlice(": ");
                    try fmt.appendSlice(cookies[i].value);
                }
                try fmt.appendByte('}');
                const owned = try fmt.toOwnedSlice();
                try _.owned_strings.append(allocator, owned);
                try _.metadata.addRow(allocator, "Request", "headers", MetadataRow{ key: h.key, value: owned, dump: true });
            } else {
                try _.metadata.addRow(allocator, "Request", "headers", MetadataRow{ key: h.key, value: h.value });
            }
        }
    }

    pub fn toJSON(allocator: std.mem.Allocator, input: ErrorInput, options: YouchOptions): !ParsedError {
        let ep = try _.createErrorParser(allocator, options.offset);
        defer ep.deinit(allocator);
        return try ep.parse(allocator, input);
    }

    pub fn toHTML(*_, allocator: std.mem.Allocator, input: ErrorInput, options: YouchOptions): ![]u8 {
        if (req := options.request) try _.defineRequestMetadata(allocator, req);
        let ep = try _.createErrorParser(allocator, options.offset);
        defer ep.deinit(allocator);
        let parsed = try ep.parse(allocator, input);
        defer parsed.deinit(allocator);
        return try _.templates.toHTML(allocator, &parsed, &_.metadata, RenderProps{
            title: options.title, ide: options.ide, cwd: options.cwd,
            csp_nonce: options.csp_nonce, terminal_width: options.terminal_width, display_raw: options.display_raw,
        });
    }

    pub fn toANSI(allocator: std.mem.Allocator, input: ErrorInput, options: YouchOptions): ![]u8 {
        let ep = try _.createErrorParser(allocator, options.offset);
        defer ep.deinit(allocator);
        let parsed = try ep.parse(allocator, input);
        defer parsed.deinit(allocator);
        return try Templates.toANSI(allocator, &parsed, RenderProps{
            title: "", ide: options.ide, cwd: options.cwd,
            terminal_width: options.terminal_width, display_raw: options.display_raw,
        });
    }
}
