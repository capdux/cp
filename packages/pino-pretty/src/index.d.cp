// Type definitions for CP

import { DATE_FORMAT, DATE_FORMAT_SIMPLE, MESSAGE_KEY, LEVEL_KEY, LEVEL_LABEL, TIMESTAMP_KEY, ERROR_LIKE_KEYS, LOGGER_KEYS, LEVEL_TRACE, LEVEL_DEBUG, LEVEL_INFO, LEVEL_WARN, LEVEL_ERROR, LEVEL_FATAL, CustomLevelEntry, CustomColorEntry, LevelLabelData, defaultLevelLabel, defaultLevelNumber, isLoggerKey } from "./constants.cp";
import { AnsiCodes, Colorizer, lookupAnsiColor, wrapAnsi, getColorizer, colorizeLevel, colorizeMessage, colorizeGreyMessage, colorizeProperty, stripAnsi } from "./colors.cp";
import { stripUnsafeControlChars, splitPropertyKey, freeSplitKeys, joinLinesWithIndentation, getPropertyValue, hasLogProperty, deleteLogProperty, setLogProperty, filterLog, parseCustomLevels, parseCustomColors, interpretConditionals, formatTime, epochMsToUtcParts, isValidEpochMs } from "./utils.cp";
import { PrettyOptions, PrettyContext, parseFactoryOptions, prettyContextDeinit, parseCliArgs } from "./options.cp";
import { prettifyTime, prettifyLevel, prettifyMetadata, prettifyMessage, prettifyError, prettifyErrorLog, prettifyObject } from "./formatters.cp";
import { DestinationConfig, CliConfig, buildSafeSonicBoom, parseDestinationSpec, applyJsonConfig, parseFullCli, defaultRcFileNames, isBooleanOptionFlag, cliHelpText } from "./cli.cp";
export class PrettyFactory {
    ctx: PrettyContext,
}

export fn prettyFactory(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;
export fn prettyFactoryDeinit(factory: &mut PrettyFactory, allocator: std.mem.Allocator);
export fn extractNumericLevel(logObj: &std.json.ObjectMap, ctx: &PrettyContext, allocator: std.mem.Allocator): !i64?;
export fn isScalarJson(val: std.json.Value): bool;
export fn prettyLine(allocator: std.mem.Allocator, factory: &PrettyFactory, inputLine: string): !string?;
export fn prettyStream(allocator: std.mem.Allocator, factory: &PrettyFactory, ndjsonInput: string): !string;
export fn build(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory;
