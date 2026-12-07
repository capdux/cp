// Source: crates.io/multibase@0.9.3 (https://github.com/multiformats/rust-multibase, MIT) | Upstream LOC: 490 -> CP LOC: 485 (99.0%)
// Self-describing multibase encoder/decoder per https://github.com/multiformats/multibase.
// Reuses CP standard library `cap:base64` and packages `bs58` & `data-encoding`.

const std = @import("std");
import { Base64Variant, encodeAlloc as b64EncodeAlloc, decodeAlloc as b64DecodeAlloc } from "cap:base64";
import { Base58Alphabet, encodeBase58With, decodeBase58With } from "bs58";
import { hexLowerEncode, hexUpperEncode, hexDecode } from "data-encoding";

/// Error set returned by multibase operations.
pub err MultibaseError {
    UnknownBase,
    InvalidBaseString,
    OutOfMemory,
}

/// Decoded multibase output pairing the detected `Base` with the decoded bytes.
pub struct Decoded {
    pub base: Base,
    pub data: []u8,

    pub fn deinit(alloc: std.mem.Allocator) {
        alloc.free(_.data);
    }
}

pub const ALPHABET_BASE2: []const u8 = "01";
pub const ALPHABET_BASE8: []const u8 = "01234567";
pub const ALPHABET_BASE10: []const u8 = "0123456789";
pub const ALPHABET_BASE32_LOWER: []const u8 = "abcdefghijklmnopqrstuvwxyz234567";
pub const ALPHABET_BASE32_UPPER: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
pub const ALPHABET_BASE32HEX_LOWER: []const u8 = "0123456789abcdefghijklmnopqrstuv";
pub const ALPHABET_BASE32HEX_UPPER: []const u8 = "0123456789ABCDEFGHIJKLMNOPQRSTUV";
pub const ALPHABET_BASE32Z: []const u8 = "ybndrfg8ejkmcpqxot1uwisza345h769";
pub const ALPHABET_BASE36_LOWER: []const u8 = "0123456789abcdefghijklmnopqrstuvwxyz";
pub const ALPHABET_BASE36_UPPER: []const u8 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
pub const ALPHABET_BASE45: []const u8 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ $%*+-./:";

/// Supported multibase algorithms per the multibase specification.
pub enum Base {
    Identity,
    Base2,
    Base8,
    Base10,
    Base16Lower,
    Base16Upper,
    Base32Lower,
    Base32Upper,
    Base32PadLower,
    Base32PadUpper,
    Base32HexLower,
    Base32HexUpper,
    Base32HexPadLower,
    Base32HexPadUpper,
    Base32Z,
    Base36Lower,
    Base36Upper,
    Base45,
    Base58Flickr,
    Base58Btc,
    Base64,
    Base64Pad,
    Base64Url,
    Base64UrlPad,
    Base256Emoji,

    /// Convert a Unicode scalar prefix code to its matching `Base`.
    pub static fn fromCode(c: u32): MultibaseError!Base {
        return switch (c) {
            0x00 => .Identity,
            '0' => .Base2,
            '7' => .Base8,
            '9' => .Base10,
            'f' => .Base16Lower,
            'F' => .Base16Upper,
            'b' => .Base32Lower,
            'B' => .Base32Upper,
            'c' => .Base32PadLower,
            'C' => .Base32PadUpper,
            'v' => .Base32HexLower,
            'V' => .Base32HexUpper,
            't' => .Base32HexPadLower,
            'T' => .Base32HexPadUpper,
            'h' => .Base32Z,
            'k' => .Base36Lower,
            'K' => .Base36Upper,
            'R' => .Base45,
            'Z' => .Base58Flickr,
            'z' => .Base58Btc,
            'm' => .Base64,
            'M' => .Base64Pad,
            'u' => .Base64Url,
            'U' => .Base64UrlPad,
            0x1F680 => .Base256Emoji,
            else => error.UnknownBase,
        };
    }

