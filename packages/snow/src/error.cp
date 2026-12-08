// Error types for Snow (Noise Protocol Framework).
// Ported 1:1 from `snow/src/error.rs`.

const std = @import("std");

/// Causes of Noise pattern string parsing errors.
pub enum PatternProblem {
    None,
    TooFewParameters,
    TooManyParameters,
    UnsupportedHandshakeType,
    UnsupportedBaseType,
    UnsupportedHashType,
    UnsupportedDhType,
    UnsupportedCipherType,
    InvalidPsk,
    DuplicateModifier,
    UnsupportedModifier,

    pub fn description(): []const u8 {
        return switch (_) {
            .None => "none",
            .TooFewParameters => "too few parameters in Noise pattern",
            .TooManyParameters => "too many parameters in Noise pattern",
            .UnsupportedHandshakeType => "unsupported handshake type",
            .UnsupportedBaseType => "unsupported base protocol type (expected Noise)",
            .UnsupportedHashType => "unsupported hash function",
            .UnsupportedDhType => "unsupported DH function",
            .UnsupportedCipherType => "unsupported cipher function",
            .InvalidPsk => "invalid PSK modifier position",
            .DuplicateModifier => "duplicate handshake modifier",
            .UnsupportedModifier => "unsupported handshake modifier",
        };
    }
}

/// Initialization stages at which builder/state setup can fail.
pub enum InitStage {
    None,
    ValidateKeyLengths,
    ValidatePskLengths,
    ValidateCipherTypes,
    GetRngImpl,
    GetDhImpl,
    GetCipherImpl,
    GetHashImpl,
    ValidatePskPosition,
    ParameterOverwrite,

    pub fn description(): []const u8 {
        return switch (_) {
            .None => "none",
            .ValidateKeyLengths => "key length validation failed",
            .ValidatePskLengths => "PSK length validation failed",
            .ValidateCipherTypes => "cipher type validation failed",
            .GetRngImpl => "failed to obtain RNG implementation",
            .GetDhImpl => "failed to obtain DH implementation",
            .GetCipherImpl => "failed to obtain cipher implementation",
            .GetHashImpl => "failed to obtain hash implementation",
            .ValidatePskPosition => "invalid PSK position for pattern",
            .ParameterOverwrite => "builder parameter already set",
        };
    }
}

/// Prerequisite key material missing for the selected Noise pattern.
pub enum Prerequisite {
    None,
    LocalPrivateKey,
    RemotePublicKey,

    pub fn description(): []const u8 {
        return switch (_) {
            .None => "none",
            .LocalPrivateKey => "missing required local static private key",
            .RemotePublicKey => "missing required remote static public key",
        };
    }
}

/// State machine violations during handshake or transport operations.
pub enum StateProblem {
    None,
    MissingKeyMaterial,
    MissingPsk,
    NotTurnToWrite,
    NotTurnToRead,
    HandshakeNotFinished,
    HandshakeAlreadyFinished,
    OneWay,
    Exhausted,

    pub fn description(): []const u8 {
        return switch (_) {
            .None => "none",
            .MissingKeyMaterial => "missing key material in handshake state",
            .MissingPsk => "missing pre-shared key in handshake state",
            .NotTurnToWrite => "not our turn to write a handshake message",
            .NotTurnToRead => "not our turn to read a handshake message",
            .HandshakeNotFinished => "handshake is not finished yet",
            .HandshakeAlreadyFinished => "handshake is already finished",
            .OneWay => "operation not valid for one-way handshake pattern",
            .Exhausted => "cipher nonce counter exhausted",
        };
    }
}

/// Top-level error category matching `snow::Error`.
pub enum SnowErrorKind {
    None,
    Pattern,
    Init,
    Prereq,
    State,
    Input,
    Dh,
    Decrypt,
    Rng,
}

/// Detailed Snow error value.
pub struct SnowError {
    pub kind: SnowErrorKind = SnowErrorKind.None,
    pub pattern: PatternProblem = PatternProblem.None,
    pub init: InitStage = InitStage.None,
    pub prereq: Prerequisite = Prerequisite.None,
    pub state: StateProblem = StateProblem.None,

    pub static fn ok(): SnowError { return SnowError {}; }
    pub static fn fromPattern(p: PatternProblem): SnowError {
        return SnowError { kind: SnowErrorKind.Pattern, pattern: p };
    }
    pub static fn fromInit(s: InitStage): SnowError {
        return SnowError { kind: SnowErrorKind.Init, init: s };
    }
    pub static fn fromPrereq(p: Prerequisite): SnowError {
        return SnowError { kind: SnowErrorKind.Prereq, prereq: p };
    }
    pub static fn fromState(s: StateProblem): SnowError {
        return SnowError { kind: SnowErrorKind.State, state: s };
    }
    pub static fn input(): SnowError { return SnowError { kind: SnowErrorKind.Input }; }
    pub static fn dh(): SnowError { return SnowError { kind: SnowErrorKind.Dh }; }
    pub static fn decrypt(): SnowError { return SnowError { kind: SnowErrorKind.Decrypt }; }
    pub static fn rng(): SnowError { return SnowError { kind: SnowErrorKind.Rng }; }

    pub fn isOk(): bool { return _.kind == SnowErrorKind.None; }
    pub fn isErr(): bool { return _.kind != SnowErrorKind.None; }

    pub fn eql(other: SnowError): bool {
        return _.kind == other.kind && _.pattern == other.pattern &&
            _.init == other.init && _.prereq == other.prereq && _.state == other.state;
    }

    pub fn message(): []const u8 {
        return switch (_.kind) {
            .None => "ok",
            .Pattern => _.pattern.description(),
            .Init => _.init.description(),
            .Prereq => _.prereq.description(),
            .State => _.state.description(),
            .Input => "input error",
            .Dh => "diffie-hellman error",
            .Decrypt => "decrypt error",
            .Rng => "RNG error",
        };
    }
}

/// Result carrying a byte count (`usize`) or a `SnowError`.
pub struct SizeResult {
    pub value: usize = 0,
    pub err: SnowError = SnowError.ok(),

    pub static fn ok(v: usize): SizeResult { return SizeResult { value: v, err: SnowError.ok() }; }
    pub static fn fail(e: SnowError): SizeResult { return SizeResult { value: 0, err: e }; }
    pub fn isOk(): bool { return _.err.isOk(); }
    pub fn isErr(): bool { return _.err.isErr(); }
}
