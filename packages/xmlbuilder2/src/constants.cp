// Constants, options, XML 1.0 entity encoding/decoding, and validation helpers for xmlbuilder2@4.1.0.

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub err XmlBuilderError {
    InvalidXml,
    InvalidJson,
    InvalidYaml,
    InvalidName,
    InvalidNodeOperation,
    InvalidOptions,
    MissingRoot,
    WellFormedError,
    UnsupportedFormat,
    OutOfMemory,
}

pub const SerializeFormat = enum(u8) {
    Xml = 0,
    Json = 1,
    Yaml = 2,
    Object = 3,
    Map = 4,
};

pub struct ConvertKeys {
    att: []const u8 = "@",
    ins: []const u8 = "?",
    text: []const u8 = "#",
    cdata: []const u8 = "$",
    comment: []const u8 = "!",
}

pub struct DefaultNamespace {
    ele: ([]const u8)? = null,
    att: ([]const u8)? = null,
}

pub struct NamespaceAlias {
    alias: []const u8,
    uri: []const u8,
}

pub struct BuilderOptions {
    encoding: []const u8 = "UTF-8",
    version: []const u8 = "1.0",
    standalone: bool? = null,
    keep_null_nodes: bool = false,
    keep_null_attributes: bool = false,
    ignore_converters: bool = false,
    convert: ConvertKeys = ConvertKeys{},
    default_namespace: DefaultNamespace = DefaultNamespace{},
    namespace_alias: []const NamespaceAlias = &.{},
    no_double_encoding: bool = false,
    invalid_char_replacement: []const u8 = "",
    parser_well_formed: bool = false,
}

pub struct WriterOptions {
    format: SerializeFormat = SerializeFormat.Xml,
    headless: bool = false,
    pretty_print: bool = false,
    indent: []const u8 = "  ",
    newline: []const u8 = "\n",
    offset: usize = 0,
    width: usize = 0,
    allow_empty_tags: bool = false,
    indent_text_only_nodes: bool = false,
    space_before_slash: bool = false,
    no_double_encoding: bool = false,
    well_formed: bool = false,
    group: bool = true,
    verbose: bool = false,
    convert: ConvertKeys = ConvertKeys{},
}

pub struct CBWriterOptions {
    format: SerializeFormat = SerializeFormat.Xml,
    pretty_print: bool = false,
    indent: []const u8 = "  ",
    newline: []const u8 = "\n",
    offset: usize = 0,
    allow_empty_tags: bool = false,
    space_before_slash: bool = false,
    no_double_encoding: bool = false,
    keep_null_nodes: bool = false,
    keep_null_attributes: bool = false,
    convert: ConvertKeys = ConvertKeys{},
}

pub struct XmlDeclInfo {
    present: bool = false,
    version: []u8 = &.{},
    encoding: []u8 = &.{},
    standalone: bool? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.version.len > 0) unsafe { alloc.free(_.version); }
        if (_.encoding.len > 0) unsafe { alloc.free(_.encoding); }
        _.version = &.{};
        _.encoding = &.{};
    }
}

pub struct DocTypeInfo {
    name: []u8 = &.{},
    pub_id: []u8 = &.{},
    sys_id: []u8 = &.{},

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.pub_id.len > 0) unsafe { alloc.free(_.pub_id); }
        if (_.sys_id.len > 0) unsafe { alloc.free(_.sys_id); }
        _.name = &.{};
        _.pub_id = &.{};
        _.sys_id = &.{};
    }
}

pub fn validateBuilderOptions(opts: BuilderOptions): void ! XmlBuilderError {
    if (opts.convert.att.len == 0 or opts.convert.ins.len == 0 or
        opts.convert.text.len == 0 or opts.convert.cdata.len == 0 or
        opts.convert.comment.len == 0)
    {
        return XmlBuilderError.InvalidOptions;
    }
}