    /// Return the Unicode scalar prefix code for this `Base`.
    pub fn code(): u32 {
        return switch (_) {
            .Identity => 0x00,
            .Base2 => '0',
            .Base8 => '7',
            .Base10 => '9',
            .Base16Lower => 'f',
            .Base16Upper => 'F',
            .Base32Lower => 'b',
            .Base32Upper => 'B',
            .Base32PadLower => 'c',
            .Base32PadUpper => 'C',
            .Base32HexLower => 'v',
            .Base32HexUpper => 'V',
            .Base32HexPadLower => 't',
            .Base32HexPadUpper => 'T',
            .Base32Z => 'h',
            .Base36Lower => 'k',
            .Base36Upper => 'K',
            .Base45 => 'R',
            .Base58Flickr => 'Z',
            .Base58Btc => 'z',
            .Base64 => 'm',
            .Base64Pad => 'M',
            .Base64Url => 'u',
            .Base64UrlPad => 'U',
            .Base256Emoji => 0x1F680,
        };
    }

    /// Encode bytes without the multibase prefix character.
    pub fn encode(alloc: std.mem.Allocator, input: []const u8): MultibaseError![]u8 {
        return switch (_) {
            .Identity => alloc.dupe(u8, input) catch return error.OutOfMemory,
            .Base2 => encodeBits(alloc, input, ALPHABET_BASE2, 1, false),
            .Base8 => encodeBits(alloc, input, ALPHABET_BASE8, 3, false),
            .Base10 => encodeBaseX(alloc, input, ALPHABET_BASE10),
            .Base16Lower => encodeHexAlloc(alloc, input, false),
            .Base16Upper => encodeHexAlloc(alloc, input, true),
            .Base32Lower => encodeBits(alloc, input, ALPHABET_BASE32_LOWER, 5, false),
            .Base32Upper => encodeBits(alloc, input, ALPHABET_BASE32_UPPER, 5, false),
            .Base32PadLower => encodeBits(alloc, input, ALPHABET_BASE32_LOWER, 5, true),
            .Base32PadUpper => encodeBits(alloc, input, ALPHABET_BASE32_UPPER, 5, true),
            .Base32HexLower => encodeBits(alloc, input, ALPHABET_BASE32HEX_LOWER, 5, false),
            .Base32HexUpper => encodeBits(alloc, input, ALPHABET_BASE32HEX_UPPER, 5, false),
            .Base32HexPadLower => encodeBits(alloc, input, ALPHABET_BASE32HEX_LOWER, 5, true),
            .Base32HexPadUpper => encodeBits(alloc, input, ALPHABET_BASE32HEX_UPPER, 5, true),
            .Base32Z => encodeBits(alloc, input, ALPHABET_BASE32Z, 5, false),
            .Base36Lower => encodeBaseX(alloc, input, ALPHABET_BASE36_LOWER),
            .Base36Upper => encodeBaseX(alloc, input, ALPHABET_BASE36_UPPER),
            .Base45 => encodeBase45(alloc, input),
            .Base58Flickr => encodeBs58Alloc(alloc, input, Base58Alphabet.Flickr),
            .Base58Btc => encodeBs58Alloc(alloc, input, Base58Alphabet.Bitcoin),
            .Base64 => b64EncodeAlloc(alloc, input, Base64Variant.StandardNoPad) catch return error.OutOfMemory,
            .Base64Pad => b64EncodeAlloc(alloc, input, Base64Variant.Standard) catch return error.OutOfMemory,
            .Base64Url => b64EncodeAlloc(alloc, input, Base64Variant.UrlSafeNoPad) catch return error.OutOfMemory,
            .Base64UrlPad => b64EncodeAlloc(alloc, input, Base64Variant.UrlSafe) catch return error.OutOfMemory,
            .Base256Emoji => encodeBase256Emoji(alloc, input),
        };
    }

