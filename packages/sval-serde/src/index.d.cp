// Type definitions for CP

import { SvalValue, Token, TokenBuf, DynStream, tokenBufStream, SvalResult } from "../../sval/src/index.cp";
import { SerializeErrorKind, SerializeError, SerdeEventKind, SerdeEvent, EmitSerdeEventFn, DynSerdeSerializer, SerdeEventLog, SvalToSerdeConverter, ToSerialize, serialize, serializeTokens, serdeEventEql } from "./to_serialize.cp";
import { ToValueError, SerdeValueKind, SerdeField, SerdeMapEntry, SerdeValue, StreamTuple, StreamTupleVariant, StreamRecord, StreamRecordVariant, ToValue, stream, streamEvents } from "./to_value.cp";
export fn toSerialize(value: SvalValue): ToSerialize;
export fn toValue(value: SerdeValue): ToValue;
export fn serializeToLog(allocator: std.mem.Allocator, value: SvalValue): !SerdeEventLog;
export fn streamToTokenBuf(allocator: std.mem.Allocator, value: SerdeValue): !TokenBuf;
export fn roundtripSerdeViaSval(allocator: std.mem.Allocator, value: SerdeValue): !SerdeEventLog;
