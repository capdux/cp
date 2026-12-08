import {
    DEFAULT_HASH_LENGTH,
    KEY_LENGTH,
    DigestEncoding,
    DigestOptions,
    load,
    isLoaded,
    createHash,
    createKeyed,
    createDeriveKey,
    hash,
    hashInto,
    hashHex,
    keyedHash,
    keyedHashHex,
    deriveKey,
    deriveKeyInto
} from "blake3-wasm";
const std = @import("std");

fn main(): !void {
    const allocator = std.heap.page_allocator;

    if (!load() || !isLoaded()) return error.LoadFailed;
    if (DEFAULT_HASH_LENGTH != 32 || KEY_LENGTH != 32) return error.BadConstants;

    // Known BLAKE3 empty-input test vector:
    // af1349b9f5f9a1a6a0404dea36dcc9499bcb25c9adc112b7cc9a93cae41f3262
    const emptyHex = hashHex("");
    if (!std.mem.eql(u8, emptyHex, "af1349b9f5f9a1a6a0404dea36dcc9499bcb25c9adc112b7cc9a93cae41f3262")) {
        return error.BadEmptyHash;
    }

    // Streaming hash matches one-shot hash and supports XOF output length
    let h = createHash();
    * = try h.update("hello ");
    * = try h.update("blake3");
    const streamedHex = try h.digestEncoded(allocator, DigestEncoding.Hex, DigestOptions {});
    defer allocator.free(streamedHex);
    const oneShotHex = hashHex("hello blake3");
    if (!std.mem.eql(u8, streamedHex, oneShotHex)) return error.StreamMismatch;

    // XOF 64-byte digest
    const xof = try hash(allocator, "hello blake3", DigestOptions { length: 64 });
    defer allocator.free(xof);
    if (xof.len != 64) return error.BadXofLen;

    // Base64 encoding
    const b64 = try h.digestEncoded(allocator, DigestEncoding.Base64, DigestOptions {});
    defer allocator.free(b64);
    if (b64.len != 44) return error.BadBase64Len;

    // Dispose blocks further update/digest
    h.dispose();
    if (!h.isDisposed()) return error.ExpectedDisposed;
    let disposedErr = false;
    * = h.update("more") catch {
        disposedErr = true;
    };
    if (!disposedErr) return error.ExpectedDisposedError;

    // Keyed hash
    const key = "0123456789abcdef0123456789abcdef";
    const mac = try keyedHash(allocator, key, "message", DigestOptions {});
    defer allocator.free(mac);
    if (mac.len != 32) return error.BadMacLen;
    const macHex = keyedHashHex(key, "message") orelse return error.ExpectedMacHex;
    if (macHex.len != 64) return error.BadMacHexLen;

    // Invalid key length rejected
    let badKeyErr = false;
    * = createKeyed("short") catch {
        badKeyErr = true;
    };
    if (!badKeyErr) return error.ExpectedInvalidKeyError;

    // Key derivation (KDF)
    const dk1 = try deriveKey(allocator, "app-ctx-v1", "secret-material", DigestOptions { length: 48 });
    defer allocator.free(dk1);
    let dk2: [48]u8 = undefined;
    deriveKeyInto("app-ctx-v1", "secret-material", &dk2);
    if (!std.mem.eql(u8, dk1, &dk2)) return error.DeriveKeyMismatch;

    const dkOther = try deriveKey(allocator, "app-ctx-v2", "secret-material", DigestOptions { length: 48 });
    defer allocator.free(dkOther);
    if (std.mem.eql(u8, dk1, dkOther)) return error.DeriveContextCollision;

    // hashInto
    let rawOut: [32]u8 = undefined;
    hashInto("hello blake3", &rawOut);
    if (!std.mem.eql(u8, &rawOut, xof[0..32])) return error.HashIntoMismatch;
}
