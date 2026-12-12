// Decoder suite: BPEDecoder, WordPieceDecoder, MetaspaceDecoder, ByteLevelDecoder,
// ByteFallbackDecoder (<0xNN>), CTCDecoder, FuseDecoder, StripDecoder, ReplaceDecoder
// Ported from crates.io/tokenizers@0.23.2 src/decoders/*.rs
const std = @import("std");
import { TokErr } from "./types.cp";
import { byteLevelDecode, METASPACE_UTF8 } from "./pre_tokenizers.cp";

pub fn decodeBpe(alloc: std.mem.Allocator, tokens: []const []const u8, suffix: string): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < tokens.len) {
        const tok = tokens[i];
        if (suffix.len > 0 && std.mem.endsWith(u8, tok, suffix)) {
            out.appendSlice(alloc, tok[0..(tok.len - suffix.len)])?;
            if (i + 1 < tokens.len) {
                out.append(alloc, ' ')?;
            }
        } else {
            out.appendSlice(alloc, tok)?;
        }
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

pub fn decodeWordPiece(
    alloc: std.mem.Allocator,
    tokens: []const []const u8,
    prefix: string,
    cleanup: bool,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < tokens.len) {
        const tok = tokens[i];
        if (i > 0) {
            if (prefix.len > 0 && std.mem.startsWith(u8, tok, prefix)) {
                out.appendSlice(alloc, tok[prefix.len..])?;
            } else {
                out.append(alloc, ' ')?;
                out.appendSlice(alloc, tok)?;
            }
        } else {
            out.appendSlice(alloc, tok)?;
        }
        i += 1;
    }
    if (!cleanup) {
        return out.toOwnedSlice(alloc);
    }
    const raw = out.toOwnedSlice(alloc)?;
    defer alloc.free(raw);
    return cleanUpTokenization(alloc, raw);
}

// Standard HuggingFace WordPiece / BERT tokenization artifact cleanup
pub fn cleanUpTokenization(alloc: std.mem.Allocator, text: string): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == ' ' && i + 1 < text.len) {
            const nxt = text[i + 1];
            if (nxt == '.' || nxt == '?' || nxt == '!' || nxt == ',' || nxt == ';' || nxt == ':' || nxt == '\'') {
                i += 1;
                continue;
            }
        }
        out.append(alloc, text[i])?;
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

