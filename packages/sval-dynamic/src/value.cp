// Object-safe type-erased `sval::Value` (`DynValue`, `ValueVTable`, `ErasedValue`).
// Ported 1:1 from crates.io/sval_dynamic@2.22.0 src/value.rs.

import {
    SvalResult,
    svalOk,
    Tag,
    DynStream,
    SvalValue,
    ValueKind,
} from "../../sval/src/index.cp";

/// Callback signatures for an object-safe `sval::Value` vtable.
/// Mirrors `sval_dynamic::value::private::DispatchValue`.
pub type DispatchStreamFn = fn(ctx: *const anyopaque, stream: *DynStream): SvalResult;
pub type DispatchTagFn = fn(ctx: *const anyopaque): Tag?;
pub type DispatchToBoolFn = fn(ctx: *const anyopaque): bool?;
pub type DispatchToF32Fn = fn(ctx: *const anyopaque): f32?;
pub type DispatchToF64Fn = fn(ctx: *const anyopaque): f64?;
pub type DispatchToI8Fn = fn(ctx: *const anyopaque): i8?;
pub type DispatchToI16Fn = fn(ctx: *const anyopaque): i16?;
pub type DispatchToI32Fn = fn(ctx: *const anyopaque): i32?;
pub type DispatchToI64Fn = fn(ctx: *const anyopaque): i64?;
pub type DispatchToI128Fn = fn(ctx: *const anyopaque): i128?;
pub type DispatchToU8Fn = fn(ctx: *const anyopaque): u8?;
pub type DispatchToU16Fn = fn(ctx: *const anyopaque): u16?;
pub type DispatchToU32Fn = fn(ctx: *const anyopaque): u32?;
pub type DispatchToU64Fn = fn(ctx: *const anyopaque): u64?;
pub type DispatchToU128Fn = fn(ctx: *const anyopaque): u128?;
pub type DispatchToTextFn = fn(ctx: *const anyopaque): ([]const u8)?;
pub type DispatchToBinaryFn = fn(ctx: *const anyopaque): ([]const u8)?;

/// Default no-op accessors returning `null` for types that only override `dispatch_stream`.
pub fn defaultDispatchTag(_ctx: *const anyopaque): Tag? { return null; }
pub fn defaultDispatchToBool(_ctx: *const anyopaque): bool? { return null; }
pub fn defaultDispatchToF32(_ctx: *const anyopaque): f32? { return null; }
pub fn defaultDispatchToF64(_ctx: *const anyopaque): f64? { return null; }
pub fn defaultDispatchToI8(_ctx: *const anyopaque): i8? { return null; }
pub fn defaultDispatchToI16(_ctx: *const anyopaque): i16? { return null; }
pub fn defaultDispatchToI32(_ctx: *const anyopaque): i32? { return null; }
pub fn defaultDispatchToI64(_ctx: *const anyopaque): i64? { return null; }
pub fn defaultDispatchToI128(_ctx: *const anyopaque): i128? { return null; }
pub fn defaultDispatchToU8(_ctx: *const anyopaque): u8? { return null; }
pub fn defaultDispatchToU16(_ctx: *const anyopaque): u16? { return null; }
pub fn defaultDispatchToU32(_ctx: *const anyopaque): u32? { return null; }
pub fn defaultDispatchToU64(_ctx: *const anyopaque): u64? { return null; }
pub fn defaultDispatchToU128(_ctx: *const anyopaque): u128? { return null; }
pub fn defaultDispatchToText(_ctx: *const anyopaque): ([]const u8)? { return null; }
pub fn defaultDispatchToBinary(_ctx: *const anyopaque): ([]const u8)? { return null; }

/// VTable for `DynValue`, exposing every method of `DispatchValue`.
pub struct ValueVTable {
    pub dispatch_stream: DispatchStreamFn,
    pub dispatch_tag: DispatchTagFn,
    pub dispatch_to_bool: DispatchToBoolFn,
    pub dispatch_to_f32: DispatchToF32Fn,
    pub dispatch_to_f64: DispatchToF64Fn,
    pub dispatch_to_i8: DispatchToI8Fn,
    pub dispatch_to_i16: DispatchToI16Fn,
    pub dispatch_to_i32: DispatchToI32Fn,
    pub dispatch_to_i64: DispatchToI64Fn,
    pub dispatch_to_i128: DispatchToI128Fn,
    pub dispatch_to_u8: DispatchToU8Fn,
    pub dispatch_to_u16: DispatchToU16Fn,
    pub dispatch_to_u32: DispatchToU32Fn,
    pub dispatch_to_u64: DispatchToU64Fn,
    pub dispatch_to_u128: DispatchToU128Fn,
    pub dispatch_to_text: DispatchToTextFn,
    pub dispatch_to_binary: DispatchToBinaryFn,

