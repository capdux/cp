// Source: crates.io/error-chain@0.12.4 (https://github.com/rust-lang-nursery/error-chain, MIT/Apache-2.0) | Upstream LOC: 2001 -> CP LOC: 1613 (80.6%)
// Ergonomic chained error handling with backtraces, DisplayChain, and quick_main.
// Pure CP port of crates.io/error-chain@0.12.4.

export {
    BacktraceFrame,
    Backtrace,
    setBacktraceEnabledOverride,
    isBacktraceEnabled,
    InternalBacktrace,
} from "./backtrace.cp";

export {
    ErrorKindTag,
    ForeignErrorInfo,
    CustomErrorVariant,
    ErrorKind,
} from "./kind.cp";

export {
    ErrorNode,
    State,
    Iter,
} from "./state.cp";

export {
    ChainRuntimeError,
    ChainError,
    DisplayChain,
    ChainResult,
    bailErr,
    bailKind,
    ensure,
    ensureKind,
} from "./chain.cp";

export {
    ForeignLinkSpec,
    ChainLinkSpec,
    CustomErrorSpec,
    ErrorChainDef,
} from "./registry.cp";

export {
    ExitCode,
    QuickMainOutcome,
    runQuickMainWithBuf,
    runQuickMain,
} from "./quick_main.cp";

export {
    CodegenOptions,
    ErrorChainCodegen,
} from "./codegen.cp";

export {
    buildInnerExampleDef,
    buildOuterExampleDef,
    MockError,
} from "./example_generated.cp";