/// Checks if `s[pos..]` starts with an already-encoded XML entity (`&name;` or `&#123;` or `&#x1A;`).
fn startsWithXmlEntity(s: []const u8, pos: usize): bool {
    if (pos >= s.len or s[pos] != '&') return false;
    let i = pos + 1;
    if (i >= s.len) return false;
    if (s[i] == '#') {
        i += 1;
        if (i >= s.len) return false;
        if (s[i] == 'x' or s[i] == 'X') {
            i += 1;
            const dstart = i;
            while (i < s.len and ((s[i] >= '0' and s[i] <= '9') or (s[i] >= 'a' and s[i] <= 'f') or (s[i] >= 'A' and s[i] <= 'F'))) i += 1;
            return i > dstart and i < s.len and s[i] == ';';
        }
        const dstart = i;
        while (i < s.len and s[i] >= '0' and s[i] <= '9') i += 1;
        return i > dstart and i < s.len and s[i] == ';';
    }
    const nstart = i;
    while (i < s.len and ((s[i] >= 'a' and s[i] <= 'z') or (s[i] >= 'A' and s[i] <= 'Z'))) i += 1;
    return i > nstart and i < s.len and s[i] == ';';
}

/// Encodes XML text node values (`&`, `<`, `>`, `\r`) matching xmlbuilder2 `constants.js`.
pub fn encodeTextValue(alloc: std.mem.Allocator, input: []const u8, no_double_encoding: bool): ([]u8) ! XmlBuilderError {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (c == '&') {
            if (no_double_encoding and startsWithXmlEntity(input, i)) {
                out.appendByte('&') catch return XmlBuilderError.OutOfMemory;
            } else {
                out.appendSlice("&amp;") catch return XmlBuilderError.OutOfMemory;
            }
        } else if (c == '<') {
            out.appendSlice("&lt;") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '>') {
            out.appendSlice("&gt;") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("&#13;") catch return XmlBuilderError.OutOfMemory;
        } else {
            out.appendByte(c) catch return XmlBuilderError.OutOfMemory;
        }
        i += 1;
    }
    return out.toOwnedSlice() catch return XmlBuilderError.OutOfMemory;
}

/// Encodes XML attribute values (`&`, `<`, `>`, `"`, `\t`, `\n`, `\r`) matching xmlbuilder2 `constants.js`.
pub fn encodeAttributeValue(alloc: std.mem.Allocator, input: []const u8, no_double_encoding: bool): ([]u8) ! XmlBuilderError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (c == '&') {
            if (no_double_encoding and startsWithXmlEntity(input, i)) {
                out.append(alloc, '&') catch return XmlBuilderError.OutOfMemory;
            } else {
                out.appendSlice(alloc, "&amp;") catch return XmlBuilderError.OutOfMemory;
            }
        } else if (c == '<') {
            out.appendSlice(alloc, "&lt;") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '>') {
            out.appendSlice(alloc, "&gt;") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '"') {
            out.appendSlice(alloc, "&quot;") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "&#9;") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "&#10;") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "&#13;") catch return XmlBuilderError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return XmlBuilderError.OutOfMemory;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
}

/// Decodes the 5 XML 1.0 predefined entities and decimal/hex numeric character references.
pub fn decodeXmlEntities(alloc: std.mem.Allocator, input: []const u8): ([]u8) ! XmlBuilderError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '&') {
            if (semi := std.mem.indexOfScalarPos(u8, input, i + 1, ';')) {
                const body = input[i + 1 .. semi];
                if (std.mem.eql(u8, body, "amp")) {
                    out.append(alloc, '&') catch return XmlBuilderError.OutOfMemory;
                    i = semi + 1;
                    continue;
                }
                if (std.mem.eql(u8, body, "lt")) {
                    out.append(alloc, '<') catch return XmlBuilderError.OutOfMemory;
                    i = semi + 1;
                    continue;
                }
                if (std.mem.eql(u8, body, "gt")) {
                    out.append(alloc, '>') catch return XmlBuilderError.OutOfMemory;
                    i = semi + 1;
                    continue;
                }
                if (std.mem.eql(u8, body, "apos")) {
                    out.append(alloc, '\'') catch return XmlBuilderError.OutOfMemory;
                    i = semi + 1;
                    continue;
                }
                if (std.mem.eql(u8, body, "quot")) {
                    out.append(alloc, '"') catch return XmlBuilderError.OutOfMemory;
                    i = semi + 1;
                    continue;
                }
                if (body.len >= 2 and body[0] == '#') {
                    const cp_opt = parseNumericEntity(body[1..]);
                    if (cp := cp_opt) {
                        let utf8_buf: [4]u8 = undefined;
                        const n = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
                        if (n > 0) {
                            out.appendSlice(alloc, utf8_buf[0..n]) catch return XmlBuilderError.OutOfMemory;
                            i = semi + 1;
                            continue;
                        }
                    }
                }
            }
        }
        out.append(alloc, input[i]) catch return XmlBuilderError.OutOfMemory;
        i += 1;
    }
    return out.toOwnedSlice(alloc) catch return XmlBuilderError.OutOfMemory;
}

