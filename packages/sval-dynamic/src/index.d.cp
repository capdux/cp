// Type definitions for CP

import { SvalResult, DynStream, SvalValue } from "../../sval/src/index.cp";
import { DispatchStreamFn, DispatchTagFn, DispatchToBoolFn, DispatchToF32Fn, DispatchToF64Fn, DispatchToI8Fn, DispatchToI16Fn, DispatchToI32Fn, DispatchToI64Fn, DispatchToI128Fn, DispatchToU8Fn, DispatchToU16Fn, DispatchToU32Fn, DispatchToU64Fn, DispatchToU128Fn, DispatchToTextFn, DispatchToBinaryFn, defaultDispatchTag, defaultDispatchToBool, defaultDispatchToF32, defaultDispatchToF64, defaultDispatchToI8, defaultDispatchToI16, defaultDispatchToI32, defaultDispatchToI64, defaultDispatchToI128, defaultDispatchToU8, defaultDispatchToU16, defaultDispatchToU32, defaultDispatchToU64, defaultDispatchToU128, defaultDispatchToText, defaultDispatchToBinary, ValueVTable, DynValue, ErasedValue, SVAL_VALUE_VTABLE } from "./value.cp";
import { DispatchValueComputedFn, DispatchNullFn, DispatchU8Fn, DispatchU16Fn, DispatchU32Fn, DispatchU64Fn, DispatchU128Fn, DispatchI8Fn, DispatchI16Fn, DispatchI32Fn, DispatchI64Fn, DispatchI128Fn, DispatchF32Fn, DispatchF64Fn, DispatchBoolFn, DispatchOptLenFn, DispatchUnitFn, DispatchSliceFn, DispatchTagMetaFn, DispatchTagHintFn, DispatchContainerBeginFn, DispatchRecordFieldFn, DispatchTupleFieldFn, DispatchRecordTupleFieldFn, StreamVTable, DynamicStream, ErasedStream, SVAL_STREAM_VTABLE } from "./stream.cp";
export fn eraseValue(val: &SvalValue): DynValue;
export fn eraseStream(s: &mut DynStream): DynamicStream;
export fn streamDynamic(ds: &mut DynamicStream, val: DynValue): SvalResult;
