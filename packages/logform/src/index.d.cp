// Type definitions for CP

import { LogformError, LEVEL_SYMBOL, MESSAGE_SYMBOL, SPLAT_SYMBOL, LevelDef, NPM_LEVELS, CLI_LEVELS, SYSLOG_LEVELS, FieldKind, FieldEntry, LogInfo, AnsiPair, lookupAnsiColor } from "./info.cp";
import { ColorMapEntry, ColorizeOptions, UncolorizeOptions, LabelOptions, TimestampOptions, PadLevelsOptions, MetadataOptions, ErrorsOptions, JsonOptions, PrettyPrintOptions, MsState, applyAlign, colorizeString, applyColorize, applyUncolorize, applyLabel, applyTimestamp, applyMs, getLongestLevel, paddingForLevel, applyPadLevels, applyMetadata, applyErrors, applySplat, applySimple, applyJson, applyLogstash, applyPrettyPrint, applyCli } from "./formats.cp";
export enum FormatKind {
    align_fmt,
    colorize,
    uncolorize,
    label,
    timestamp,
    ms,
    pad_levels,
    metadata,
    errors,
    splat,
    simple,
    json,
    logstash,
    pretty_print,
    cli,
    printf,
    custom
}

export class FormatStep {
    kind: FormatKind,
    colorize_opts: ColorizeOptions,
    uncolorize_opts: UncolorizeOptions,
    label_opts: LabelOptions,
    timestamp_opts: TimestampOptions,
    pad_opts: PadLevelsOptions,
    metadata_opts: MetadataOptions,
    errors_opts: ErrorsOptions,
    json_opts: JsonOptions,
    pretty_opts: PrettyPrintOptions,
    ms_state: (&mut MsState)?,
    ms_now: i64,
    printf_fn: PrintfFn?,
    custom_fn: TransformFn?,
    fn transform(alloc: std.mem.Allocator, info: &mut LogInfo): !bool;
}

export class Cascade {
    steps: &[]FormatStep,
    fn transform(alloc: std.mem.Allocator, info: &mut LogInfo): !bool;
}

export fn alignFormat(): FormatStep;
export fn colorize(opts: ColorizeOptions): FormatStep;
export fn uncolorize(opts: UncolorizeOptions): FormatStep;
export fn label(opts: LabelOptions): FormatStep;
export fn timestamp(opts: TimestampOptions): FormatStep;
export fn msFormat(state: &mut MsState, now_ms: i64): FormatStep;
export fn padLevels(opts: PadLevelsOptions): FormatStep;
export fn metadata(opts: MetadataOptions): FormatStep;
export fn errors(opts: ErrorsOptions): FormatStep;
export fn splat(): FormatStep;
export fn simple(): FormatStep;
export fn json(opts: JsonOptions): FormatStep;
export fn logstash(): FormatStep;
export fn prettyPrint(opts: PrettyPrintOptions): FormatStep;
export fn cli(color_opts: ColorizeOptions, pad_opts: PadLevelsOptions): FormatStep;
export fn printf(f: PrintfFn): FormatStep;
export fn createFormat(f: TransformFn): FormatStep;
export fn combine(steps: &[]FormatStep): Cascade;