    /// Construct a minimal vtable that only provides `dispatch_stream` and returns `null`
    /// for all primitive fast-path accessors.
    pub static fn minimal(stream_fn: DispatchStreamFn): ValueVTable {
        return ValueVTable {
            dispatch_stream: stream_fn,
            dispatch_tag: defaultDispatchTag,
            dispatch_to_bool: defaultDispatchToBool,
            dispatch_to_f32: defaultDispatchToF32,
            dispatch_to_f64: defaultDispatchToF64,
            dispatch_to_i8: defaultDispatchToI8,
            dispatch_to_i16: defaultDispatchToI16,
            dispatch_to_i32: defaultDispatchToI32,
            dispatch_to_i64: defaultDispatchToI64,
            dispatch_to_i128: defaultDispatchToI128,
            dispatch_to_u8: defaultDispatchToU8,
            dispatch_to_u16: defaultDispatchToU16,
            dispatch_to_u32: defaultDispatchToU32,
            dispatch_to_u64: defaultDispatchToU64,
            dispatch_to_u128: defaultDispatchToU128,
            dispatch_to_text: defaultDispatchToText,
            dispatch_to_binary: defaultDispatchToBinary,
        };
    }
}

/// Object-safe wrapper around any `sval::Value` (mirrors `dyn sval_dynamic::Value`).
/// Zero allocation, no-std friendly fat pointer `(ctx, vtable)`.
pub struct DynValue {
    pub ctx: *const anyopaque,
    pub vtable: *const ValueVTable,

    /// Construct a `DynValue` from a type-erased pointer and vtable.
    pub static fn init(ctx: *const anyopaque, vtable: *const ValueVTable): DynValue {
        return DynValue {
            ctx: ctx,
            vtable: vtable,
        };
    }

    /// Wrap a concrete `sval::SvalValue` pointer as a `DynValue`.
    pub static fn fromSvalValue(val: *const SvalValue): DynValue {
        return DynValue {
            ctx: unsafe { @ptrCast(val) },
            vtable: &SVAL_VALUE_VTABLE,
        };
    }

    /// Wrap this `DynValue` inside an `ErasedValue` marker (mirrors `EraseValue::erase_value`).
    pub fn eraseValue(): ErasedValue {
        return ErasedValue { inner: _ };
    }

    /// Stream this value through the given `sval::DynStream`.
    pub fn streamTo(s: *DynStream): SvalResult {
        return _.vtable.dispatch_stream(_.ctx, s);
    }

    /// Return the static `Tag` of this value, if any.
    pub fn tag(): Tag? {
        return _.vtable.dispatch_tag(_.ctx);
    }

    /// Fast-path extraction as `bool`.
    pub fn toBool(): bool? {
        return _.vtable.dispatch_to_bool(_.ctx);
    }

    /// Fast-path extraction as `f32`.
    pub fn toF32(): f32? {
        return _.vtable.dispatch_to_f32(_.ctx);
    }

    /// Fast-path extraction as `f64`.
    pub fn toF64(): f64? {
        return _.vtable.dispatch_to_f64(_.ctx);
    }

    /// Fast-path extraction as `i8`.
    pub fn toI8(): i8? {
        return _.vtable.dispatch_to_i8(_.ctx);
    }

    /// Fast-path extraction as `i16`.
    pub fn toI16(): i16? {
        return _.vtable.dispatch_to_i16(_.ctx);
    }

    /// Fast-path extraction as `i32`.
    pub fn toI32(): i32? {
        return _.vtable.dispatch_to_i32(_.ctx);
    }

    /// Fast-path extraction as `i64`.
    pub fn toI64(): i64? {
        return _.vtable.dispatch_to_i64(_.ctx);
    }

    /// Fast-path extraction as `i128`.
    pub fn toI128(): i128? {
        return _.vtable.dispatch_to_i128(_.ctx);
    }

    /// Fast-path extraction as `u8`.
    pub fn toU8(): u8? {
        return _.vtable.dispatch_to_u8(_.ctx);
    }

    /// Fast-path extraction as `u16`.
    pub fn toU16(): u16? {
        return _.vtable.dispatch_to_u16(_.ctx);
    }

    /// Fast-path extraction as `u32`.
    pub fn toU32(): u32? {
        return _.vtable.dispatch_to_u32(_.ctx);
    }

