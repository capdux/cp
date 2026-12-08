// Source: crates.io/color-eyre@0.6.5 (https://github.com/eyre-rs/eyre, MIT OR Apache-2.0) | Upstream LOC: 2978 -> CP LOC: 2443 (82.0%)
// An error report handler for panics and eyre errors for colorful, consistent,
// and well-formatted error reports for all kinds of errors.
// Pure CP port of crates.io/color-eyre@0.6.5.

const std = @import("std");

export {
    ThemeColor,
    Style,
    IndentedWriter,
    HeaderWriter,
    EnvSection,
    writeSourceSnippet,
    stripAnsiCodes,
} from "./writers.cp";

export {
    HelpInfoKind,
    HelpSection,
    IndentedSection,
    SectionList,
} from "./section_help.cp";

export {
    IssueMetadataEntry,
    GithubIssueConfig,
    writePercentEncoded,
    percentEncodeAlloc,
} from "./section_github.cp";

export {
    Theme,
    Verbosity,
    Frame,
    FrameFilterFn,
    defaultFrameFilter,
    dependencyFrameFilter,
    Backtrace,
    ErrorKindTag,
    IssueFilterFn,
    PanicInfo,
    PanicReport,
    PanicHook,
    EyreHook,
    HooksPair,
    HookBuilder,
} from "./config.cp";

export {
    SpanEntry,
    SpanTrace,
    Location,
    Handler,
    Report,
    install,
    isInstalled,
    resetInstalled,
} from "./handler.cp";

import { Report } from "./handler.cp";
import { HookBuilder, HooksPair } from "./config.cp";

/// Convenience constructor mirroring `eyre::eyre!("...")`.
pub fn eyre(alloc: std.mem.Allocator, message: []const u8): !Report {
    return try Report.init(alloc, message);
}

/// Convenience constructor: build default hooks pair via `HookBuilder.init().intoHooks()`.
pub fn defaultHooks(alloc: std.mem.Allocator): !HooksPair {
    let builder = HookBuilder.init();
    defer builder.deinit(alloc);
    return try builder.intoHooks(alloc);
}
