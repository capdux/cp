// packages/wezterm-blob-leases/src/content_id.cp
import { sha256Raw } from "cap:crypto";
const std = @import("std");

/// Identifies data within the store using SHA-256 hash of content.
pub struct ContentId {
    hash: [32]u8,

    static fn forBytes(bytes: []const u8): ContentId {
        let out: [32]u8 = undefined;
        sha256Raw(&out, bytes);
        return ContentId { hash: out };
    }

    static fn fromHashBytes(bytes: [32]u8): ContentId {
        return ContentId { hash: bytes };
    }

    fn asHashBytes(): [32]u8 {
        return _.hash;
    }

    fn eql(other: ContentId): bool {
        for (i of 0..32) {
            if (_.hash[i] != other.hash[i]) return false;
        }
        return true;
    }

    /// Formats as "sha256-<hex>" matching upstream Display impl.
    fn format(buf: []u8): []const u8 {
        const prefix = "sha256-";
        if (buf.len < prefix.len + 64) return "";
        @memcpy(buf[0..prefix.len], prefix);
        let pos: usize = prefix.len;
        const hex_chars = "0123456789abcdef";
        for (b of _.hash) {
            if (b >= 16) {
                buf[pos] = hex_chars[(b >> 4) & 0x0f];
                pos += 1;
            }
            buf[pos] = hex_chars[b & 0x0f];
            pos += 1;
        }
        return buf[0..pos];
    }

    fn formatPadded(buf: []u8): []const u8 {
        const prefix = "sha256-";
        if (buf.len < prefix.len + 64) return "";
        @memcpy(buf[0..prefix.len], prefix);
        let pos: usize = prefix.len;
        const hex_chars = "0123456789abcdef";
        for (b of _.hash) {
            buf[pos] = hex_chars[(b >> 4) & 0x0f];
            buf[pos + 1] = hex_chars[b & 0x0f];
            pos += 2;
        }
        return buf[0..pos];
    }
}
