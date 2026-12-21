// Source: npm/bs-logger@0.2.6 (https://github.com/huafu/bs-logger, MIT) | Upstream LOC: 632 -> CP LOC: 655 (103.6%)
const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    LEVEL_TRACE, LEVEL_DEBUG, LEVEL_INFO, LEVEL_WARN, LEVEL_ERROR, LEVEL_FATAL, LEVEL_MIN,
    LogLevels, LogLevelNames, LogLevelValues, LogLevelsScale,
    logLevelNameFor, logLevelUpperFor, parseLogLevel
} from "./level.cp";
import { LogContexts, ContextEntry, LogContext } from "./context.cp";
import {
    LogMessage, LogFormatterFn, NamedFormatter, FormatterRegistry,
    formatSimple, formatJson
} from "./formatter.cp";
import {
    DEFAULT_LOG_TARGET, TargetKind, LogTargetMock, LogTarget, parseLogTargets
} from "./target.cp";

pub {
    LEVEL_TRACE, LEVEL_DEBUG, LEVEL_INFO, LEVEL_WARN, LEVEL_ERROR, LEVEL_FATAL, LEVEL_MIN,
    LogLevels, LogLevelNames, LogLevelValues, LogLevelsScale,
    logLevelNameFor, logLevelUpperFor, parseLogLevel,
    LogContexts, ContextEntry, LogContext,
    LogMessage, LogFormatterFn, NamedFormatter, FormatterRegistry,
    formatSimple, formatJson,
    DEFAULT_LOG_TARGET, TargetKind, LogTargetMock, LogTarget, parseLogTargets
};

let g_last_sequence: u64 = 0;

pub fn resetSequence(next: u64) {
    g_last_sequence = if (next > 0) next - 1 else 0;
}

pub fn lastSequenceNumber(): u64 {
    return g_last_sequence;
}

pub type LogTranslatorFn = *const fn (std.mem.Allocator, *LogMessage): anyerror!void;

pub struct LoggerOptions {
    context: ([]const ContextEntry)? = null,
    targets_spec: string? = null,
    mock_target: (*LogTargetMock)? = null,
    translate: LogTranslatorFn? = null,
    time_ms: i64 = 0,
}

pub struct Logger {
    base_context: LogContext,
    targets: std.ArrayList(LogTarget),
    translate: LogTranslatorFn?,
    fixed_time: i64,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.base_context.deinit(alloc);
        for (i of 0.._.targets.items.len) _.targets.items[i].deinit(alloc);
        _.targets.deinit(alloc);
    }

    pub fn child(alloc: std.mem.Allocator, extra: []const ContextEntry): !Logger {
        let ctx = try _.base_context.clone(alloc);
        errdefer ctx.deinit(alloc);
        try ctx.mergeSlice(alloc, extra);
        let tgts = ManagedVec<LogTarget>.init(alloc);
        errdefer {
            for (i of 0..tgts.items.len) tgts.items[i].deinit(alloc);
            tgts.deinit();
        }
        for (t of _.targets.items) {
            try tgts.push(LogTarget {
                path: try unsafe { alloc.dupe(u8, t.path) },
                kind: t.kind,
                append: t.append,
                min_level: t.min_level,
                format_name: try unsafe { alloc.dupe(u8, t.format_name) },
                formatter: t.formatter,
                mock: t.mock,
            });
        }
        return Logger {
            base_context: ctx,
            targets: tgts,
            translate: _.translate,
            fixed_time: _.fixed_time,
        };
    }

    pub fn childWithTranslator(alloc: std.mem.Allocator, tr: LogTranslatorFn): !Logger {
        let out = try _.child(alloc, &[]);
        out.translate = tr;
        return out;
    }

    pub fn log(alloc: std.mem.Allocator, level: i32?, extra: []const ContextEntry, text: string): !void {
        if (_.targets.items.len == 0) return;
        g_last_sequence += 1;
        const seq = g_last_sequence;

        let any_dest = false;
        for (t of _.targets.items) {
            if (level == null || level.? >= t.min_level) {
                any_dest = true;
                break;
            }
        }
        if (!any_dest) return;

        let ctx = try _.base_context.clone(alloc);
        errdefer ctx.deinit(alloc);
        try ctx.mergeSlice(alloc, extra);
        if (level != null) ctx.log_level = level;

        let msg = LogMessage {
            context: ctx,
            time: _.fixed_time,
            sequence: seq,
            text: try unsafe { alloc.dupe(u8, text) },
        };
        defer msg.deinit(alloc);

        if (tr := _.translate) {
            try tr(alloc, &msg);
        }

        for (t of _.targets.items) {
            if (level != null && level.? < t.min_level) continue;
            if (t.kind == .Mock) {
                if (m := t.mock) try m.record(alloc, &msg);
            } else {
                const formatted = try t.formatter(alloc, &msg);
                defer { unsafe { alloc.free(formatted); } }
            }
        }
    }

    pub fn trace(alloc: std.mem.Allocator, text: string): !void {
        try _.log(alloc, LEVEL_TRACE, &[], text);
    }

    pub fn debug(alloc: std.mem.Allocator, text: string): !void {
        try _.log(alloc, LEVEL_DEBUG, &[], text);
    }

    pub fn info(alloc: std.mem.Allocator, text: string): !void {
        try _.log(alloc, LEVEL_INFO, &[], text);
    }

    pub fn warn(alloc: std.mem.Allocator, text: string): !void {
        try _.log(alloc, LEVEL_WARN, &[], text);
    }

    pub fn err(alloc: std.mem.Allocator, text: string): !void {
        try _.log(alloc, LEVEL_ERROR, &[], text);
    }

    pub fn fatal(alloc: std.mem.Allocator, text: string): !void {
        try _.log(alloc, LEVEL_FATAL, &[], text);
    }
}

pub fn createLogger(alloc: std.mem.Allocator, reg: *const FormatterRegistry, opts: LoggerOptions): !Logger {
    let ctx = LogContext.init();
    errdefer ctx.deinit(alloc);
    if (entries := opts.context) try ctx.mergeSlice(alloc, entries);

    let targets = ManagedVec<LogTarget>.init(alloc);
    errdefer {
        for (i of 0..targets.items.len) targets.items[i].deinit(alloc);
        targets.deinit();
    }
    if (mock := opts.mock_target) {
        try targets.push(LogTarget {
            path: try unsafe { alloc.dupe(u8, "mock") },
            kind: .Mock,
            append: false,
            min_level: mock.min_level,
            format_name: try unsafe { alloc.dupe(u8, "mock") },
            formatter: formatSimple,
            mock: mock,
        });
    } else {
        const spec = opts.targets_spec ?? DEFAULT_LOG_TARGET;
        targets = try parseLogTargets(alloc, spec, reg);
    }

    return Logger {
        base_context: ctx,
        targets: targets,
        translate: opts.translate,
        fixed_time: opts.time_ms,
    };
}

pub fn createLoggerMock(alloc: std.mem.Allocator, reg: *const FormatterRegistry, mock: *LogTargetMock, entries: []const ContextEntry): !Logger {
    return try createLogger(alloc, reg, LoggerOptions {
        context: entries,
        mock_target: mock,
    });
}
