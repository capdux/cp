// Noise Protocol Framework constants.
// Ported from `snow/src/constants.rs`.

/// Pre-shared key length in bytes (32 bytes per Noise spec).
pub const PSKLEN: usize = 32;
/// Symmetric cipher key length in bytes (32 bytes per Noise spec).
pub const CIPHERKEYLEN: usize = 32;
/// AEAD authentication tag length in bytes (16 bytes per Noise spec).
pub const TAGLEN: usize = 16;
/// Maximum hash digest length in bytes (SHA-512 / BLAKE2b = 64 bytes).
pub const MAXHASHLEN: usize = 64;
/// Maximum hash block length in bytes (SHA-512 / BLAKE2b = 128 bytes).
pub const MAXBLOCKLEN: usize = 128;
/// Maximum Noise transport/handshake message length in bytes (65535 bytes).
pub const MAXMSGLEN: usize = 65535;
/// Maximum Diffie-Hellman key length in bytes (Curve448 = 56 bytes, P-256 = 65 bytes).
pub const MAXDHLEN: usize = 65;
/// Maximum number of handshake messages in any Noise pattern.
pub const MAX_HANDSHAKE_MESSAGES: usize = 6;
/// Maximum number of tokens in a single handshake message pattern.
pub const MAX_TOKENS_PER_MSG: usize = 8;
/// Maximum number of modifiers on a handshake pattern.
pub const MAX_MODIFIERS: usize = 8;
/// Maximum number of PSK slots supported in a handshake.
pub const MAX_PSKS: usize = 10;
/// Maximum nonce value (reserved for rekeying; cannot be used for normal encryption).
pub const MAX_NONCE: u64 = 0xffff_ffff_ffff_ffff;
