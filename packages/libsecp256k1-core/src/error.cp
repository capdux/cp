// Error types for libsecp256k1-core (1:1 port of src/error.rs).

pub err SecpError {
    InvalidSignature,
    InvalidPublicKey,
    InvalidSecretKey,
    InvalidRecoveryId,
    InvalidMessage,
    InvalidInputLength,
    TweakOutOfRange,
    InvalidAffine,
}

pub enum Error {
    InvalidSignature,
    InvalidPublicKey,
    InvalidSecretKey,
    InvalidRecoveryId,
    InvalidMessage,
    InvalidInputLength,
    TweakOutOfRange,
    InvalidAffine,

    pub fn message(): string {
        match (_) {
            .InvalidSignature => return "Invalid signature",
            .InvalidPublicKey => return "Invalid public key",
            .InvalidSecretKey => return "Invalid secret key",
            .InvalidRecoveryId => return "Invalid recovery ID",
            .InvalidMessage => return "Invalid message",
            .InvalidInputLength => return "Invalid input length",
            .TweakOutOfRange => return "Tweak out of range",
            .InvalidAffine => return "Invalid Affine",
        }
    }

    pub fn toErr(): SecpError {
        match (_) {
            .InvalidSignature => return SecpError.InvalidSignature,
            .InvalidPublicKey => return SecpError.InvalidPublicKey,
            .InvalidSecretKey => return SecpError.InvalidSecretKey,
            .InvalidRecoveryId => return SecpError.InvalidRecoveryId,
            .InvalidMessage => return SecpError.InvalidMessage,
            .InvalidInputLength => return SecpError.InvalidInputLength,
            .TweakOutOfRange => return SecpError.TweakOutOfRange,
            .InvalidAffine => return SecpError.InvalidAffine,
        }
    }

    pub fn eq(other: Error): bool {
        return (@intFromEnum(_) == @intFromEnum(other));
    }
}
