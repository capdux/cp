// packages/nodemailer/src/pgp_smime_envelope.cp
// RFC 3156 PGP/MIME wrappers, ASCII-armored PGP block parser/formatter,
// RFC 8058 One-Click Unsubscribe, RFC 3834 Auto-Submitted classifier,
// and VERP (Variable Envelope Return Path) encoder/decoder.

import { trim } from "cap:ascii";
import { MimeNode, MimeHeader } from "./mime_node.cp";
import { base64EncodeAndWrap } from "./encoding_codecs.cp";

const std = @import("std");

// --- RFC 4880 ASCII Armor CRC-24 & Block Formatter/Parser ---

pub const PGP_CRC24_INIT: u32 = 0xB704CE;
pub const PGP_CRC24_POLY: u32 = 0x1864CFB;

pub fn pgpCrc24(data: []const u8): u32 {
    let crc: u32 = PGP_CRC24_INIT;
    for (b of data) {
        crc ^= u32(b) << 16;
        for (i of 0..8) {
            * = i;
            crc <<= 1;
            if ((crc & 0x1000000) != 0) {
                crc ^= PGP_CRC24_POLY;
            }
        }
    }
    return crc & 0xFFFFFF;
}

pub fn formatPgpArmor(alloc: std.mem.Allocator, block_type: []const u8, payload: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);

    try out.appendSlice(alloc, "-----BEGIN ");
    try out.appendSlice(alloc, block_type);
    try out.appendSlice(alloc, "-----\r\n\r\n");

    const b64 = try base64EncodeAndWrap(alloc, payload, 64);
    defer alloc.free(b64);
    try out.appendSlice(alloc, b64);
    try out.appendSlice(alloc, "\r\n=");

    const crc = pgpCrc24(payload);
    const crc_bytes: [3]u8 = [
        @truncate(crc >> 16),
        @truncate(crc >> 8),
        @truncate(crc),
    ];
    const crc_b64 = try base64EncodeAndWrap(alloc, crc_bytes[0..], 64);
    defer alloc.free(crc_b64);
    try out.appendSlice(alloc, crc_b64);

    try out.appendSlice(alloc, "\r\n-----END ");
    try out.appendSlice(alloc, block_type);
    try out.appendSlice(alloc, "-----\r\n");
    return try out.toOwnedSlice(alloc);
}

pub const ParsedPgpArmor = struct {
    block_type: []u8,
    base64_body: []u8,
    checksum: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.block_type);
        alloc.free(_.base64_body);
        if (c := _.checksum) alloc.free(c);
    }
};

pub fn parsePgpArmor(alloc: std.mem.Allocator, text: []const u8): !ParsedPgpArmor {
    const begin_pfx = "-----BEGIN ";
    const b_idx = std.mem.indexOf(u8, text, begin_pfx) orelse return error.InvalidPgpArmor;
    const b_end = std.mem.indexOfPos(u8, text, b_idx + begin_pfx.len, "-----") orelse return error.InvalidPgpArmor;
    const block_type = trim(text[b_idx + begin_pfx.len .. b_end]);

    const end_marker_pfx = "-----END ";
    const e_idx = std.mem.indexOfPos(u8, text, b_end + 5, end_marker_pfx) orelse return error.InvalidPgpArmor;

    let body_start = b_end + 5;
    if (blank := std.mem.indexOfPos(u8, text, body_start, "\r\n\r\n")) {
        if (blank < e_idx) body_start = blank + 4;
    } else if (blank := std.mem.indexOfPos(u8, text, body_start, "\n\n")) {
        if (blank < e_idx) body_start = blank + 2;
    }

    const inner = trim(text[body_start..e_idx]);
    let b64_slice = inner;
    let cksum: ([]u8)? = null;
    errdefer if (c := cksum) alloc.free(c);

    if (eq_line := std.mem.lastIndexOf(u8, inner, "\n=")) {
        b64_slice = trim(inner[0..eq_line]);
        cksum = try alloc.dupe(u8, trim(inner[eq_line + 2 ..]));
    } else if (inner.len > 0 and inner[0] == '=') {
        b64_slice = "";
        cksum = try alloc.dupe(u8, trim(inner[1..]));
    }

    const dup_type = try alloc.dupe(u8, block_type);
    errdefer alloc.free(dup_type);
    const dup_body = try alloc.dupe(u8, b64_slice);

    return .{
        block_type: dup_type,
        base64_body: dup_body,
        checksum: cksum,
    };
}

// --- RFC 3156 PGP/MIME Multipart Builders ---

