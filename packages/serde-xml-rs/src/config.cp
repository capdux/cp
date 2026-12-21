// Configuration types: SerdeXml, EmitterConfig, ParserConfig, Namespaces (1:1 port of serde-xml-rs/src/config.rs)
const std = @import("std");

/// Special field key representing inner text content of an XML element (`#text`).
pub const TEXT: []const u8 = "#text";

/// Special field key representing mixed/choice element content (`#content`).
pub const CONTENT: []const u8 = "#content";

/// Prefix used to distinguish XML attributes from child elements in structured maps (`@attr`).
pub const ATTR_PREFIX: u8 = '@';

/// Empty prefix sentinel representing the default XML namespace (`xmlns="..."`).
pub const NS_NO_PREFIX: []const u8 = "";

/// Configuration for XML output generation (`EventWriter`).
pub struct EmitterConfig {
    /// Emit `<?xml version="1.0" encoding="UTF-8"?>` at the start of the document.
    write_document_declaration: bool = true,
    /// Pretty-print output with indentation and newlines.
    perform_indent: bool = false,
    /// Indentation unit per nesting level when `perform_indent` is true.
    indent_string: []const u8 = "  ",
    /// Line separator used when `perform_indent` is true.
    line_separator: []const u8 = "\n",
    /// Convert empty `<tag></tag>` into self-closing `<tag />` / `<tag/>`.
    normalize_empty_elements: bool = true,
    /// Convert CDATA sections into escaped character data.
    cdata_to_characters: bool = false,
    /// Keep element name stack for validation and automatic closing tags.
    keep_element_names_stack: bool = true,
    /// Insert a space before `/>` in self-closing elements (`<tag />` vs `<tag/>`).
    pad_self_closing: bool = true,
    /// XML version string emitted in the declaration.
    xml_version: []const u8 = "1.0",
    /// Encoding string emitted in the declaration.
    encoding: []const u8 = "UTF-8",

    pub static fn new(): EmitterConfig {
        return EmitterConfig {};
    }

    pub fn withDocumentDeclaration(enable: bool): EmitterConfig {
        let copy: EmitterConfig = _.*;
        copy.write_document_declaration = enable;
        return copy;
    }

    pub fn withPerformIndent(enable: bool): EmitterConfig {
        let copy: EmitterConfig = _.*;
        copy.perform_indent = enable;
        return copy;
    }

    pub fn withIndentString(indent: []const u8): EmitterConfig {
        let copy: EmitterConfig = _.*;
        copy.indent_string = indent;
        return copy;
    }

    pub fn withLineSeparator(sep: []const u8): EmitterConfig {
        let copy: EmitterConfig = _.*;
        copy.line_separator = sep;
        return copy;
    }

    pub fn withNormalizeEmptyElements(enable: bool): EmitterConfig {
        let copy: EmitterConfig = _.*;
        copy.normalize_empty_elements = enable;
        return copy;
    }

    pub fn withPadSelfClosing(enable: bool): EmitterConfig {
        let copy: EmitterConfig = _.*;
        copy.pad_self_closing = enable;
        return copy;
    }
}

/// Configuration for XML input parsing (`EventReader`).
pub struct ParserConfig {
    /// Trim leading and trailing whitespace from character events.
    trim_whitespace: bool = true,
    /// Emit whitespace-only text nodes as character events instead of discarding them.
    whitespace_to_characters: bool = true,
    /// Deliver `<![CDATA[...]]>` blocks as regular character events.
    cdata_to_characters: bool = true,
    /// Skip `<!-- ... -->` XML comments.
    ignore_comments: bool = true,
    /// Merge adjacent text / CDATA / entity segments into a single text event.
    coalesce_characters: bool = true,
    /// Ignore whitespace outside the root element.
    ignore_root_level_whitespace: bool = true,
    /// Maximum allowed element nesting depth.
    max_depth: usize = 256,

    pub static fn new(): ParserConfig {
        return ParserConfig {};
    }

    pub static fn serdeDefault(): ParserConfig {
        return ParserConfig {
            trim_whitespace: true,
            whitespace_to_characters: true,
            cdata_to_characters: true,
            ignore_comments: true,
            coalesce_characters: true,
            ignore_root_level_whitespace: true,
            max_depth: 256,
        };
    }

    pub fn withTrimWhitespace(enable: bool): ParserConfig {
        let copy: ParserConfig = _.*;
        copy.trim_whitespace = enable;
        return copy;
    }

    pub fn withWhitespaceToCharacters(enable: bool): ParserConfig {
        let copy: ParserConfig = _.*;
        copy.whitespace_to_characters = enable;
        return copy;
    }

