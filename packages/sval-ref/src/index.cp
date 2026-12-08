// Source: crates.io/sval_ref@2.22.0 (https://github.com/sval-rs/sval, Apache-2.0 OR MIT) | Upstream LOC: 464 -> CP LOC: 446 (96.1%)
//
// A variant of `sval::Value` for types that store borrowed references internally.
// Ported 1:1 from crates.io/sval_ref@2.22.0 (src/lib.rs, src/seq.rs).

import {
    StreamRefFn,
    ValueRef,
    Ref,
    OuterRefText,
    OuterRefBinary,
    streamRef,
    toRef,
} from "./value_ref.cp";
import {
    streamRefSlice,
    streamRefArray,
    streamRefTuple,
    streamRefTuple1,
    streamRefTuple2,
    streamRefTuple3,
    streamRefTuple4,
    ValueRefSlice,
    ValueRefArray,
    ValueRefTuple,
} from "./seq.cp";

export {
    StreamRefFn,
    ValueRef,
    Ref,
    OuterRefText,
    OuterRefBinary,
    streamRef,
    toRef,
    streamRefSlice,
    streamRefArray,
    streamRefTuple,
    streamRefTuple1,
    streamRefTuple2,
    streamRefTuple3,
    streamRefTuple4,
    ValueRefSlice,
    ValueRefArray,
    ValueRefTuple,
};