pub fn buildPgpMimeSigned(
    alloc: std.mem.Allocator,
    content_type: []const u8,
    content: []const u8,
    armored_sig: []const u8,
    micalg: []const u8,
): !MimeNode {
    let ct: std.ArrayList(u8) = .empty;
    defer ct.deinit(alloc);
    try ct.appendSlice(alloc, "multipart/signed; protocol=\"application/pgp-signature\"; micalg=");
    try ct.appendSlice(alloc, micalg);

    let root = try MimeNode.init(alloc, ct.items, null);
    errdefer root.deinit();

    const body_part = try root.createChild(content_type, null);
    try body_part.setContent(content);

    const sig_part = try root.createChild("application/pgp-signature", "signature.asc");
    try sig_part.setContent(armored_sig);
    return root;
}

pub fn buildPgpMimeEncrypted(alloc: std.mem.Allocator, armored_ciphertext: []const u8): !MimeNode {
    let root = try MimeNode.init(alloc, "multipart/encrypted; protocol=\"application/pgp-encrypted\"", null);
    errdefer root.deinit();

    const ver_part = try root.createChild("application/pgp-encrypted", null);
    try ver_part.setContent("Version: 1\r\n");

    const enc_part = try root.createChild("application/octet-stream", "encrypted.asc");
    try enc_part.setContent(armored_ciphertext);
    return root;
}

// --- RFC 8058 One-Click Unsubscribe & RFC 3834 Auto-Response Detection ---

pub fn applyOneClickUnsubscribe(node: *MimeNode, unsubscribe_url: []const u8): !void {
    let val: std.ArrayList(u8) = .empty;
    defer val.deinit(node.alloc);
    try val.append(node.alloc, '<');
    try val.appendSlice(node.alloc, unsubscribe_url);
    try val.append(node.alloc, '>');
    try node.setHeader("List-Unsubscribe", val.items);
    try node.setHeader("List-Unsubscribe-Post", "List-Unsubscribe=One-Click");
}

pub const AutoResponseKind = enum(u8) {
    human = 0,
    auto_generated = 1,
    auto_replied = 2,
    auto_notified = 3,
    bulk_list = 4,
};

pub fn classifyAutoResponse(headers: []const MimeHeader): AutoResponseKind {
    for (h of headers) {
        if (std.ascii.eqlIgnoreCase(h.key, "Auto-Submitted")) {
            const v = trim(h.value);
            if (std.ascii.eqlIgnoreCase(v, "auto-replied")) return .auto_replied;
            if (std.ascii.eqlIgnoreCase(v, "auto-generated")) return .auto_generated;
            if (std.ascii.eqlIgnoreCase(v, "auto-notified")) return .auto_notified;
        }
        if (std.ascii.eqlIgnoreCase(h.key, "Precedence")) {
            const v = trim(h.value);
            if (std.ascii.eqlIgnoreCase(v, "bulk") or std.ascii.eqlIgnoreCase(v, "list") or std.ascii.eqlIgnoreCase(v, "junk")) {
                return .bulk_list;
            }
        }
    }
    return .human;
}

// --- VERP (Variable Envelope Return Path) Codec ---

/// Encode VERP bounce address: `bounce@sender.com` + `user@dest.org` -> `bounce+user=dest.org@sender.com`
pub fn encodeVerpAddress(alloc: std.mem.Allocator, sender_base: []const u8, recipient: []const u8): ![]u8 {
    const s_at = std.mem.lastIndexOfScalar(u8, sender_base, '@') orelse return error.InvalidSender;
    const r_at = std.mem.lastIndexOfScalar(u8, recipient, '@') orelse return error.InvalidRecipient;

    const s_local = sender_base[0..s_at];
    const s_dom = sender_base[s_at + 1 ..];
    const r_local = recipient[0..r_at];
    const r_dom = recipient[r_at + 1 ..];

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, s_local);
    try out.append(alloc, '+');
    try out.appendSlice(alloc, r_local);
    try out.append(alloc, '=');
    try out.appendSlice(alloc, r_dom);
    try out.append(alloc, '@');
    try out.appendSlice(alloc, s_dom);
    return try out.toOwnedSlice(alloc);
}

/// Decode original recipient from a VERP bounce address (`bounce+user=dest.org@sender.com` -> `user@dest.org`).
pub fn decodeVerpRecipient(alloc: std.mem.Allocator, verp_addr: []const u8): !([]u8)? {
    const at = std.mem.lastIndexOfScalar(u8, verp_addr, '@') orelse return null;
    const local = verp_addr[0..at];
    const plus = std.mem.indexOfScalar(u8, local, '+') orelse return null;
    const encoded_rcpt = local[plus + 1 ..];
    const eq = std.mem.lastIndexOfScalar(u8, encoded_rcpt, '=') orelse return null;
    if (eq == 0 or eq + 1 >= encoded_rcpt.len) return null;

    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, encoded_rcpt[0..eq]);
    try out.append(alloc, '@');
    try out.appendSlice(alloc, encoded_rcpt[eq + 1 ..]);
    return try out.toOwnedSlice(alloc);
}
