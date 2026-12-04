// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::error — Unified `Error`, `ErrorKind`, `Result<T>`, `HttpError` trait, and migrated `if_downcast_into!` macro
// 1:1 parity port of crates.io `http` v1.5.0 `src/error.rs` and `src/convert.rs`.

import { InvalidStatusCode } from "./status.cp";
import { InvalidMethod } from "./method.cp";
import { InvalidHeaderName } from "./header_name.cp";
import { InvalidHeaderValue, ToStrError } from "./header_value.cp";
import { MaxSizeReached } from "./header_map.cp";
import { InvalidUri, InvalidUriParts } from "./uri_parts.cp";

const FEATURE_STD: bool = true;

/// Common error trait implemented by all HTTP error types (mirroring `std::error::Error`).
pub trait HttpError {
    /// Human-readable description of this error (`fmt::Display`).
    fn errorMessage(): string;
    /// Debug type name of this error (`fmt::Debug`).
    fn errorDebugName(): string;
}

impl HttpError for InvalidStatusCode {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

impl HttpError for InvalidMethod {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

impl HttpError for InvalidUri {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

impl HttpError for InvalidUriParts {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

impl HttpError for InvalidHeaderName {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

impl HttpError for InvalidHeaderValue {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

impl HttpError for ToStrError {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

impl HttpError for MaxSizeReached {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return _.debugName(); }
}

/// Underlying specific error variant carried by `http::Error` (`error::ErrorKind`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorKind {
    /// Invalid HTTP status code.
    StatusCode(InvalidStatusCode),
    /// Invalid HTTP method.
    Method(InvalidMethod),
    /// Invalid URI syntax or length.
    Uri(InvalidUri),
    /// Invalid URI parts combination.
    UriParts(InvalidUriParts),
    /// Invalid HTTP header name.
    HeaderName(InvalidHeaderName),
    /// Invalid HTTP header value.
    HeaderValue(InvalidHeaderValue),
    /// `HeaderMap` capacity limit reached.
    MaxSizeReached(MaxSizeReached),
}

/// Tag identifying which concrete error type is wrapped inside `Error` (for `Error.isTag`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ErrorTag {
    StatusCode,
    Method,
    Uri,
    UriParts,
    HeaderName,
    HeaderValue,
    MaxSizeReached,
}

/// A generic "error" for HTTP connections (`http::Error`).
///
/// All specific error types in this crate (`InvalidStatusCode`, `InvalidMethod`,
/// `InvalidUri`, `InvalidUriParts`, `InvalidHeaderName`, `InvalidHeaderValue`,
/// `MaxSizeReached`) convert into `Error`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Error {
    /// Underlying specific error variant.
    pub inner: ErrorKind,

    /// Convert an `InvalidStatusCode` into an `Error` (`From<InvalidStatusCode>`).
    pub static fn fromStatusCode(err: InvalidStatusCode): Error {
        return Error { inner: ErrorKind.StatusCode(err) };
    }

    /// Convert an `InvalidMethod` into an `Error` (`From<InvalidMethod>`).
    pub static fn fromMethod(err: InvalidMethod): Error {
        return Error { inner: ErrorKind.Method(err) };
    }

    /// Convert an `InvalidUri` into an `Error` (`From<InvalidUri>`).
    pub static fn fromUri(err: InvalidUri): Error {
        return Error { inner: ErrorKind.Uri(err) };
    }

    /// Convert an `InvalidUriParts` into an `Error` (`From<InvalidUriParts>`).
    pub static fn fromUriParts(err: InvalidUriParts): Error {
        return Error { inner: ErrorKind.UriParts(err) };
    }

    /// Convert an `InvalidHeaderName` into an `Error` (`From<InvalidHeaderName>`).
    pub static fn fromHeaderName(err: InvalidHeaderName): Error {
        return Error { inner: ErrorKind.HeaderName(err) };
    }

    /// Convert an `InvalidHeaderValue` into an `Error` (`From<InvalidHeaderValue>`).
    pub static fn fromHeaderValue(err: InvalidHeaderValue): Error {
        return Error { inner: ErrorKind.HeaderValue(err) };
    }

    /// Convert a `MaxSizeReached` into an `Error` (`From<MaxSizeReached>`).
    pub static fn fromMaxSizeReached(err: MaxSizeReached): Error {
        return Error { inner: ErrorKind.MaxSizeReached(err) };
    }

    /// Return `true` if this error wraps an empty `InvalidUri` (`Error::is_empty_uri`).
    pub fn isEmptyUri(): bool {
        match (_.inner) {
            ErrorKind.Uri(err) => return err.isEmpty(),
            _ => return false,
        }
    }

    /// Return the `ErrorTag` of the underlying error.
    pub fn tag(): ErrorTag {
        match (_.inner) {
            ErrorKind.StatusCode(_) => return ErrorTag.StatusCode,
            ErrorKind.Method(_) => return ErrorTag.Method,
            ErrorKind.Uri(_) => return ErrorTag.Uri,
            ErrorKind.UriParts(_) => return ErrorTag.UriParts,
            ErrorKind.HeaderName(_) => return ErrorTag.HeaderName,
            ErrorKind.HeaderValue(_) => return ErrorTag.HeaderValue,
            ErrorKind.MaxSizeReached(_) => return ErrorTag.MaxSizeReached,
        }
    }