    /// Decode a payload string (without the multibase prefix character).
    pub fn decode(alloc: std.mem.Allocator, input: []const u8): MultibaseError![]u8 {
        return switch (_) {
            .Identity => alloc.dupe(u8, input) catch return error.OutOfMemory,
            .Base2 => decodeBits(alloc, input, ALPHABET_BASE2, 1, false, false),
            .Base8 => decodeBits(alloc, input, ALPHABET_BASE8, 3, false, false),
            .Base10 => decodeBaseX(alloc, input, ALPHABET_BASE10, false),
            .Base16Lower, .Base16Upper => decodeHexAlloc(alloc, input),
            .Base32Lower, .Base32Upper => decodeBits(alloc, input, ALPHABET_BASE32_LOWER, 5, false, true),
            .Base32PadLower, .Base32PadUpper => decodeBits(alloc, input, ALPHABET_BASE32_LOWER, 5, true, true),
            .Base32HexLower, .Base32HexUpper => decodeBits(alloc, input, ALPHABET_BASE32HEX_LOWER, 5, false, true),
            .Base32HexPadLower, .Base32HexPadUpper => decodeBits(alloc, input, ALPHABET_BASE32HEX_LOWER, 5, true, true),
            .Base32Z => decodeBits(alloc, input, ALPHABET_BASE32Z, 5, false, false),
            .Base36Lower, .Base36Upper => decodeBaseX(alloc, input, ALPHABET_BASE36_LOWER, true),
            .Base45 => decodeBase45(alloc, input),
            .Base58Flickr => decodeBs58Alloc(alloc, input, Base58Alphabet.Flickr),
            .Base58Btc => decodeBs58Alloc(alloc, input, Base58Alphabet.Bitcoin),
            .Base64 => b64DecodeAlloc(alloc, input, Base64Variant.StandardNoPad) catch return error.InvalidBaseString,
            .Base64Pad => b64DecodeAlloc(alloc, input, Base64Variant.Standard) catch return error.InvalidBaseString,
            .Base64Url => b64DecodeAlloc(alloc, input, Base64Variant.UrlSafeNoPad) catch return error.InvalidBaseString,
            .Base64UrlPad => b64DecodeAlloc(alloc, input, Base64Variant.UrlSafe) catch return error.InvalidBaseString,
            .Base256Emoji => decodeBase256Emoji(alloc, input),
        };
    }
}

/// Encode bytes with the given `Base`, prepending its multibase prefix code.
pub fn encode(alloc: std.mem.Allocator, base: Base, input: []const u8): MultibaseError![]u8 {
    let payload = try base.encode(alloc, input);
    defer alloc.free(payload);

    let cp = base.code();
    let prefix_buf: [4]u8 = undefined;
    let prefix_len: usize = 0;
    if (cp <= 0x7F) {
        prefix_buf[0] = @intCast(cp);
        prefix_len = 1;
    } else {
        prefix_len = std.unicode.utf8Encode(@intCast(cp), &prefix_buf) catch return error.InvalidBaseString;
    }

    let out = alloc.alloc(u8, prefix_len + payload.len) catch return error.OutOfMemory;
    @memcpy(out[0..prefix_len], prefix_buf[0..prefix_len]);
    @memcpy(out[prefix_len..], payload);
    return out;
}

/// Decode a self-describing multibase string, returning the detected `Base` and bytes.
pub fn decode(alloc: std.mem.Allocator, input: []const u8): MultibaseError!Decoded {
    if (input.len == 0) return error.InvalidBaseString;
    let first_len = std.unicode.utf8ByteSequenceLength(input[0]) catch return error.InvalidBaseString;
    if (first_len > input.len) return error.InvalidBaseString;
    let cp_u21 = std.unicode.utf8Decode(input[0..first_len]) catch return error.InvalidBaseString;
    let base = try Base.fromCode(@intCast(cp_u21));
    let data = try base.decode(alloc, input[first_len..]);
    return Decoded { base: base, data: data };
}

fn encodeHexAlloc(alloc: std.mem.Allocator, input: []const u8, upper: bool): MultibaseError![]u8 {
    let out = alloc.alloc(u8, input.len * 2) catch return error.OutOfMemory;
    if (upper) { * = hexUpperEncode(input, out); } else { * = hexLowerEncode(input, out); }
    return out;
}

fn decodeHexAlloc(alloc: std.mem.Allocator, input: []const u8): MultibaseError![]u8 {
    if (input.len % 2 != 0) return error.InvalidBaseString;
    let out = alloc.alloc(u8, input.len / 2) catch return error.OutOfMemory;
    let res = hexDecode(input, out);
    if (!res.ok) {
        alloc.free(out);
        return error.InvalidBaseString;
    }
    return out;
}

fn encodeBs58Alloc(alloc: std.mem.Allocator, input: []const u8, alpha: Base58Alphabet): MultibaseError![]u8 {
    let tmp = alloc.alloc(u8, input.len * 2 + 16) catch return error.OutOfMemory;
    defer alloc.free(tmp);
    const enc = encodeBase58With(input, alpha, tmp) orelse return error.InvalidBaseString;
    return alloc.dupe(u8, enc) catch return error.OutOfMemory;
}

