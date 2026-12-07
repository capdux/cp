// Source: crates.io/dialoguer@0.12.1 (https://github.com/console-rs/dialoguer, MIT) | Upstream LOC: 4265 -> CP LOC: 5067 (118.8%)
// Pure CP 1:1 port of crates.io/dialoguer@0.12.1: interactive command line prompts, themes,
// paging, history, completion, validation, fuzzy matching, and external editor integration.

export {
    DialoguerErrorKind,
    DialoguerError,
    DialoguerResult,
    KeyKind,
    Key,
    ParsedKey,
    parseKeyBytes,
} from "./error.cp";

export {
    AnsiColor,
    AnsiStyle,
    hasAnsi,
    stripAnsi,
    StyledText,
    writeStyledSlice,
    writeStyledChar,
    charDisplayWidth,
    measureTextWidth,
    TermSize,
    TermTarget,
    Term,
} from "./term.cp";

export {
    SkimScoreConfig,
    CaseMatching,
    FuzzyMatchResult,
    SkimMatcher,
} from "./fuzzy.cp";

export {
    PagingInfo,
    SimpleTheme,
    ColorfulTheme,
    ThemeKind,
    Theme,
    overflowLines,
    TermThemeRenderer,
} from "./theme.cp";

export {
    BasicHistory,
    HistoryReadFn,
    HistoryWriteFn,
    History,
    NO_SELECTION,
    Paging,
    CompletionFn,
    Completion,
    PrefixCompletion,
    InputValidatorFn,
    PasswordValidatorFn,
    Validator,
    PasswordValidator,
    Editor,
    trimTrailingNewlines,
    splitShellWords,
} from "./support.cp";

export {
    Confirm,
    Input,
    Password,
} from "./prompts_text.cp";

export {
    Select,
    MultiSelect,
    FuzzySelect,
    Sort,
} from "./prompts_select.cp";
