// Sequence, constant-size array, and tuple streaming for `ValueRef`.
// Ported 1:1 from crates.io/sval_ref@2.22.0 src/seq.rs.

import {
    SvalResult,
    CONSTANT_SIZE,
    VALUE_OFFSET,
    Index,
    DynStream,
} from "../../sval/src/index.cp";
import { ValueRef, streamRef } from "./value_ref.cp";

/// Stream a slice of `ValueRef` elements as an `sval` sequence (`[T]`).
pub fn streamRefSlice(s: *DynStream, items: []const ValueRef): SvalResult {
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    for (i of 0..items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = streamRef(s, items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
    }
    return s.seqEnd();
}

/// Stream a fixed-size array of `ValueRef` elements tagged with `tags::CONSTANT_SIZE` (`[T; N]`).
pub fn streamRefArray(s: *DynStream, items: []const ValueRef): SvalResult {
    const r0 = s.taggedBegin(CONSTANT_SIZE, null, null);
    if (!r0.ok) return r0;
    const r1 = s.seqBegin(items.len);
    if (!r1.ok) return r1;
    for (i of 0..items.len) {
        const r2 = s.seqValueBegin();
        if (!r2.ok) return r2;
        const r3 = streamRef(s, items[i]);
        if (!r3.ok) return r3;
        const r4 = s.seqValueEnd();
        if (!r4.ok) return r4;
    }
    const r5 = s.seqEnd();
    if (!r5.ok) return r5;
    return s.taggedEnd(CONSTANT_SIZE, null, null);
}

/// Stream a tuple of `ValueRef` elements (up to arbitrary arity, matching Rust's 1..=16 tuples)
/// with `Index.offset(i)` (`VALUE_OFFSET` tag) for each slot.
pub fn streamRefTuple(s: *DynStream, items: []const ValueRef): SvalResult {
    const r1 = s.tupleBegin(null, null, null, items.len);
    if (!r1.ok) return r1;
    for (i of 0..items.len) {
        const idx = Index.fromUsize(@intCast(i)).withTag(VALUE_OFFSET);
        const r2 = s.tupleValueBegin(null, idx);
        if (!r2.ok) return r2;
        const r3 = streamRef(s, items[i]);
        if (!r3.ok) return r3;
        const r4 = s.tupleValueEnd(null, idx);
        if (!r4.ok) return r4;
    }
    return s.tupleEnd(null, null, null);
}

/// Convenience helper for streaming a 1-tuple `(T0,)`.
pub fn streamRefTuple1(s: *DynStream, a: ValueRef): SvalResult {
    const items: [1]ValueRef = [a];
    return streamRefTuple(s, items[0..]);
}

/// Convenience helper for streaming a 2-tuple `(T0, T1)`.
pub fn streamRefTuple2(s: *DynStream, a: ValueRef, b: ValueRef): SvalResult {
    const items: [2]ValueRef = [a, b];
    return streamRefTuple(s, items[0..]);
}

/// Convenience helper for streaming a 3-tuple `(T0, T1, T2)`.
pub fn streamRefTuple3(s: *DynStream, a: ValueRef, b: ValueRef, c: ValueRef): SvalResult {
    const items: [3]ValueRef = [a, b, c];
    return streamRefTuple(s, items[0..]);
}

/// Convenience helper for streaming a 4-tuple `(T0, T1, T2, T3)`.
pub fn streamRefTuple4(s: *DynStream, a: ValueRef, b: ValueRef, c: ValueRef, d: ValueRef): SvalResult {
    const items: [4]ValueRef = [a, b, c, d];
    return streamRefTuple(s, items[0..]);
}

/// Wrapper struct implementing `ValueRef` over a slice of `ValueRef` elements (`[T]` / `Vec<T>`).
pub struct ValueRefSlice {
    pub items: []const ValueRef,

    pub static fn init(items: []const ValueRef): ValueRefSlice {
        return ValueRefSlice { items: items };
    }

    pub fn streamRef(s: *DynStream): SvalResult {
        return streamRefSlice(s, _.items);
    }

    pub fn asValueRef(ptr: *const ValueRefSlice): ValueRef {
        return ValueRef.init(unsafe { @ptrCast(ptr) }, valueRefSliceStream);
    }
}

/// Wrapper struct implementing `ValueRef` over a constant-size array of `ValueRef` elements (`[T; N]`).
pub struct ValueRefArray {
    pub items: []const ValueRef,

    pub static fn init(items: []const ValueRef): ValueRefArray {
        return ValueRefArray { items: items };
    }

    pub fn streamRef(s: *DynStream): SvalResult {
        return streamRefArray(s, _.items);
    }

    pub fn asValueRef(ptr: *const ValueRefArray): ValueRef {
        return ValueRef.init(unsafe { @ptrCast(ptr) }, valueRefArrayStream);
    }
}

/// Wrapper struct implementing `ValueRef` over a tuple of `ValueRef` elements.
pub struct ValueRefTuple {
    pub items: []const ValueRef,

    pub static fn init(items: []const ValueRef): ValueRefTuple {
        return ValueRefTuple { items: items };
    }

    pub fn streamRef(s: *DynStream): SvalResult {
        return streamRefTuple(s, _.items);
    }

    pub fn asValueRef(ptr: *const ValueRefTuple): ValueRef {
        return ValueRef.init(unsafe { @ptrCast(ptr) }, valueRefTupleStream);
    }
}

fn valueRefSliceStream(ctx: *const anyopaque, s: *DynStream): SvalResult {
    const w: *const ValueRefSlice = unsafe { @ptrCast(@alignCast(ctx)) };
    return w.streamRef(s);
}

fn valueRefArrayStream(ctx: *const anyopaque, s: *DynStream): SvalResult {
    const w: *const ValueRefArray = unsafe { @ptrCast(@alignCast(ctx)) };
    return w.streamRef(s);
}

fn valueRefTupleStream(ctx: *const anyopaque, s: *DynStream): SvalResult {
    const w: *const ValueRefTuple = unsafe { @ptrCast(@alignCast(ctx)) };
    return w.streamRef(s);
}
