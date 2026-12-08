// Type definitions for CP

import { SvalErrorKind, SvalError, SvalResult, svalOk, svalErr } from "./result.cp";
import { Tag, hashTagData, optTagEql, isTag, RUST_OPTION_SOME, RUST_OPTION_NONE, RUST_UNIT, NUMBER, CONSTANT_SIZE, VALUE_IDENT, VALUE_OFFSET } from "./tags.cp";
import { Label, optLabelEql, Index, optIndexEql, Null, BinarySlice, NumberStr, isValidNumber, formatI128, formatU128, formatI64, formatU64, formatF64, formatF32 } from "./data.cp";
import { TokenKind, Token, TokenBuf } from "./token.cp";
import { EmitTokenFn, StreamCaps, DynStream, tokenBufStream } from "./stream.cp";
import { defaultBinaryBegin, defaultBinaryFragment, defaultBinaryFragmentComputed, defaultBinaryEnd, defaultU8, defaultU16, defaultU32, defaultU64, defaultU128, defaultI8, defaultI16, defaultI32, defaultI128, defaultF32, defaultF64, streamNumberText, defaultMapBegin, defaultMapKeyBegin, defaultMapKeyEnd, defaultMapValueBegin, defaultMapValueEnd, defaultMapEnd, defaultEnumBegin, defaultEnumEnd, defaultTaggedBegin, defaultTaggedEnd, defaultTag, defaultTagHint, defaultRecordBegin, defaultRecordValueBegin, defaultRecordValueEnd, defaultRecordEnd, defaultTupleBegin, defaultTupleValueBegin, defaultTupleValueEnd, defaultTupleEnd, defaultRecordTupleBegin, defaultRecordTupleValueBegin, defaultRecordTupleValueEnd, defaultRecordTupleEnd } from "./default_stream.cp";
import { ValueKind, MapEntry, RecordField, SvalValue, StrMapPair, streamNull, streamBinarySlice, streamBinaryArray, streamNumberStr, streamI64Slice, streamStrSlice, streamStrMap, streamStrRecord } from "./value.cp";
import { MAX_STREAM_DEPTH, FrameKind, StreamFrame, StreamValidator } from "./validator.cp";
import { TextAccumulator, BinaryAccumulator, OwnedTokenBuf, streamDisplayFragments, streamDisplay } from "./collect.cp";
import { streamOptionNone, streamOptionBool, streamOptionI64, streamOptionU64, streamOptionF64, streamOptionStr, streamUnit, streamChar, streamBoolSlice, streamU8Slice, streamU16Slice, streamU32Slice, streamU64Slice, streamI32Slice, streamF32Slice, streamF64Slice, streamDuration, streamIpv4, streamResultStr, streamTuple2I64, streamTuple2Str, streamRangeI64 } from "./primitives.cp";
export fn stream(s: &mut DynStream, value: SvalValue): SvalResult;
export fn streamComputed(s: &mut DynStream, value: SvalValue): SvalResult;
