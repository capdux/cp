// Error types for multiaddr (crates.io/multiaddr@0.19.1)
// Mirrors upstream `src/errors.rs` and `FromUrlErr`.

/// Errors produced when parsing, encoding, or decoding a `Multiaddr` or `Protocol`.
pub const MultiaddrError = error{
    DataLessThanLen,
    InvalidMultiaddr,
    InvalidProtocolString,
    InvalidUvar,
    ParsingError,
    UnknownProtocolId,
    UnknownProtocolString,
    InvalidPort,
    InvalidIpAddress,
    InvalidPeerId,
    InvalidOnionAddress,
    InvalidBase32,
    InvalidBase58,
    InvalidCidr,
    BufferTooSmall,
    PeerIdMismatch,
    OutOfMemory,
};

/// Errors produced when converting a URL string into a `Multiaddr`.
pub const FromUrlError = error{
    BadUrl,
    UnsupportedScheme,
    InformationLoss,
    InvalidMultiaddr,
    InvalidIpAddress,
    InvalidPort,
    OutOfMemory,
};
