// Type definitions for CP

export class Polyval {
    h: u128,
    s: u128,
    fn new(key: [16]u8): Polyval;
    fn updateBlock(_: auto, block: [16]u8);
    fn updatePadded(_: auto, data: &[]u8);
    fn finalizeReset(_: auto): [16]u8;
    fn reset(_: auto);
}

export fn ctEq16(a: [16]u8, b: [16]u8): bool;
export fn zeroizeSlice(buf: []u8);
export class Aes128GcmSiv {
    key_generating_key: Aes128,
    fn new(key: [16]u8): Aes128GcmSiv;
    fn from(key_generating_key: Aes128): Aes128GcmSiv;
    fn deriveKeys(nonce: Nonce): Derived128;
    fn encryptInPlaceDetached(nonce: Nonce, associated_data: &[]u8, buffer: []u8): !Tag;
    fn decryptInPlaceDetached(nonce: Nonce, associated_data: &[]u8, buffer: []u8, tag: Tag): !void;
    fn encrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: &[]u8, plaintext: &[]u8): ![]u8;
    fn decrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: &[]u8, ciphertext_with_tag: &[]u8): ![]u8;
}

export class Aes256GcmSiv {
    key_generating_key: Aes256,
    fn new(key: [32]u8): Aes256GcmSiv;
    fn from(key_generating_key: Aes256): Aes256GcmSiv;
    fn deriveKeys(nonce: Nonce): Derived256;
    fn encryptInPlaceDetached(nonce: Nonce, associated_data: &[]u8, buffer: []u8): !Tag;
    fn decryptInPlaceDetached(nonce: Nonce, associated_data: &[]u8, buffer: []u8, tag: Tag): !void;
    fn encrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: &[]u8, plaintext: &[]u8): ![]u8;
    fn decrypt(allocator: std.mem.Allocator, nonce: Nonce, associated_data: &[]u8, ciphertext_with_tag: &[]u8): ![]u8;
}