    /// Fast-path extraction as `u64`.
    pub fn toU64(): u64? {
        return _.vtable.dispatch_to_u64(_.ctx);
    }

    /// Fast-path extraction as `u128`.
    pub fn toU128(): u128? {
        return _.vtable.dispatch_to_u128(_.ctx);
    }

    /// Fast-path extraction as UTF-8 text slice.
    pub fn toText(): ([]const u8)? {
        return _.vtable.dispatch_to_text(_.ctx);
    }

    /// Fast-path extraction as raw binary byte slice.
    pub fn toBinary(): ([]const u8)? {
        return _.vtable.dispatch_to_binary(_.ctx);
    }
}

/// Sealed wrapper mirroring `sval_dynamic::private::Erased<&dyn DispatchValue>`.
pub struct ErasedValue {
    pub inner: DynValue,

    pub fn unwrap(): DynValue {
        return _.inner;
    }

    pub fn streamTo(s: *DynStream): SvalResult {
        return _.inner.streamTo(s);
    }
}

// ---- Concrete SvalValue vtable adapter ----

fn svalValueDispatchStream(ctx: *const anyopaque, s: *DynStream): SvalResult {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    return val.streamTo(s);
}

fn svalValueDispatchTag(ctx: *const anyopaque): Tag? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    return val.tag_val;
}

fn svalValueDispatchToBool(ctx: *const anyopaque): bool? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.Bool) return val.bool_val;
    return null;
}

fn svalValueDispatchToF32(ctx: *const anyopaque): f32? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.F32) return val.f32_val;
    return null;
}

fn svalValueDispatchToF64(ctx: *const anyopaque): f64? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.F64) return val.f64_val;
    if (val.kind == ValueKind.F32) return @floatCast(val.f32_val);
    return null;
}

fn svalValueDispatchToI8(ctx: *const anyopaque): i8? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.I8) return @intCast(val.i128_val);
    return null;
}

fn svalValueDispatchToI16(ctx: *const anyopaque): i16? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.I16) return @intCast(val.i128_val);
    return null;
}

fn svalValueDispatchToI32(ctx: *const anyopaque): i32? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.I32) return @intCast(val.i128_val);
    return null;
}

fn svalValueDispatchToI64(ctx: *const anyopaque): i64? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.I64) return @intCast(val.i128_val);
    return null;
}

fn svalValueDispatchToI128(ctx: *const anyopaque): i128? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.I128) return val.i128_val;
    return null;
}

fn svalValueDispatchToU8(ctx: *const anyopaque): u8? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.U8) return @intCast(val.u128_val);
    return null;
}

fn svalValueDispatchToU16(ctx: *const anyopaque): u16? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.U16) return @intCast(val.u128_val);
    return null;
}

fn svalValueDispatchToU32(ctx: *const anyopaque): u32? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.U32) return @intCast(val.u128_val);
    return null;
}

fn svalValueDispatchToU64(ctx: *const anyopaque): u64? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.U64) return @intCast(val.u128_val);
    return null;
}

fn svalValueDispatchToU128(ctx: *const anyopaque): u128? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.U128) return val.u128_val;
    return null;
}

fn svalValueDispatchToText(ctx: *const anyopaque): ([]const u8)? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.Text) return val.text_val;
    return null;
}

fn svalValueDispatchToBinary(ctx: *const anyopaque): ([]const u8)? {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    if (val.kind == ValueKind.Binary) return val.bytes_val;
    return null;
}

/// Shared vtable for `sval::SvalValue`.
pub const SVAL_VALUE_VTABLE: ValueVTable = ValueVTable {
    dispatch_stream: svalValueDispatchStream,
    dispatch_tag: svalValueDispatchTag,
    dispatch_to_bool: svalValueDispatchToBool,
    dispatch_to_f32: svalValueDispatchToF32,
    dispatch_to_f64: svalValueDispatchToF64,
    dispatch_to_i8: svalValueDispatchToI8,
    dispatch_to_i16: svalValueDispatchToI16,
    dispatch_to_i32: svalValueDispatchToI32,
    dispatch_to_i64: svalValueDispatchToI64,
    dispatch_to_i128: svalValueDispatchToI128,
    dispatch_to_u8: svalValueDispatchToU8,
    dispatch_to_u16: svalValueDispatchToU16,
    dispatch_to_u32: svalValueDispatchToU32,
    dispatch_to_u64: svalValueDispatchToU64,
    dispatch_to_u128: svalValueDispatchToU128,
    dispatch_to_text: svalValueDispatchToText,
    dispatch_to_binary: svalValueDispatchToBinary,
};
