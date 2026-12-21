// Source: npm/logform@2.7.0 (https://github.com/winstonjs/logform, MIT) | Upstream LOC: 966 -> CP LOC: 886 (91.7%)
const std = @import("std");
import {
    LogformError,
    LEVEL_SYMBOL,
    MESSAGE_SYMBOL,
    SPLAT_SYMBOL,
    LevelDef,
    NPM_LEVELS,
    CLI_LEVELS,
    SYSLOG_LEVELS,
    FieldKind,
    FieldEntry,
    LogInfo,
    AnsiPair,
    lookupAnsiColor,
} from "./info.cp";
import {
    ColorMapEntry,
    ColorizeOptions,
    UncolorizeOptions,
    LabelOptions,
    TimestampOptions,
    PadLevelsOptions,
    MetadataOptions,
    ErrorsOptions,
    JsonOptions,
    PrettyPrintOptions,
    MsState,
    applyAlign,
    colorizeString,
    applyColorize,
    applyUncolorize,
    applyLabel,
    applyTimestamp,
    applyMs,
    getLongestLevel,
    paddingForLevel,
    applyPadLevels,
    applyMetadata,
    applyErrors,
    applySplat,
    applySimple,
    applyJson,
    applyLogstash,
    applyPrettyPrint,
    applyCli,
} from "./formats.cp";

export {
    LogformError,
    LEVEL_SYMBOL,
    MESSAGE_SYMBOL,
    SPLAT_SYMBOL,
    LevelDef,
    NPM_LEVELS,
    CLI_LEVELS,
    SYSLOG_LEVELS,
    FieldKind,
    FieldEntry,
    LogInfo,
    AnsiPair,
    lookupAnsiColor,
    ColorMapEntry,
    ColorizeOptions,
    UncolorizeOptions,
    LabelOptions,
    TimestampOptions,
    PadLevelsOptions,
    MetadataOptions,
    ErrorsOptions,
    JsonOptions,
    PrettyPrintOptions,
    MsState,
    applyAlign,
    colorizeString,
    applyColorize,
    applyUncolorize,
    applyLabel,
    applyTimestamp,
    applyMs,
    getLongestLevel,
    paddingForLevel,
    applyPadLevels,
    applyMetadata,
    applyErrors,
    applySplat,
    applySimple,
    applyJson,
    applyLogstash,
    applyPrettyPrint,
    applyCli,
};

pub type PrintfFn = *const fn (std.mem.Allocator, *const LogInfo) anyerror![]u8;
pub type TransformFn = *const fn (std.mem.Allocator, *LogInfo) anyerror!bool;

pub enum FormatKind {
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
    custom,
}

pub struct FormatStep {
    kind: FormatKind,
    colorize_opts: ColorizeOptions = ColorizeOptions {},
    uncolorize_opts: UncolorizeOptions = UncolorizeOptions {},
    label_opts: LabelOptions = LabelOptions {},
    timestamp_opts: TimestampOptions = TimestampOptions {},
    pad_opts: PadLevelsOptions = PadLevelsOptions {},
    metadata_opts: MetadataOptions = MetadataOptions {},
    errors_opts: ErrorsOptions = ErrorsOptions {},
    json_opts: JsonOptions = JsonOptions {},
    pretty_opts: PrettyPrintOptions = PrettyPrintOptions {},
    ms_state: (*MsState)? = null,
    ms_now: i64 = 0,
    printf_fn: PrintfFn? = null,
    custom_fn: TransformFn? = null,

    pub fn transform(alloc: std.mem.Allocator, info: *LogInfo): bool! {
        if (info.dropped) return false;
        switch (_.kind) {
            .align_fmt => try applyAlign(alloc, info),
            .colorize => try applyColorize(alloc, info, _.colorize_opts),
            .uncolorize => try applyUncolorize(alloc, info, _.uncolorize_opts),
            .label => try applyLabel(alloc, info, _.label_opts),
            .timestamp => try applyTimestamp(alloc, info, _.timestamp_opts),
            .ms => {
                if (st := _.ms_state) try applyMs(alloc, info, st, _.ms_now);
            },
            .pad_levels => try applyPadLevels(alloc, info, _.pad_opts),
            .metadata => try applyMetadata(alloc, info, _.metadata_opts),
            .errors => try applyErrors(alloc, info, _.errors_opts),
            .splat => try applySplat(alloc, info),
            .simple => try applySimple(alloc, info),
            .json => try applyJson(alloc, info, _.json_opts),
            .logstash => try applyLogstash(alloc, info),
            .pretty_print => try applyPrettyPrint(alloc, info, _.pretty_opts),
            .cli => try applyCli(alloc, info, _.colorize_opts, _.pad_opts),
            .printf => {
                if (pf := _.printf_fn) {
                    const out = try pf(alloc, info);
                    defer { unsafe { alloc.free(out); } }
                    try info.setRendered(alloc, out);
                }
            },
            .custom => {
                if (cf := _.custom_fn) {
                    const keep = try cf(alloc, info);
                    if (!keep) { info.dropped = true; return false; }
                }
            },
        }
        return !info.dropped;
    }
}

pub struct Cascade {
    steps: []const FormatStep,

    pub fn transform(alloc: std.mem.Allocator, info: *LogInfo): bool! {
        for (i of 0.._.steps.len) {
            const keep = try _.steps[i].transform(alloc, info);
            if (!keep) return false;
        }
        return true;
    }
}

pub fn alignFormat(): FormatStep { return FormatStep { kind: .align_fmt }; }
pub fn colorize(opts: ColorizeOptions): FormatStep { return FormatStep { kind: .colorize, colorize_opts: opts }; }
pub fn uncolorize(opts: UncolorizeOptions): FormatStep { return FormatStep { kind: .uncolorize, uncolorize_opts: opts }; }
pub fn label(opts: LabelOptions): FormatStep { return FormatStep { kind: .label, label_opts: opts }; }
pub fn timestamp(opts: TimestampOptions): FormatStep { return FormatStep { kind: .timestamp, timestamp_opts: opts }; }
pub fn msFormat(state: *MsState, now_ms: i64): FormatStep { return FormatStep { kind: .ms, ms_state: state, ms_now: now_ms }; }
pub fn padLevels(opts: PadLevelsOptions): FormatStep { return FormatStep { kind: .pad_levels, pad_opts: opts }; }
pub fn metadata(opts: MetadataOptions): FormatStep { return FormatStep { kind: .metadata, metadata_opts: opts }; }
pub fn errors(opts: ErrorsOptions): FormatStep { return FormatStep { kind: .errors, errors_opts: opts }; }
pub fn splat(): FormatStep { return FormatStep { kind: .splat }; }
pub fn simple(): FormatStep { return FormatStep { kind: .simple }; }
pub fn json(opts: JsonOptions): FormatStep { return FormatStep { kind: .json, json_opts: opts }; }
pub fn logstash(): FormatStep { return FormatStep { kind: .logstash }; }
pub fn prettyPrint(opts: PrettyPrintOptions): FormatStep { return FormatStep { kind: .pretty_print, pretty_opts: opts }; }
pub fn cli(color_opts: ColorizeOptions, pad_opts: PadLevelsOptions): FormatStep {
    return FormatStep { kind: .cli, colorize_opts: color_opts, pad_opts: pad_opts };
}
pub fn printf(f: PrintfFn): FormatStep { return FormatStep { kind: .printf, printf_fn: f }; }
pub fn createFormat(f: TransformFn): FormatStep { return FormatStep { kind: .custom, custom_fn: f }; }
pub fn combine(steps: []const FormatStep): Cascade { return Cascade { steps: steps }; }
