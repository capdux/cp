// Core `ValueRef`, `Ref`, `toRef`, and `streamRef` abstractions for borrowed-lifetime streaming.
// Ported 1:1 from crates.io/sval_ref@2.22.0 src/lib.rs.

import {
    SvalResult,
    Tag,
    DynStream,
    SvalValue,
    ValueKind,
} from "../../sval/src/index.cp";

/// Callback signature for streaming a type that holds internal borrowed references (`ValueRef<'sval>`).
pub type StreamRefFn = fn(ctx: *const anyopaque, s: *DynStream): SvalResult;

/// A producer of structured data that stores a borrowed reference internally.
/// Mirrors `sval_ref::ValueRef<'sval>` where the streamed data lifetime comes from
/// the stored reference rather than the receiver borrow.
pub struct ValueRef {
    pub ctx: *const anyopaque,
    pub stream_fn: StreamRefFn,
    pub inner_sval: (*const SvalValue)?,

    /// Construct a custom `ValueRef` from a borrowed context pointer and streaming callback.
    pub static fn init(ctx: *const anyopaque, stream_fn: StreamRefFn): ValueRef {
        return ValueRef {
            ctx: ctx,
            stream_fn: stream_fn,
            inner_sval: null,
        };
    }

    /// Construct a `ValueRef` backed by an `sval::SvalValue` pointer.
    pub static fn fromSvalValue(val: *const SvalValue): ValueRef {
        return ValueRef {
            ctx: unsafe { @ptrCast(val) },
            stream_fn: svalValueStreamRef,
            inner_sval: val,
        };
    }

    /// Stream this value through a `DynStream` preserving its internal borrowed lifetime.
    pub fn streamRef(s: *DynStream): SvalResult {
        return _.stream_fn(_.ctx, s);
    }

    /// Stream this value as a computed (short-lived) value through `s.computed()`.
    pub fn streamComputed(s: *DynStream): SvalResult {
        let comp = s.computed();
        return _.stream_fn(_.ctx, &comp);
    }

    /// Optional static tag when backed by an `SvalValue`.
    pub fn tag(): Tag? {
        if (_.inner_sval != null) return _.inner_sval.?.tag_val;
        return null;
    }

    pub fn toBool(): bool? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.Bool) return _.inner_sval.?.bool_val;
        return null;
    }

    pub fn toF32(): f32? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.F32) return _.inner_sval.?.f32_val;
        return null;
    }

    pub fn toF64(): f64? {
        if (_.inner_sval != null) {
            if (_.inner_sval.?.kind == ValueKind.F64) return _.inner_sval.?.f64_val;
            if (_.inner_sval.?.kind == ValueKind.F32) return @floatCast(_.inner_sval.?.f32_val);
        }
        return null;
    }

    pub fn toI8(): i8? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.I8) return @intCast(_.inner_sval.?.i128_val);
        return null;
    }

    pub fn toI16(): i16? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.I16) return @intCast(_.inner_sval.?.i128_val);
        return null;
    }

    pub fn toI32(): i32? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.I32) return @intCast(_.inner_sval.?.i128_val);
        return null;
    }

    pub fn toI64(): i64? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.I64) return @intCast(_.inner_sval.?.i128_val);
        return null;
    }

    pub fn toI128(): i128? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.I128) return _.inner_sval.?.i128_val;
        return null;
    }

    pub fn toU8(): u8? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.U8) return @intCast(_.inner_sval.?.u128_val);
        return null;
    }

    pub fn toU16(): u16? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.U16) return @intCast(_.inner_sval.?.u128_val);
        return null;
    }

    pub fn toU32(): u32? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.U32) return @intCast(_.inner_sval.?.u128_val);
        return null;
    }

    pub fn toU64(): u64? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.U64) return @intCast(_.inner_sval.?.u128_val);
        return null;
    }

    pub fn toU128(): u128? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.U128) return _.inner_sval.?.u128_val;
        return null;
    }

    pub fn toText(): ([]const u8)? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.Text) return _.inner_sval.?.text_val;
        return null;
    }

    pub fn toBinary(): ([]const u8)? {
        if (_.inner_sval != null && _.inner_sval.?.kind == ValueKind.Binary) return _.inner_sval.?.bytes_val;
        return null;
    }
}

/// Transparent wrapper adapting an `sval::SvalValue` into a `ValueRef`.
/// Mirrors `sval_ref::Ref<&'sval V>`.
pub struct Ref {
    pub value: *const SvalValue,

