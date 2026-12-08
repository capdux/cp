const std = @import("std");

pub err JwksRsaError {
    ArgumentError,
    JwksError,
    JwksRateLimitError,
    SigningKeyNotFoundError,
    InvalidJwksUri,
    UnsupportedJwk,
    UnsupportedAlgorithm,
    EndpointUnavailable,
    InvalidJson,
    OutOfMemory,
}

pub enum ErrorKind {
    ArgumentError,
    JwksError,
    JwksRateLimitError,
    SigningKeyNotFoundError,
}

pub struct ErrorDetail {
    pub kind: ErrorKind = ErrorKind.JwksError;
    pub message: []const u8 = "";
    pub is_endpoint_unavailable: bool = false;

    pub fn name(): []const u8 {
        if (_.kind == ErrorKind.ArgumentError) return "ArgumentError";
        if (_.kind == ErrorKind.JwksRateLimitError) return "JwksRateLimitError";
        if (_.kind == ErrorKind.SigningKeyNotFoundError) return "SigningKeyNotFoundError";
        return "JwksError";
    }
}

pub fn makeArgumentError(msg: []const u8): ErrorDetail {
    return ErrorDetail{ kind: ErrorKind.ArgumentError, message: msg };
}

pub fn makeJwksError(msg: []const u8, unavailable: bool): ErrorDetail {
    return ErrorDetail{ kind: ErrorKind.JwksError, message: msg, is_endpoint_unavailable: unavailable };
}

pub fn makeRateLimitError(msg: []const u8): ErrorDetail {
    return ErrorDetail{ kind: ErrorKind.JwksRateLimitError, message: msg };
}

pub fn makeSigningKeyNotFoundError(msg: []const u8): ErrorDetail {
    return ErrorDetail{ kind: ErrorKind.SigningKeyNotFoundError, message: msg };
}
