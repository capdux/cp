// Core RLP types, constants, buffer cursor, and decode error definitions.
import { CpVec } from "cap:col";

pub const EMPTY_STRING_CODE: u8 = 0x80;
pub const EMPTY_LIST_CODE: u8 = 0xC0;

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

pub struct Header {
    pub list: bool;
    pub payload_length: usize;

    pub static fn defaultValue(): Header {
        return Header { list: false, payload_length: 0 };
    }

    pub static fn create(list: bool, payload_length: usize): Header {
        return Header { list: list, payload_length: payload_length };
    }

    pub fn eq(other: Header): bool {
        return _.list == other.list && _.payload_length == other.payload_length;
    }
}

pub struct BufMut {
    pub data: CpVec<u8>;

    pub static fn create(): BufMut {
        return BufMut { data: CpVec<u8>.new() };
    }

    pub fn putU8(*_, byte: u8) {
        _.data.push(byte);
    }

    pub fn putSlice(*_, src: []const u8) {
        for (b of src) _.data.push(b);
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

pub struct BufCursor {
    pub data: []const u8;
    pub pos: usize;

    pub static fn create(data: []const u8): BufCursor {
        return BufCursor { data: data, pos: 0 };
    }

    pub fn remaining(): usize {
        return if (_.pos >= _.data.len) 0 else _.data.len - _.pos;
    }

    pub fn hasRemaining(): bool {
        return _.pos < _.data.len;
    }

    pub fn peek(): u8 {
        return _.data[_.pos];
    }

    pub fn remainingSlice(): []const u8 {
        return if (_.pos >= _.data.len) "" else _.data[_.pos..];
    }

    pub fn takeSlice(*_, n: usize): []const u8 {
        const start = _.pos;
        _.pos += n;
        return _.data[start.._.pos];
    }

    pub fn advance(*_, n: usize) {
        _.pos += n;
    }
}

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

pub struct DecodeError {
    pub kind: DecodeErrorKind;
    pub needed: usize?;
    pub expected: usize;
    pub got: usize;
    pub message: string;

    static fn make(kind: DecodeErrorKind, message: string): DecodeError {
        return DecodeError { kind: kind, needed: null, expected: 0, got: 0, message: message };
    }

    pub static fn none(): DecodeError { return DecodeError.make(DecodeErrorKind.None, ""); }
    pub static fn overflow(): DecodeError { return DecodeError.make(DecodeErrorKind.Overflow, "overflow"); }
    pub static fn leadingZero(): DecodeError { return DecodeError.make(DecodeErrorKind.LeadingZero, "leading zero"); }
    pub static fn nonCanonicalSingleByte(): DecodeError { return DecodeError.make(DecodeErrorKind.NonCanonicalSingleByte, "non-canonical single byte"); }
    pub static fn nonCanonicalSize(): DecodeError { return DecodeError.make(DecodeErrorKind.NonCanonicalSize, "non-canonical size"); }
    pub static fn unexpectedLength(): DecodeError { return DecodeError.make(DecodeErrorKind.UnexpectedLength, "unexpected length"); }
    pub static fn unexpectedString(): DecodeError { return DecodeError.make(DecodeErrorKind.UnexpectedString, "unexpected string"); }
    pub static fn unexpectedList(): DecodeError { return DecodeError.make(DecodeErrorKind.UnexpectedList, "unexpected list"); }
    pub static fn custom(msg: string): DecodeError { return DecodeError.make(DecodeErrorKind.Custom, msg); }

    pub static fn inputTooShort(needed: usize?): DecodeError {
        return DecodeError { kind: DecodeErrorKind.InputTooShort, needed: needed, expected: 0, got: 0, message: "input too short" };
    }

    pub static fn listLengthMismatch(expected: usize, got: usize): DecodeError {
        return DecodeError { kind: DecodeErrorKind.ListLengthMismatch, needed: null, expected: expected, got: got, message: "list length mismatch" };
    }

    pub fn display(): string {
        return _.message;
    }

    pub fn eq(other: DecodeError): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == DecodeErrorKind.ListLengthMismatch) {
            return _.expected == other.expected && _.got == other.got;
        }
        return true;
    }
}

pub struct DecodeResult<T> {
    pub ok: bool;
    pub value: T;
    pub err: DecodeError;

    pub static fn fromOk(val: T): DecodeResult<T> {
        return DecodeResult<T> { ok: true, value: val, err: DecodeError.none() };
    }

    pub static fn fromErr(err: DecodeError, fallback: T): DecodeResult<T> {
        return DecodeResult<T> { ok: false, value: fallback, err: err };
    }

    pub fn isOk(): bool { return _.ok; }
    pub fn isErr(): bool { return !_.ok; }
}