    /// Wrap a borrowed `SvalValue` pointer.
    pub static fn init(val: *const SvalValue): Ref {
        return Ref { value: val };
    }

    /// Borrow-wrapper alias mirroring `Ref::new_borrowed`.
    pub static fn newBorrowed(val: *const SvalValue): Ref {
        return Ref { value: val };
    }

    /// Get the underlying `SvalValue` pointer.
    pub fn inner(): *const SvalValue {
        return _.value;
    }

    /// Unwrap the underlying `SvalValue` pointer (mirrors `Ref::into_inner`).
    pub fn intoInner(): *const SvalValue {
        return _.value;
    }

    /// Convert this `Ref` into a generic `ValueRef`.
    pub fn asValueRef(): ValueRef {
        return ValueRef.fromSvalValue(_.value);
    }

    /// Stream the wrapped value preserving its borrowed lifetime (`ValueRef::stream_ref`).
    pub fn streamRef(s: *DynStream): SvalResult {
        return _.value.streamTo(s);
    }

    /// Forward `sval::Value` fast-path accessors.
    pub fn tag(): Tag? { return _.value.tag_val; }
    pub fn toBool(): bool? { return _.asValueRef().toBool(); }
    pub fn toF32(): f32? { return _.asValueRef().toF32(); }
    pub fn toF64(): f64? { return _.asValueRef().toF64(); }
    pub fn toI8(): i8? { return _.asValueRef().toI8(); }
    pub fn toI16(): i16? { return _.asValueRef().toI16(); }
    pub fn toI32(): i32? { return _.asValueRef().toI32(); }
    pub fn toI64(): i64? { return _.asValueRef().toI64(); }
    pub fn toI128(): i128? { return _.asValueRef().toI128(); }
    pub fn toU8(): u8? { return _.asValueRef().toU8(); }
    pub fn toU16(): u16? { return _.asValueRef().toU16(); }
    pub fn toU32(): u32? { return _.asValueRef().toU32(); }
    pub fn toU64(): u64? { return _.asValueRef().toU64(); }
    pub fn toU128(): u128? { return _.asValueRef().toU128(); }
    pub fn toText(): ([]const u8)? { return _.asValueRef().toText(); }
    pub fn toBinary(): ([]const u8)? { return _.asValueRef().toBinary(); }
}

/// Borrowed UTF-8 text wrapper that streams via `textFragment` (external reference)
/// rather than `textFragmentComputed`.
pub struct OuterRefText {
    pub data: []const u8,

    pub static fn init(data: []const u8): OuterRefText {
        return OuterRefText { data: data };
    }

    pub fn streamRef(s: *DynStream): SvalResult {
        const r1 = s.textBegin(_.data.len);
        if (!r1.ok) return r1;
        const r2 = s.textFragment(_.data);
        if (!r2.ok) return r2;
        return s.textEnd();
    }

    pub fn asValueRef(): ValueRef {
        return ValueRef.init(unsafe { @ptrCast(&_) }, outerRefTextStream);
    }
}

/// Borrowed binary byte slice wrapper that streams via `binaryFragment` (external reference).
pub struct OuterRefBinary {
    pub data: []const u8,

    pub static fn init(data: []const u8): OuterRefBinary {
        return OuterRefBinary { data: data };
    }

    pub fn streamRef(s: *DynStream): SvalResult {
        const r1 = s.binaryBegin(_.data.len);
        if (!r1.ok) return r1;
        const r2 = s.binaryFragment(_.data);
        if (!r2.ok) return r2;
        return s.binaryEnd();
    }
}

fn svalValueStreamRef(ctx: *const anyopaque, s: *DynStream): SvalResult {
    const val: *const SvalValue = unsafe { @ptrCast(@alignCast(ctx)) };
    return val.streamTo(s);
}

fn outerRefTextStream(ctx: *const anyopaque, s: *DynStream): SvalResult {
    const t: *const OuterRefText = unsafe { @ptrCast(@alignCast(ctx)) };
    return t.streamRef(s);
}

/// Stream a `ValueRef` through a `DynStream` (mirrors `sval_ref::stream_ref`).
pub fn streamRef(s: *DynStream, val: ValueRef): SvalResult {
    return val.streamRef(s);
}

/// Wrap an `sval::SvalValue` in a `Ref` (mirrors `sval_ref::to_ref`).
pub fn toRef(val: *const SvalValue): Ref {
    return Ref.init(val);
}
