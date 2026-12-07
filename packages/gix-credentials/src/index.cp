// Source: crates.io/gix-credentials@0.43.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1401 -> CP LOC: 1362 (97.2%)
// Git credential helper protocol: Context, Action, Outcome, Program, Cascade, and wire codec.

export {
    CredentialsError,
    Credentials,
    Capability,
    ContextOptions,
    Context,
    isSecretField,
    validateField,
    parseGitBool,
} from "./protocol.cp";

export {
    ProgramKind,
    Program,
    MainAction,
    MainResult,
    quoteSingle,
    isAbsolutePath,
    runHelperMain,
} from "./program.cp";

export {
    Action,
    NextAction,
    HelperOutcome,
    Outcome,
    PromptMode,
    PromptOptions,
    HelperInvokerFn,
    Cascade,
    helperOutcomeToResult,
} from "./helper.cp";
