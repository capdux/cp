// Source: crates.io/archery@1.2.3 (https://github.com/orium/archery, MIT) | Upstream LOC: 1219 -> CP LOC: 1039 (85.2%)
//
// `archery` offers an abstraction over the atomicity of reference-counting pointers:
// - `RcK`: non-atomic reference counting (`alloc::rc::Rc`)
// - `ArcK`: atomic reference counting with weak counts (`alloc::sync::Arc`)
// - `ArcTK`: triomphe-style atomic reference counting without weak counts (`triomphe::Arc`)
// - `SharedPointer<T, P>`: parameterized shared smart pointer with CoW (`makeMut`),
//   unique access (`getMut`), `tryUnwrap`, `ptrEq`, `clone`, and deterministic `deinit`.

export {
    PointerKindTag,
    ErasedPtr,
} from "./erased_ptr.cp";

export {
    RcInner,
    RcBox,
    RcK,
    RcKindOps,
} from "./rc.cp";

export {
    ArcInner,
    ArcBox,
    ArcK,
    ArcKindOps,
} from "./arc.cp";

export {
    ArcTInner,
    ArcTBox,
    ArcTK,
    ArcTKindOps,
} from "./arct.cp";

export {
    TryUnwrapResult,
    SharedPointer,
    CrossKind,
} from "./shared_pointer.cp";
