// Core RLP types, constants, buffer cursor, and decode error definitions.
// 1:1 port of `fastrlp/src/types.rs` and `DecodeError` from `fastrlp/src/decode.rs`.

import { Vec } from "cap:collections";

/// RLP prefix code for an empty byte string (`0x80`).
pub const EMPTY_STRING_CODE: u8 = 0x80;

/// RLP prefix code for an empty list (`0xC0`).
pub const EMPTY_LIST_CODE: u8 = 0xC0;

/// Maximum RLP-encoded byte length constants (mirroring `MaxEncodedLenAssoc`).
pub const MAX_ENCODED_LEN_BOOL: usize = 2;
pub const MAX_ENCODED_LEN_U8: usize = 2;
pub const MAX_ENCODED_LEN_U16: usize = 3;
pub const MAX_ENCODED_LEN_U32: usize = 5;
pub const MAX_ENCODED_LEN_U64: usize = 9;
pub const MAX_ENCODED_LEN_U128: usize = 17;
pub const MAX_ENCODED_LEN_USIZE: usize = 9;
pub const MAX_ENCODED_LEN_U256: usize = 33;
pub const MAX_ENCODED_LEN_H64: usize = 9;
pub const MAX_ENCODED_LEN_H128: usize = 17;
pub const MAX_ENCODED_LEN_H160: usize = 21;
pub const MAX_ENCODED_LEN_H256: usize = 33;
pub const MAX_ENCODED_LEN_H512: usize = 66;
pub const MAX_ENCODED_LEN_H520: usize = 67;

/// RLP item header indicating whether the payload is a list or byte string and its byte length.
pub struct Header {
    pub list: bool;
    pub payload_length: usize;

    pub static fn defaultValue(): Header {
        return Header {
            list: false,
            payload_length: 0,
        };
    }

    pub static fn create(list: bool, payload_length: usize): Header {
        return Header {
            list: list,
            payload_length: payload_length,
        };
    }

    pub fn eq(other: Header): bool {
        return _.list == other.list && _.payload_length == other.payload_length;
    }
}

/// Mutable byte buffer mirroring `bytes::BufMut` for RLP encoding.
pub struct BufMut {
    pub data: Vec<u8>;

    pub static fn create(): BufMut {
        return BufMut {
            data: Vec.new(),
        };
    }

    pub fn putU8(*_, byte: u8) {
        _.data.push(byte);
    }

    pub fn putSlice(*_, src: []const u8) {
        let i: usize = 0;
        while (i < src.len) {
            _.data.push(src[i]);
            i += 1;
        }
    }

    pub fn len(): usize {
        return _.data.asSlice().len;
    }

    pub fn isEmpty(): bool {
        return _.data.asSlice().len == 0;
    }

    pub fn asSlice(): []const u8 {
        return _.data.asSlice();
    }

    pub fn clear(*_) {
        _.data.clear();
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }
}

/// Advancing read cursor over an immutable byte slice (mirroring `&mut &[u8]` / `bytes::Buf`).
pub struct BufCursor {
    pub data: []const u8;
    pub pos: usize;

    pub static fn create(data: []const u8): BufCursor {
        return BufCursor {
            data: data,
            pos: 0,
        };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    pub fn hasRemaining(): bool {
        return _.pos < _.data.len;
    }

    pub fn peek(): u8 {
        return _.data[_.pos];
    }

    pub fn remainingSlice(): []const u8 {
        if (_.pos >= _.data.len) {
            return "";
        }
        return _.data[_.pos..];
    }

    pub fn takeSlice(*_, n: usize): []const u8 {
        const start = _.pos;
        const end = _.pos + n;
        _.pos = end;
        return _.data[start..end];
    }

    pub fn advance(*_, n: usize) {
        _.pos += n;
    }
}

/// Discriminant for RLP decoding errors (`fastrlp::DecodeError`).
pub enum DecodeErrorKind {
    None,
    Overflow,
    LeadingZero,
    InputTooShort,
    NonCanonicalSingleByte,
    NonCanonicalSize,
    UnexpectedLength,
    UnexpectedString,
    UnexpectedList,
    ListLengthMismatch,
    Custom,
}

/// RLP decoding error mirroring `fastrlp::DecodeError` (including associated payload fields).
pub struct DecodeError {
    pub kind: DecodeErrorKind;
    /// Optional number of additional bytes needed (`InputTooShort { needed }`).
    pub needed: usize?;
    /// Expected list length (`ListLengthMismatch { expected, got }`).
    pub expected: usize;
    /// Actual list length (`ListLengthMismatch { expected, got }`).
    pub got: usize;
    /// Custom error message (`Custom(&'static str)`).
    pub message: string;

    pub static fn none(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.None,
            needed: null,
            expected: 0,
            got: 0,
            message: "",
        };
    }

    pub static fn overflow(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.Overflow,
            needed: null,
            expected: 0,
            got: 0,
            message: "overflow",
        };
    }

    pub static fn leadingZero(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.LeadingZero,
            needed: null,
            expected: 0,
            got: 0,
            message: "leading zero",
        };
    }

    pub static fn inputTooShort(needed: usize?): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.InputTooShort,
            needed: needed,
            expected: 0,
            got: 0,
            message: "input too short",
        };
    }

    pub static fn nonCanonicalSingleByte(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.NonCanonicalSingleByte,
            needed: null,
            expected: 0,
            got: 0,
            message: "non-canonical single byte",
        };
    }

    pub static fn nonCanonicalSize(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.NonCanonicalSize,
            needed: null,
            expected: 0,
            got: 0,
            message: "non-canonical size",
        };
    }

    pub static fn unexpectedLength(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.UnexpectedLength,
            needed: null,
            expected: 0,
            got: 0,
            message: "unexpected length",
        };
    }

    pub static fn unexpectedString(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.UnexpectedString,
            needed: null,
            expected: 0,
            got: 0,
            message: "unexpected string",
        };
    }

    pub static fn unexpectedList(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.UnexpectedList,
            needed: null,
            expected: 0,
            got: 0,
            message: "unexpected list",
        };
    }

    pub static fn listLengthMismatch(expected: usize, got: usize): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.ListLengthMismatch,
            needed: null,
            expected: expected,
            got: got,
            message: "list length mismatch",
        };
    }

    pub static fn custom(msg: string): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.Custom,
            needed: null,
            expected: 0,
            got: 0,
            message: msg,
        };
    }

    /// Human-readable description matching `Display for DecodeError`.
    pub fn display(): string {
        return _.message;
    }

    pub fn eq(other: DecodeError): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.kind == DecodeErrorKind.ListLengthMismatch) {
            return _.expected == other.expected && _.got == other.got;
        }
        return true;
    }
}

/// Generic decode result container holding either `value` (`ok == true`) or `err` (`ok == false`).
pub struct DecodeResult<T> {
    pub ok: bool;
    pub value: T;
    pub err: DecodeError;

    pub static fn fromOk(val: T): DecodeResult<T> {
        return DecodeResult<T> {
            ok: true,
            value: val,
            err: DecodeError.none(),
        };
    }

    pub static fn fromErr(err: DecodeError, fallback: T): DecodeResult<T> {
        return DecodeResult<T> {
            ok: false,
            value: fallback,
            err: err,
        };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}