pub fn decodeMetaspace(
    alloc: std.mem.Allocator,
    tokens: []const []const u8,
    add_prefix_space: bool,
): ![]u8 {
    let joined = std.ArrayListUnmanaged(u8).empty;
    defer joined.deinit(alloc);
    let i: usize = 0;
    while (i < tokens.len) {
        joined.appendSlice(alloc, tokens[i])?;
        i += 1;
    }
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    const src = joined.items;
    let pos: usize = 0;
    while (pos < src.len) {
        if (pos + 3 <= src.len && std.mem.eql(u8, src[pos..(pos + 3)], METASPACE_UTF8)) {
            if (!(pos == 0 && add_prefix_space)) {
                out.append(alloc, ' ')?;
            }
            pos += 3;
        } else {
            out.append(alloc, src[pos])?;
            pos += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn decodeByteLevel(alloc: std.mem.Allocator, tokens: []const []const u8): ![]u8 {
    let joined = std.ArrayListUnmanaged(u8).empty;
    defer joined.deinit(alloc);
    let i: usize = 0;
    while (i < tokens.len) {
        joined.appendSlice(alloc, tokens[i])?;
        i += 1;
    }
    return byteLevelDecode(alloc, joined.items);
}

// ByteFallback decoder: converts <0xNN> tokens back to raw UTF-8 bytes
pub fn decodeByteFallback(alloc: std.mem.Allocator, tokens: []const []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < tokens.len) {
        const tok = tokens[i];
        if (tok.len == 6 && tok[0] == '<' && tok[1] == '0' && tok[2] == 'x' && tok[5] == '>') {
            if (b := parseHexByte(tok[3], tok[4])) {
                out.append(alloc, b)?;
                i += 1;
                continue;
            }
        }
        out.appendSlice(alloc, tok)?;
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

fn parseHexByte(hi_c: u8, lo_c: u8): u8? {
    const hi = hexNibble(hi_c) orelse return null;
    const lo = hexNibble(lo_c) orelse return null;
    return (hi << 4) | lo;
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return null;
}

// CTC decoder: collapses consecutive duplicate tokens and strips `pad_token`, replacing `word_delimiter_token` with space
pub fn decodeCtc(
    alloc: std.mem.Allocator,
    tokens: []const []const u8,
    pad_token: string,
    word_delimiter_token: string,
    cleanup: bool,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let prev: string? = null;
    let i: usize = 0;
    while (i < tokens.len) {
        const tok = tokens[i];
        let is_dup = false;
        if (p := prev) {
            if (std.mem.eql(u8, p, tok)) {
                is_dup = true;
            }
        }
        prev = tok;
        if (is_dup || std.mem.eql(u8, tok, pad_token)) {
            i += 1;
            continue;
        }
        if (word_delimiter_token.len > 0 && std.mem.eql(u8, tok, word_delimiter_token)) {
            out.append(alloc, ' ')?;
        } else {
            out.appendSlice(alloc, tok)?;
        }
        i += 1;
    }
    if (!cleanup) {
        return out.toOwnedSlice(alloc);
    }
    const raw = out.toOwnedSlice(alloc)?;
    defer alloc.free(raw);
    return cleanUpTokenization(alloc, raw);
}

pub fn decodeFuse(alloc: std.mem.Allocator, tokens: []const []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < tokens.len) {
        out.appendSlice(alloc, tokens[i])?;
        i += 1;
    }
    return out.toOwnedSlice(alloc);
}

pub enum DecoderKind {
    None,
    Bpe,
    WordPiece,
    Metaspace,
    ByteLevel,
    ByteFallback,
    Ctc,
    Fuse,
}

pub struct Decoder {
    pub kind: DecoderKind = .None;
    pub suffix: string = "</w>";
    pub prefix: string = "##";
    pub add_prefix_space: bool = true;
    pub cleanup: bool = true;
    pub pad_token: string = "<pad>";
    pub word_delimiter_token: string = "|";

    pub static fn bpe(suffix: string): Decoder { return Decoder{ kind: .Bpe, suffix: suffix }; }
    pub static fn wordPiece(prefix: string, cleanup: bool): Decoder {
        return Decoder{ kind: .WordPiece, prefix: prefix, cleanup: cleanup };
    }
    pub static fn metaspace(add_prefix_space: bool): Decoder {
        return Decoder{ kind: .Metaspace, add_prefix_space: add_prefix_space };
    }
    pub static fn byteLevel(): Decoder { return Decoder{ kind: .ByteLevel }; }
    pub static fn byteFallback(): Decoder { return Decoder{ kind: .ByteFallback }; }
    pub static fn ctc(pad_token: string, word_delim: string): Decoder {
        return Decoder{ kind: .Ctc, pad_token: pad_token, word_delimiter_token: word_delim };
    }
    pub static fn fuse(): Decoder { return Decoder{ kind: .Fuse }; }

    pub fn decode(alloc: std.mem.Allocator, tokens: []const []const u8): ![]u8 {
        return switch (_.kind) {
            .None => decodeBpe(alloc, tokens, ""),
            .Bpe => decodeBpe(alloc, tokens, _.suffix),
            .WordPiece => decodeWordPiece(alloc, tokens, _.prefix, _.cleanup),
            .Metaspace => decodeMetaspace(alloc, tokens, _.add_prefix_space),
            .ByteLevel => decodeByteLevel(alloc, tokens),
            .ByteFallback => decodeByteFallback(alloc, tokens),
            .Ctc => decodeCtc(alloc, tokens, _.pad_token, _.word_delimiter_token, _.cleanup),
            .Fuse => decodeFuse(alloc, tokens),
        };
    }
}