    /// Return `true` if the underlying error matches `expected` (`Error::is::<T>`).
    pub fn isTag(expected: ErrorTag): bool {
        return _.tag() == expected;
    }

    /// Return the underlying `ErrorKind` (`Error::get_ref`).
    pub fn getRef(): ErrorKind {
        return _.inner;
    }

    /// Downcast to `InvalidStatusCode` if applicable.
    pub fn asStatusCode(): InvalidStatusCode? {
        match (_.inner) {
            ErrorKind.StatusCode(e) => return e,
            _ => return null,
        }
    }

    /// Downcast to `InvalidMethod` if applicable.
    pub fn asMethod(): InvalidMethod? {
        match (_.inner) {
            ErrorKind.Method(e) => return e,
            _ => return null,
        }
    }

    /// Downcast to `InvalidUri` if applicable.
    pub fn asUri(): InvalidUri? {
        match (_.inner) {
            ErrorKind.Uri(e) => return e,
            _ => return null,
        }
    }

    /// Downcast to `InvalidUriParts` if applicable.
    pub fn asUriParts(): InvalidUriParts? {
        match (_.inner) {
            ErrorKind.UriParts(e) => return e,
            _ => return null,
        }
    }

    /// Downcast to `InvalidHeaderName` if applicable.
    pub fn asHeaderName(): InvalidHeaderName? {
        match (_.inner) {
            ErrorKind.HeaderName(e) => return e,
            _ => return null,
        }
    }

    /// Downcast to `InvalidHeaderValue` if applicable.
    pub fn asHeaderValue(): InvalidHeaderValue? {
        match (_.inner) {
            ErrorKind.HeaderValue(e) => return e,
            _ => return null,
        }
    }

    /// Downcast to `MaxSizeReached` if applicable.
    pub fn asMaxSizeReached(): MaxSizeReached? {
        match (_.inner) {
            ErrorKind.MaxSizeReached(e) => return e,
            _ => return null,
        }
    }

    /// Return the human-readable error message (mirroring `fmt::Display for Error`).
    pub fn message(): string {
        match (_.inner) {
            ErrorKind.StatusCode(e) => return e.message(),
            ErrorKind.Method(e) => return e.message(),
            ErrorKind.Uri(e) => return e.message(),
            ErrorKind.UriParts(e) => return e.message(),
            ErrorKind.HeaderName(e) => return e.message(),
            ErrorKind.HeaderValue(e) => return e.message(),
            ErrorKind.MaxSizeReached(e) => return e.message(),
        }
    }

    /// Format `"http::Error(<msg>)"` into `out` (mirroring `fmt::Debug for Error`).
    @cfg(FEATURE_STD)
    pub fn debugFmt(out: []u8): usize {
        const prefix = "http::Error(";
        const msg = _.message();
        const suffix = ")";
        let pos: usize = 0;
        let i: usize = 0;
        while (i < prefix.len && pos < out.len) : (i += 1) {
            out[pos] = prefix[i];
            pos += 1;
        }
        i = 0;
        while (i < msg.len && pos < out.len) : (i += 1) {
            out[pos] = msg[i];
            pos += 1;
        }
        i = 0;
        while (i < suffix.len && pos < out.len) : (i += 1) {
            out[pos] = suffix[i];
            pos += 1;
        }
        return pos;
    }
}

impl HttpError for Error {
    fn errorMessage(): string { return _.message(); }
    fn errorDebugName(): string { return "http::Error"; }
}

/// Generic `http::Result<T>` container pairing an optional success value `T` with an optional `Error`.
@[Clone, Debug]
pub struct Result<T> {
    /// Success value if `is_ok == true`.
    pub ok_val: T?,
    /// Error value if `is_ok == false`.
    pub err_val: Error?,

    /// Construct a successful `Result<T>`.
    pub static fn ok(val: T): Result<T> {
        return Result<T> {
            ok_val: val,
            err_val: null,
        };
    }

    /// Construct a failed `Result<T>`.
    pub static fn err(e: Error): Result<T> {
        return Result<T> {
            ok_val: null,
            err_val: e,
        };
    }

    /// Return `true` if this result holds a success value.
    pub fn isOk(): bool {
        if (_ := _.ok_val) {
            return true;
        }
        return false;
    }

    /// Return `true` if this result holds an error.
    pub fn isErr(): bool {
        if (_ := _.err_val) {
            return true;
        }
        return false;
    }

    /// Return the success value if present, or `fallback` if errored.
    pub fn unwrapOr(fallback: T): T {
        if (v := _.ok_val) {
            return v;
        }
        return fallback;
    }
}

// ============================================================================
// Migrated Rust `macro_rules! if_downcast_into!` (`http-1.5.0/src/convert.rs`)
// ============================================================================

/// Migrated from Rust `macro_rules! if_downcast_into!` (`http-1.5.0/src/convert.rs`).
///
/// Checks whether two runtime type identifiers match (`in_type_id == out_type_id`)
/// to enable zero-copy specialization paths (e.g. `Bytes` -> `HeaderValue` / `Uri`).
pub fn ifDowncastTypeMatch(in_type_id: u64, out_type_id: u64): bool {
    return in_type_id == out_type_id;
}