fn parseNumericEntity(s: []const u8): u21? {
    if (s.len == 0) return null;
    let val: u32 = 0;
    if (s[0] == 'x' or s[0] == 'X') {
        if (s.len < 2) return null;
        let i: usize = 1;
        while (i < s.len) {
            const c = s[i];
            const d: u32 = if (c >= '0' and c <= '9') @as(u32, c - '0')
                else if (c >= 'a' and c <= 'f') @as(u32, c - 'a' + 10)
                else if (c >= 'A' and c <= 'F') @as(u32, c - 'A' + 10)
                else return null;
            val = val * 16 + d;
            if (val > 0x10FFFF) return null;
            i += 1;
        }
    } else {
        let i: usize = 0;
        while (i < s.len) {
            const c = s[i];
            if (c < '0' or c > '9') return null;
            val = val * 10 + @as(u32, c - '0');
            if (val > 0x10FFFF) return null;
            i += 1;
        }
    }
    return @intCast(val);
}

pub fn isXmlNameStart(c: u8): bool {
    return (c >= 'A' and c <= 'Z') or (c >= 'a' and c <= 'z') or c == '_' or c == ':' or c >= 0x80;
}

pub fn isXmlNameChar(c: u8): bool {
    return isXmlNameStart(c) or (c >= '0' and c <= '9') or c == '-' or c == '.';
}

pub fn isValidXmlName(name: []const u8): bool {
    if (name.len == 0 or !isXmlNameStart(name[0])) return false;
    let i: usize = 1;
    while (i < name.len) {
        if (!isXmlNameChar(name[i])) return false;
        i += 1;
    }
    return true;
}

pub fn isAsciiSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\n' or c == '\r';
}

pub fn trimSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end and isAsciiSpace(s[start])) start += 1;
    while (end > start and isAsciiSpace(s[end - 1])) end -= 1;
    return s[start..end];
}

pub fn appendJsonEscaped(alloc: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8): void ! XmlBuilderError {
    out.append(alloc, '"') catch return XmlBuilderError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') {
            out.appendSlice(alloc, "\\\"") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice(alloc, "\\\\") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice(alloc, "\\r") catch return XmlBuilderError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice(alloc, "\\t") catch return XmlBuilderError.OutOfMemory;
        } else if (c == 0x08) {
            out.appendSlice(alloc, "\\b") catch return XmlBuilderError.OutOfMemory;
        } else if (c == 0x0C) {
            out.appendSlice(alloc, "\\f") catch return XmlBuilderError.OutOfMemory;
        } else if (c < 0x20) {
            const hex = "0123456789abcdef";
            out.appendSlice(alloc, "\\u00") catch return XmlBuilderError.OutOfMemory;
            out.append(alloc, hex[(c >> 4) & 0xF]) catch return XmlBuilderError.OutOfMemory;
            out.append(alloc, hex[c & 0xF]) catch return XmlBuilderError.OutOfMemory;
        } else {
            out.append(alloc, c) catch return XmlBuilderError.OutOfMemory;
        }
        i += 1;
    }
    out.append(alloc, '"') catch return XmlBuilderError.OutOfMemory;
}
