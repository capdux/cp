// Source: crates.io/failure@0.1.8 (https://github.com/rust-lang-nursery/failure, MIT OR Apache-2.0) | Upstream LOC: 1858 -> CP LOC: 2216 (119.3%)
//
// Ergonomic error-handling library ported from crates.io/failure@0.1.8.
// Exports Fail, FailNode, AsFail, BoxStd, Backtrace, InternalBacktrace, BacktraceFrame,
// Causes, Error, SmallError, Context, StringContext, ErrorMessage, Compat,
// Fallible, ContextResult, CompatResult, SyncFailure, and bail/ensure/formatErr helpers.

export {
    GENERAL_BACKTRACE,
    FAILURE_BACKTRACE,
    EnvVal,
    EnvLookupFn,
    setBacktraceEnabledOverride,
    resetBacktraceCache,
    isBacktraceEnabledWith,
    isBacktraceEnabled,
    BacktraceFrame,
    InternalBacktrace,
    Backtrace,
} from "./backtrace.cp";

export {
    typeIdOfName,
    typeIdOf,
    Fail,
    FailNode,
    BoxStd,
    AsFail,
} from "./fail.cp";

export {
    Causes,
    findRootCause,
    iterChain,
    iterCauses,
    formatCauseChain,
    formatCauseChainToBuf,
} from "./causes.cp";

export {
    COMPAT_DEFAULT_DESCRIPTION,
    Compat,
} from "./compat.cp";

export {
    CONTEXT_TYPE_NAME,
    ContextFailureTag,
    ContextFailure,
    Context,
    StringContext,
} from "./context.cp";

export {
    ErrorImpl,
    Error,
    FailureError,
} from "./error.cp";

export {
    SmallErrorInner,
    SmallError,
} from "./small_error.cp";

export {
    ERROR_MESSAGE_TYPE_NAME,
    ErrorMessage,
    errMsg,
    formatErr,
    bail,
    bailFmt,
    ensure,
    ensureFmt,
} from "./error_message.cp";

export {
    ResultExtError,
    ContextResult,
    CompatResult,
    Fallible,
    ensureFallible,
} from "./result_ext.cp";

export {
    SyncFailure,
    SyncError,
} from "./sync_failure.cp";
