// Source: npm/concurrently@10.1.0 (https://github.com/open-cli-tools/concurrently, MIT) | Upstream LOC: 2624 -> CP LOC: 2166 (82.5%)
export {
    DEFAULT_INPUT_TARGET,
    HANDLE_INPUT,
    MAX_PROCESSES,
    HIDE,
    SHOW,
    PREFIX,
    PREFIX_COLORS,
    PREFIX_LENGTH,
    RAW,
    RESTART_TRIES,
    RESTART_DELAY,
    SUCCESS,
    TIMESTAMP_FORMAT,
    TIMINGS,
    PASSTHROUGH_ARGUMENTS,
    ConcurrentlyError,
    KillOthersOn,
    ConcurrentlyOptions,
    escapeRegExp,
    stripJsonc,
    normalizeCliCommand,
} from "./defaults.cp";
export {
    DateTime,
    DateFormatter,
} from "./date_format.cp";
export {
    ACCEPTABLE_CONSOLE_COLORS,
    PrefixColorSelector,
    ansiCodeForToken,
    applyAnsiColor,
} from "./prefix_color.cp";
export {
    CommandInfo,
    stripOuterQuotes,
    expandShortcut,
    expandWildcard,
    expandArguments,
} from "./command_parser.cp";
export {
    CommandState,
    TimingInfo,
    CloseEvent,
    Command,
    CompletionListener,
    matchesCommandId,
    sortCloseEventsByEndTime,
} from "./command.cp";
export {
    OutputWriter,
    LoggerOptions,
    Logger,
    shortenText,
} from "./logger.cp";
export {
    RestartPolicy,
    RoutedInput,
    ExecOutcome,
    CommandExecutor,
    ConcurrentlyResult,
    CommandSpec,
    computeMaxPrefixLength,
    shouldKillOthers,
    killOtherCommands,
    killAllCommands,
    routeInput,
    formatExitMessage,
    formatErrorMessage,
    formatTimingsTable,
    runConcurrently,
} from "./flow_control.cp";
export {
    SpawnOptions,
    ParsedCliArgs,
    getDefaultShell,
    getSpawnOptions,
    extractScriptNamesFromJsonc,
    readPackageJsonScripts,
    splitCsv,
    parseCliArgs,
} from "./cli.cp";
export {
    StreamEventKind,
    StreamEvent,
    EventSubscriber,
    EventBus,
    OutputErrorHandler,
    UTF8_CODEPAGE,
    ConsoleCodepageState,
    parseChcpOutput,
    countRunningCommands,
} from "./observables.cp";