    pub fn withCdataToCharacters(enable: bool): ParserConfig {
        let copy: ParserConfig = _.*;
        copy.cdata_to_characters = enable;
        return copy;
    }

    pub fn withIgnoreComments(enable: bool): ParserConfig {
        let copy: ParserConfig = _.*;
        copy.ignore_comments = enable;
        return copy;
    }

    pub fn withCoalesceCharacters(enable: bool): ParserConfig {
        let copy: ParserConfig = _.*;
        copy.coalesce_characters = enable;
        return copy;
    }

    pub fn withMaxDepth(depth: usize): ParserConfig {
        let copy: ParserConfig = _.*;
        copy.max_depth = depth;
        return copy;
    }
}

/// A single XML namespace binding (`xmlns` or `xmlns:prefix="uri"`).
pub struct NamespaceEntry {
    prefix: []u8,
    uri: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.prefix); }
        unsafe { alloc.free(_.uri); }
    }

    pub fn clone(alloc: std.mem.Allocator): !NamespaceEntry {
        const p = try unsafe { alloc.dupe(u8, _.prefix) };
        errdefer { unsafe { alloc.free(p); } }
        const u = try unsafe { alloc.dupe(u8, _.uri) };
        return NamespaceEntry { prefix: p, uri: u };
    }
}

/// Ordered map of XML namespace bindings (`prefix -> URI`), mirroring `serde_xml_rs::config::Namespaces`.
pub struct Namespaces {
    entries: std.ArrayList(NamespaceEntry) = .empty,

    pub static fn new(): Namespaces {
        return Namespaces { entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Namespaces {
        let out = Namespaces.new();
        errdefer out.deinit(alloc);
        for (entry of _.entries.items) {
            try out.entries.append(alloc, try entry.clone(alloc));
        }
        return out;
    }

    /// Bind the default namespace (`xmlns="uri"`).
    pub fn putDefault(*_, alloc: std.mem.Allocator, uri: []const u8): !void {
        return _.put(alloc, NS_NO_PREFIX, uri);
    }

    /// Bind a prefixed namespace (`xmlns:prefix="uri"`), replacing any existing binding for `prefix`.
    pub fn put(*_, alloc: std.mem.Allocator, prefix: []const u8, uri: []const u8): !void {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].prefix, prefix)) {
                const new_uri = try unsafe { alloc.dupe(u8, uri) };
                unsafe { alloc.free(_.entries.items[i].uri); }
                _.entries.items[i].uri = new_uri;
                return;
            }
        }
        const dup_prefix = try unsafe { alloc.dupe(u8, prefix) };
        errdefer { unsafe { alloc.free(dup_prefix); } }
        const dup_uri = try unsafe { alloc.dupe(u8, uri) };
        errdefer { unsafe { alloc.free(dup_uri); } }
        try _.entries.append(alloc, NamespaceEntry { prefix: dup_prefix, uri: dup_uri });
    }

    /// Look up a namespace URI by prefix (pass `NS_NO_PREFIX` for default namespace).
    pub fn get(prefix: []const u8): ([]const u8)? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.prefix, prefix)) {
                return entry.uri;
            }
        }
        return null;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn items(): []const NamespaceEntry {
        return _.entries.items;
    }
}

/// Top-level configuration handle for `serde-xml-rs` serialization and deserialization.
pub struct SerdeXml {
    emitter_cfg: EmitterConfig = EmitterConfig.new(),
    parser_cfg: ParserConfig = ParserConfig.serdeDefault(),
    namespaces: Namespaces = Namespaces.new(),
    overlapping_sequences: bool = false,

    pub static fn new(): SerdeXml {
        return SerdeXml {
            emitter_cfg: EmitterConfig.new(),
            parser_cfg: ParserConfig.serdeDefault(),
            namespaces: Namespaces.new(),
            overlapping_sequences: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.namespaces.deinit(alloc);
    }

    pub fn setEmitter(*_, cfg: EmitterConfig) {
        _.emitter_cfg = cfg;
    }

    pub fn setParser(*_, cfg: ParserConfig) {
        _.parser_cfg = cfg;
    }

    pub fn setDefaultNamespace(*_, alloc: std.mem.Allocator, uri: []const u8): !void {
        try _.namespaces.putDefault(alloc, uri);
    }

    pub fn setNamespace(*_, alloc: std.mem.Allocator, prefix: []const u8, uri: []const u8): !void {
        try _.namespaces.put(alloc, prefix, uri);
    }

    pub fn setOverlappingSequences(*_, enable: bool) {
        _.overlapping_sequences = enable;
    }
}
