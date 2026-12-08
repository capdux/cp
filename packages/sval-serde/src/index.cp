// Source: crates.io/sval_serde@2.22.0 (https://github.com/sval-rs/sval, Apache-2.0 OR MIT) | Upstream LOC: 1348 -> CP LOC: 1373 (101.9%)
//
// Bidirectional bridge between `sval::Value` and `serde::Serialize` (`sval_serde` v2.22.0).
// - `ToSerialize` / `serialize`: stream any `sval::SvalValue` or `sval::Token` slice to `serde`.
// - `ToValue` / `stream`: stream any `SerdeValue` or `SerdeEvent` slice to `sval::DynStream`.

import {
    SvalValue,
    Token,
    TokenBuf,
    StreamCaps,
    DynStream,
    tokenBufStream,
    SvalResult,
} from "../../sval/src/index.cp";
import {
    SerializeErrorKind,
    SerializeError,
    SerdeEventKind,
    SerdeEvent,
    EmitSerdeEventFn,
    DynSerdeSerializer,
    SerdeEventLog,
    SvalToSerdeConverter,
    ToSerialize,
    serialize,
    serializeTokens,
    serdeEventEql,
} from "./to_serialize.cp";
import {
    ToValueError,
    SerdeValueKind,
    SerdeField,
    SerdeMapEntry,
    SerdeValue,
    StreamTuple,
    StreamTupleVariant,
    StreamRecord,
    StreamRecordVariant,
    ToValue,
    stream,
    streamEvents,
} from "./to_value.cp";

const std = @import("std");

export {
    SerializeErrorKind,
    SerializeError,
    SerdeEventKind,
    SerdeEvent,
    EmitSerdeEventFn,
    DynSerdeSerializer,
    SerdeEventLog,
    SvalToSerdeConverter,
    ToSerialize,
    serialize,
    serializeTokens,
    serdeEventEql,
    ToValueError,
    SerdeValueKind,
    SerdeField,
    SerdeMapEntry,
    SerdeValue,
    StreamTuple,
    StreamTupleVariant,
    StreamRecord,
    StreamRecordVariant,
    ToValue,
    stream,
    streamEvents,
};

/// Wrap an `sval::SvalValue` as a `ToSerialize` adapter.
pub fn toSerialize(value: SvalValue): ToSerialize {
    return ToSerialize.init(value);
}

/// Wrap a `SerdeValue` as a `ToValue` adapter.
pub fn toValue(value: SerdeValue): ToValue {
    return ToValue.init(value);
}

/// Convenience helper: serialize an `sval::SvalValue` into a freshly allocated `SerdeEventLog`.
pub fn serializeToLog(allocator: std.mem.Allocator, value: SvalValue): !SerdeEventLog {
    let log = SerdeEventLog.init(allocator);
    const err = serialize(allocator, log.asSerializer(), value);
    if (!err.isOk()) {
        log.deinit();
        return error.SvalSerdeSerializeFailed;
    }
    return log;
}

/// Convenience helper: stream a `SerdeValue` into a freshly allocated `sval::TokenBuf`.
pub fn streamToTokenBuf(allocator: std.mem.Allocator, value: SerdeValue): !TokenBuf {
    let buf = TokenBuf.init(allocator);
    let ds = tokenBufStream(&buf, StreamCaps.full());
    const res = stream(&ds, value);
    if (!res.isOk()) {
        buf.deinit();
        return error.SvalSerdeStreamFailed;
    }
    return buf;
}

/// Roundtrip helper: convert `SerdeValue -> sval::TokenBuf -> SerdeEventLog`.
pub fn roundtripSerdeViaSval(allocator: std.mem.Allocator, value: SerdeValue): !SerdeEventLog {
    let tbuf = streamToTokenBuf(allocator, value) catch return error.SvalSerdeStreamFailed;
    defer tbuf.deinit();
    let log = SerdeEventLog.init(allocator);
    const err = serializeTokens(allocator, log.asSerializer(), tbuf.asSlice());
    if (!err.isOk()) {
        log.deinit();
        return error.SvalSerdeSerializeFailed;
    }
    return log;
}
