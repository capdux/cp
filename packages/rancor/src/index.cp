// Source: crates.io/rancor@0.1.3 (https://github.com/rkyv/rancor, MIT) | Upstream LOC: 989 -> CP LOC: 908 (91.8%)
//
// Zero-cost scalable error handling for rkyv: Failure, Panic, BoxedError, Strategy, Source, Trace.

import {
    ThinLayout,
    DynVtable,
    DynThinBox,
    ThinBox,
    OwnedStringBox,
    OWNED_STRING_VTABLE,
    boxString,
} from "./thin_box";
import {
    ErrorNode,
    BoxedError,
} from "./boxed_error";
import {
    NONE_ERROR_MESSAGE,
    FAILURE_MESSAGE,
    NoneError,
    Infallible,
    unreachableChecked,
    Panic,
    Failure,
    SourceKind,
    RancorError,
    Trace,
    Source,
    Strategy,
} from "./strategy";
import {
    Outcome,
    optionIntoError,
    optionIntoTrace,
    optionIntoWithTrace,
    fail,
} from "./result_ext";

/// Alias matching Rust `rancor::Error`.
pub type Error = RancorError;

export {
    ThinLayout,
    DynVtable,
    DynThinBox,
    ThinBox,
    OwnedStringBox,
    OWNED_STRING_VTABLE,
    boxString,
    ErrorNode,
    BoxedError,
    NONE_ERROR_MESSAGE,
    FAILURE_MESSAGE,
    NoneError,
    Infallible,
    unreachableChecked,
    Panic,
    Failure,
    SourceKind,
    RancorError,
    Error,
    Trace,
    Source,
    Strategy,
    Outcome,
    optionIntoError,
    optionIntoTrace,
    optionIntoWithTrace,
    fail,
};