fn decodeBs58Alloc(alloc: std.mem.Allocator, input: []const u8, alpha: Base58Alphabet): MultibaseError![]u8 {
    let tmp = alloc.alloc(u8, input.len + 16) catch return error.OutOfMemory;
    defer alloc.free(tmp);
    const decoded_str = decodeBase58With(input, alpha, tmp) orelse return error.InvalidBaseString;
    return alloc.dupe(u8, decoded_str) catch return error.OutOfMemory;
}

fn encodeBits(alloc: std.mem.Allocator, input: []const u8, alphabet: []const u8, bits: u5, pad: bool): MultibaseError![]u8 {
    if (input.len == 0) return alloc.alloc(u8, 0) catch return error.OutOfMemory;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let acc: u32 = 0;
    let acc_bits: u5 = 0;
    let mask: u32 = (@as(u32, 1) << bits) - 1;
    for (b of input) {
        acc = (acc << 8) | @as(u32, b);
        acc_bits += 8;
        while (acc_bits >= bits) {
            acc_bits -= bits;
            let idx: usize = @intCast((acc >> acc_bits) & mask);
            out.append(alloc, alphabet[idx]) catch return error.OutOfMemory;
        }
    }
    if (acc_bits > 0) {
        let shift: u5 = bits - acc_bits;
        let idx: usize = @intCast((acc << shift) & mask);
        out.append(alloc, alphabet[idx]) catch return error.OutOfMemory;
    }
    if (pad && bits == 5) {
        while (out.items.len % 8 != 0) {
            out.append(alloc, '=') catch return error.OutOfMemory;
        }
    }
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

fn buildLookup(alphabet: []const u8, case_insensitive: bool): [256]u8 {
    let lookup: [256]u8 = undefined;
    for (i of 0..256) { lookup[i] = 255; }
    for (i of 0..alphabet.len) {
        let ch = alphabet[i];
        lookup[ch] = @intCast(i);
        if (case_insensitive) {
            if (ch >= 'a' && ch <= 'z') lookup[ch - 32] = @intCast(i);
            else if (ch >= 'A' && ch <= 'Z') lookup[ch + 32] = @intCast(i);
        }
    }
    return lookup;
}

fn decodeBits(alloc: std.mem.Allocator, input: []const u8, alphabet: []const u8, bits: u5, require_pad: bool, case_insensitive: bool): MultibaseError![]u8 {
    if (input.len == 0) return alloc.alloc(u8, 0) catch return error.OutOfMemory;
    let end = input.len;
    if (require_pad) {
        if (bits == 5 && input.len % 8 != 0) return error.InvalidBaseString;
        while (end > 0 && input[end - 1] == '=') { end -= 1; }
        let pad_count = input.len - end;
        if (bits == 5 && pad_count != 0 && pad_count != 1 && pad_count != 3 && pad_count != 4 && pad_count != 6) {
            return error.InvalidBaseString;
        }
    }
    let lookup = buildLookup(alphabet, case_insensitive);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let acc: u32 = 0;
    let acc_bits: u5 = 0;
    for (i of 0..end) {
        let val = lookup[input[i]];
        if (val == 255) return error.InvalidBaseString;
        acc = (acc << bits) | @as(u32, val);
        acc_bits += bits;
        while (acc_bits >= 8) {
            acc_bits -= 8;
            out.append(alloc, @intCast((acc >> acc_bits) & 0xFF)) catch return error.OutOfMemory;
        }
    }
    if (acc_bits >= bits) return error.InvalidBaseString;
    if (acc_bits > 0 && (acc & ((@as(u32, 1) << acc_bits) - 1)) != 0) return error.InvalidBaseString;
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

fn encodeBaseX(alloc: std.mem.Allocator, input: []const u8, alphabet: []const u8): MultibaseError![]u8 {
    if (input.len == 0) return alloc.alloc(u8, 0) catch return error.OutOfMemory;
    let base: u32 = @intCast(alphabet.len);
    let zeros: usize = 0;
    while (zeros < input.len && input[zeros] == 0) { zeros += 1; }
    let digits = std.ArrayList(u8).empty;
    defer digits.deinit(alloc);
    for (i of zeros..input.len) {
        let carry: u32 = @as(u32, input[i]);
        let j: usize = 0;
        while (j < digits.items.len) {
            carry += @as(u32, digits.items[j]) * 256;
            digits.items[j] = @intCast(carry % base);
            carry /= base;
            j += 1;
        }
        while (carry > 0) {
            digits.append(alloc, @intCast(carry % base)) catch return error.OutOfMemory;
            carry /= base;
        }
    }
    let out = alloc.alloc(u8, zeros + digits.items.len) catch return error.OutOfMemory;
    for (i of 0..zeros) { out[i] = alphabet[0]; }
    for (i of 0..digits.items.len) { out[zeros + i] = alphabet[digits.items[digits.items.len - 1 - i]]; }
    return out;
}

fn decodeBaseX(alloc: std.mem.Allocator, input: []const u8, alphabet: []const u8, case_insensitive: bool): MultibaseError![]u8 {
    if (input.len == 0) return alloc.alloc(u8, 0) catch return error.OutOfMemory;
    let lookup = buildLookup(alphabet, case_insensitive);
    let base: u32 = @intCast(alphabet.len);
    let zeros: usize = 0;
    while (zeros < input.len && lookup[input[zeros]] == 0) { zeros += 1; }
    let bytes = std.ArrayList(u8).empty;
    defer bytes.deinit(alloc);
    for (i of zeros..input.len) {
        let val = lookup[input[i]];
        if (val == 255) return error.InvalidBaseString;
        let carry: u32 = @as(u32, val);
        let j: usize = 0;
        while (j < bytes.items.len) {
            carry += @as(u32, bytes.items[j]) * base;
            bytes.items[j] = @intCast(carry & 0xFF);
            carry >>= 8;
            j += 1;
        }
        while (carry > 0) {
            bytes.append(alloc, @intCast(carry & 0xFF)) catch return error.OutOfMemory;
            carry >>= 8;
        }
    }
    let out = alloc.alloc(u8, zeros + bytes.items.len) catch return error.OutOfMemory;
    for (i of 0..zeros) { out[i] = 0; }
    for (i of 0..bytes.items.len) { out[zeros + i] = bytes.items[bytes.items.len - 1 - i]; }
    return out;
}

fn encodeBase45(alloc: std.mem.Allocator, input: []const u8): MultibaseError![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i + 1 < input.len) {
        let x: u32 = (@as(u32, input[i]) << 8) | @as(u32, input[i + 1]);
        let e = x / (45 * 45);
        let rem = x % (45 * 45);
        out.append(alloc, ALPHABET_BASE45[rem % 45]) catch return error.OutOfMemory;
        out.append(alloc, ALPHABET_BASE45[rem / 45]) catch return error.OutOfMemory;
        out.append(alloc, ALPHABET_BASE45[e]) catch return error.OutOfMemory;
        i += 2;
    }
    if (i < input.len) {
        let x: u32 = @as(u32, input[i]);
        out.append(alloc, ALPHABET_BASE45[x % 45]) catch return error.OutOfMemory;
        out.append(alloc, ALPHABET_BASE45[x / 45]) catch return error.OutOfMemory;
    }
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

fn base45Val(ch: u8): u8 {
    let up = if (ch >= 'a' && ch <= 'z') ch - 32 else ch;
    for (i of 0..ALPHABET_BASE45.len) {
        if (ALPHABET_BASE45[i] == up) return @intCast(i);
    }
    return 255;
}

fn decodeBase45(alloc: std.mem.Allocator, input: []const u8): MultibaseError![]u8 {
    if (input.len % 3 == 1) return error.InvalidBaseString;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i + 2 < input.len) {
        let c = base45Val(input[i]);
        let d = base45Val(input[i + 1]);
        let e = base45Val(input[i + 2]);
        if (c == 255 || d == 255 || e == 255) return error.InvalidBaseString;
        let x: u32 = @as(u32, c) + @as(u32, d) * 45 + @as(u32, e) * 45 * 45;
        if (x > 0xFFFF) return error.InvalidBaseString;
        out.append(alloc, @intCast((x >> 8) & 0xFF)) catch return error.OutOfMemory;
        out.append(alloc, @intCast(x & 0xFF)) catch return error.OutOfMemory;
        i += 3;
    }
    if (i + 1 < input.len) {
        let c = base45Val(input[i]);
        let d = base45Val(input[i + 1]);
        if (c == 255 || d == 255) return error.InvalidBaseString;
        let x: u32 = @as(u32, c) + @as(u32, d) * 45;
        if (x > 0xFF) return error.InvalidBaseString;
        out.append(alloc, @intCast(x)) catch return error.OutOfMemory;
    }
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

const EMOJI_ALPHABET_UTF8: []const u8 = "🚀🪐☄🛰🌌🌑🌒🌓🌔🌕🌖🌗🌘🌍🌏🌎🐉☀💻🖥💾💿😂❤😍🤣😊🙏💕😭😘👍😅👏😁🔥🥰💔💖💙😢🤔😆🙄💪😉☺👌🤗💜😔😎😇🌹🤦🎉💞✌✨🤷😱😌🌸🙌😋💗💚😏💛🙂💓🤩😄😀🖤😃💯🙈👇🎶😒🤭❣😜💋👀😪😑💥🙋😞😩😡🤪👊🥳😥🤤👉💃😳✋😚😝😴🌟😬🙃🍀🌷😻😓⭐✅🥺🌈😈🤘💦✔😣🏃💐☹🎊💘😠☝😕🌺🎂🌻😐🖕💝🙊😹🗣💫💀👑🎵🤞😛🔴😤🌼😫⚽🤙☕🏆🤫👈😮🙆🍻🍃🐶💁😲🌿🧡🎁⚡🌞🎈❌✊👋😰🤨😶🤝🚶💰🍓💢🤟🙁🚨💨🤬✈🎀🍺🤓😙💟🌱😖👶🥴▶➡❓💎💸⬇😨🌚🦋😷🕺⚠🙅😟😵👎🤲🤠🤧📌🔵💅🧐🐾🍒😗🤑🌊🤯🐷☎💧😯💆👆🎤🙇🍑❄🌴💣🐸💌📍🥀🤢👅💡💩👐📸👻🤐🤮🎼🥵🚩🍎🍊👼💍📣🥂";

fn encodeBase256Emoji(alloc: std.mem.Allocator, input: []const u8): MultibaseError![]u8 {
    let table: [256][]const u8 = undefined;
    let idx: usize = 0;
    let pos: usize = 0;
    while (pos < EMOJI_ALPHABET_UTF8.len && idx < 256) {
        let clen = std.unicode.utf8ByteSequenceLength(EMOJI_ALPHABET_UTF8[pos]) catch return error.InvalidBaseString;
        table[idx] = EMOJI_ALPHABET_UTF8[pos .. pos + clen];
        pos += clen;
        idx += 1;
    }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    for (b of input) { out.appendSlice(alloc, table[b]) catch return error.OutOfMemory; }
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}

fn decodeBase256Emoji(alloc: std.mem.Allocator, input: []const u8): MultibaseError![]u8 {
    let table: [256]u32 = undefined;
    let idx: usize = 0;
    let pos: usize = 0;
    while (pos < EMOJI_ALPHABET_UTF8.len && idx < 256) {
        let clen = std.unicode.utf8ByteSequenceLength(EMOJI_ALPHABET_UTF8[pos]) catch return error.InvalidBaseString;
        let cp = std.unicode.utf8Decode(EMOJI_ALPHABET_UTF8[pos .. pos + clen]) catch return error.InvalidBaseString;
        table[idx] = @intCast(cp);
        pos += clen;
        idx += 1;
    }
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < input.len) {
        let clen = std.unicode.utf8ByteSequenceLength(input[i]) catch return error.InvalidBaseString;
        if (i + clen > input.len) return error.InvalidBaseString;
        let cp: u32 = @intCast(std.unicode.utf8Decode(input[i .. i + clen]) catch return error.InvalidBaseString);
        let found: bool = false;
        for (j of 0..256) {
            if (table[j] == cp) {
                out.append(alloc, @intCast(j)) catch return error.OutOfMemory;
                found = true;
                break;
            }
        }
        if (!found) return error.InvalidBaseString;
        i += clen;
    }
    return out.toOwnedSlice(alloc) catch return error.OutOfMemory;
}
