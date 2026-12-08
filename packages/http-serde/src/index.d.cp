// Type definitions for CP

import { trim, isSpace } from "cap:ascii";
import { HeaderMap, HeaderName, HeaderNameResult, HeaderValue, HeaderValueResult, HeaderValueStrResult, StatusCode, Method, MethodResult, Uri, UriResult, Authority, AuthorityResult, Version, HttpVersionKind } from "../../http/src/index.cp";
export enum SerdeErrorKind {
    None,
    BufferTooSmall,
    InvalidJson,
    UnexpectedToken,
    InvalidStatusCode,
    InvalidMethod,
    InvalidUri,
    InvalidAuthority,
    InvalidVersion,
    InvalidHeaderName,
    InvalidHeaderValue
}

export class SerResult {
    ok: bool,
    err: SerdeErrorKind,
    data: &[]u8,
    fn success(slice: &[]u8): SerResult;
    fn fail(kind: SerdeErrorKind): SerResult;
}

export class DeResult {
    ok: bool,
    err: SerdeErrorKind,
    value: T,
    fn success(v: T): DeResult<T>;
    fn fail(kind: SerdeErrorKind): DeResult<T>;
}

export class Serializer {
    out: []u8,
    pos: usize,
    human_readable: bool,
    fn init(out: []u8, human_readable: bool): Serializer;
    fn isHumanReadable(): bool;
    fn written(): &[]u8;
    fn writeByte(_: auto, b: u8): bool;
    fn writeRaw(_: auto, s: &[]u8): bool;
    fn writeU16(_: auto, val: u16): bool;
    fn writeU8(_: auto, val: u8): bool;
    fn writeJsonString(_: auto, s: &[]u8): bool;
    fn writeByteArray(_: auto, bytes: &[]u8): bool;
    fn writeNull(_: auto): bool;
}

export class Deserializer {
    src: &[]u8,
    pos: usize,
    human_readable: bool,
    fn init(src: &[]u8, human_readable: bool): Deserializer;
    fn isHumanReadable(): bool;
    fn skipWs(_: auto);
    fn peek(): u8?;
    fn consumeByte(_: auto, expected: u8): bool;
    fn consumeNull(_: auto): bool;
    fn parseJsonString(_: auto, scratch: []u8): (&[]u8)?;
    fn parseByteArray(_: auto, scratch: []u8): (&[]u8)?;
    fn parseI64(_: auto): i64?;
}

export fn serializeHeaderMap(headers: HeaderMap, out: []u8, human_readable: bool): SerResult;
export fn insertSingleHeader(map: &mut HeaderMap, key_bytes: &[]u8, val_bytes: &[]u8): SerdeErrorKind;
export fn appendHeaderVal(map: &mut HeaderMap, hname: HeaderName, val_bytes: &[]u8): SerdeErrorKind;
export fn deserializeHeaderMap(src: &[]u8, human_readable: bool): DeResult<HeaderMap>;
export fn serializeStatusCode(status: StatusCode, out: []u8): SerResult;
export fn deserializeStatusCode(src: &[]u8): DeResult<StatusCode>;
export fn serializeMethod(m: Method, out: []u8): SerResult;
export fn deserializeMethod(src: &[]u8): DeResult<Method>;
export fn serializeUri(u: Uri, out: []u8): SerResult;
export fn deserializeUri(src: &[]u8): DeResult<Uri>;
export fn serializeAuthority(auth: Authority, out: []u8): SerResult;
export fn deserializeAuthority(src: &[]u8): DeResult<Authority>;
export fn serializeVersion(v: Version, out: []u8): SerResult;
export fn deserializeVersion(src: &[]u8): DeResult<Version>;
export fn serializeNullOut(out: []u8): SerResult;
export fn isNullInput(src: &[]u8): bool;
export fn serializeOptionHeaderMap(val: HeaderMap?, out: []u8, human_readable: bool): SerResult;
export fn deserializeOptionHeaderMap(src: &[]u8, human_readable: bool): DeResult<HeaderMap?>;
export fn serializeOptionStatusCode(val: StatusCode?, out: []u8): SerResult;
export fn deserializeOptionStatusCode(src: &[]u8): DeResult<StatusCode?>;
export fn serializeOptionMethod(val: Method?, out: []u8): SerResult;
export fn deserializeOptionMethod(src: &[]u8): DeResult<Method?>;
export fn serializeOptionUri(val: Uri?, out: []u8): SerResult;
export fn deserializeOptionUri(src: &[]u8): DeResult<Uri?>;
export fn serializeOptionAuthority(val: Authority?, out: []u8): SerResult;
export fn deserializeOptionAuthority(src: &[]u8): DeResult<Authority?>;
export fn serializeOptionVersion(val: Version?, out: []u8): SerResult;
export fn deserializeOptionVersion(src: &[]u8): DeResult<Version?>;
