// Type definitions for CP

import { isAny, isCc, isP, isZ } from "../../uc.micro/src/index.cp";
import { isDigit, isAlpha, isHexDigit, eqIgnoreCase } from "cap:ascii";
export class LinkifyOptions {
    fuzzy_link: bool,
    fuzzy_email: bool,
    fuzzy_ip: bool,
    triple_dash: bool,
    url_auth: bool,
    max_length: usize,
}

export class Match {
    schema: &[]u8,
    index: usize,
    last_index: usize,
    raw: &[]u8,
    text: &[]u8,
    url: &[]u8,
    owned_url: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum SchemaKind {
    web,
    relative_proto,
    mailto,
    custom
}

export class SchemaEntry {
    name: &[]u8,
    kind: SchemaKind,
    enabled: bool,
    custom_validate: ((&[]u8, usize) => usize)?,
}

export class Utf8Char {
    cp: u21,
    len: usize,
}

export fn decodeUtf8At(s: &[]u8, pos: usize): Utf8Char;
export fn prevUtf8Char(s: &[]u8, pos: usize): Utf8Char;
export fn isZCc(cp: u21): bool;
export fn isZPCc(cp: u21): bool;
export fn isTextSep(cp: u21): bool;
export fn isPseudoLetter(cp: u21): bool;
export fn isMailChar(c: u8): bool;
export fn scanIpv4(s: &[]u8, start: usize): usize;
export fn scanIpv6Bracketed(s: &[]u8, start: usize, mail_prefix: bool): usize;
export fn scanAuth(s: &[]u8, start: usize): usize;
export fn scanPort(s: &[]u8, start: usize): usize;
export fn scanDomainLabel(s: &[]u8, start: usize): usize;
export fn checkHostTerminator(s: &[]u8, pos: usize, triple_dash: bool): bool;
export fn scanDomainHost(s: &[]u8, start: usize, min_dots: usize, max_dots: usize): struct { len: usize, last_label: []const u8 };
export fn scanNestedPair(s: &[]u8, start: usize, open: u8, close: u8, depth: usize): usize;
export fn scanPath(s: &[]u8, start: usize, max_len: usize, triple_dash: bool): usize;
export fn scanMailName(s: &[]u8, start: usize): usize;
export fn unpackDefaultTlds(alloc: std.mem.Allocator): ![][]u8;
export class LinkifyIt {
    alloc: std.mem.Allocator,
    opts: LinkifyOptions,
    tld_list: std.ArrayList([]u8),
    schemas: std.ArrayList(SchemaEntry),
    fn init(alloc: std.mem.Allocator, opts: LinkifyOptions): !LinkifyIt;
    fn deinit(_: auto);
    fn set(_: auto, opts: LinkifyOptions);
    fn tlds(_: auto, list: &[]&[]u8, keep_old: bool): !void;
    fn add(_: auto, schema: &[]u8, validator: ((&[]u8, usize) => usize)?): !void;
    fn disable(_: auto, schema: &[]u8);
    fn isKnownTld(label: &[]u8): bool;
    fn isSchemaEnabled(name: &[]u8): bool;
    fn validateWeb(text: &[]u8, pos: usize): usize;
    fn validateRelativeProto(text: &[]u8, pos: usize): usize;
    fn validateMailto(text: &[]u8, pos: usize): usize;
    fn testSchemaAt(text: &[]u8, schema: &[]u8, pos: usize): usize;
    fn matchSchemaAt(text: &[]u8, pos: usize): struct { found: bool, schema: []const u8, end: usize };
    fn matchFuzzyEmailAt(text: &[]u8, pos: usize): usize;
    fn matchFuzzyLinkAt(text: &[]u8, pos: usize): usize;
    fn normalize(alloc: std.mem.Allocator, m: &mut Match): !void;
    fn testText(text: &[]u8): bool;
    fn matchAtStart(alloc: std.mem.Allocator, text: &[]u8): !Match?;
    fn matchText(alloc: std.mem.Allocator, text: &[]u8): !([]Match)?;
}

export fn linkifyit(alloc: std.mem.Allocator, opts: LinkifyOptions): !LinkifyIt;
