// Core RoarrLogger and MockLogger implementation (npm/roarr@7.21.7)
const std = @import("std");
import { ManagedVec } from "cap:col";

import { realtimeMs } from "cap:sys";
import {
    ROARR_LOG_FORMAT_VERSION,
    LogLevels,
    ContextField,
    OwnedContextField,
    RoarrRecord,
    PrintfArg,
    RoarrGlobalState,
} from "./types";
import {
    serializeRecordWithBreadth,
    formatPrintf,
    buildOnceKey,
} from "./serializer";

pub struct RoarrLogger {
    pub allocator: std.mem.Allocator,
    pub state: RoarrGlobalState,
    pub is_mock: bool = false,
    pub fixed_time: i64? = null,
    context_fields: std.ArrayListUnmanaged(OwnedContextField) = .empty,
    written_lines: std.ArrayListUnmanaged([]u8) = .empty,
    recorded_items: std.ArrayListUnmanaged(RoarrRecord) = .empty,
    store_records: bool = true,

    pub static fn init(allocator: std.mem.Allocator): RoarrLogger {
        return RoarrLogger {
            allocator: allocator,
            state: RoarrGlobalState.init(allocator),
            is_mock: false,
            fixed_time: null,
            context_fields: .empty,
            written_lines: .empty,
            recorded_items: .empty,
            store_records: true,
        };
    }

    pub static fn initWithContext(allocator: std.mem.Allocator, fields: []const ContextField): !RoarrLogger {
        let logger = RoarrLogger.init(allocator);
        errdefer logger.deinit();
        for (f of fields) {
            try logger.upsertContextField(f);
        }
        return logger;
    }

    pub static fn initMock(allocator: std.mem.Allocator): RoarrLogger {
        let logger = RoarrLogger.init(allocator);
        logger.is_mock = true;
        return logger;
    }

    pub fn upsertContextField(*_, field: ContextField): !void {
        for (i of 0.._.context_fields.items.len) {
            if (std.mem.eql(u8, _.context_fields.items[i].key, field.key)) {
                _.context_fields.items[i].deinit(_.allocator);
                _.context_fields.items[i] = try OwnedContextField.fromField(_.allocator, field);
                return;
            }
        }
        const owned = try OwnedContextField.fromField(_.allocator, field);
        try _.context_fields.append(_.allocator, owned);
    }

    pub fn child(extra_fields: []const ContextField): !RoarrLogger {
        if (_.is_mock) {
            return RoarrLogger.initMock(_.allocator);
        }
        let c = RoarrLogger.init(_.allocator);
        errdefer c.deinit();
        c.state.enabled = _.state.enabled;
        c.state.min_level = _.state.min_level;
        c.state.max_breadth = _.state.max_breadth;
        c.state.max_depth = _.state.max_depth;
        c.fixed_time = _.fixed_time;
        c.store_records = _.store_records;
        for (f of _.context_fields.items) {
            const cloned = try f.clone(_.allocator);
            try c.context_fields.append(_.allocator, cloned);
        }
        for (ef of extra_fields) {
            try c.upsertContextField(ef);
        }
        return c;
    }

    pub fn getContext(): []const OwnedContextField {
        return _.context_fields.items;
    }

    pub fn setEnabled(*_, enabled: bool) {
        _.state.enabled = enabled;
    }

    pub fn setMinLevel(*_, level: u8) {
        _.state.min_level = level;
    }

    pub fn setFixedTime(*_, ts: i64?) {
        _.fixed_time = ts;
    }

    pub fn setSequenceRoot(*_, root: ([]const u8)?): !void {
        if (old := _.state.sequence_root) {
            unsafe { _.allocator.free(old); }
            _.state.sequence_root = null;
        }
        if (r := root) {
            _.state.sequence_root = try unsafe { _.allocator.dupe(u8, r) };
            _.state.nested_sequence = 0;
        }
    }

    pub fn emit(*_, level: u8, extra_fields: []const ContextField, msg: []const u8, args: []const PrintfArg): !void {
        if (_.is_mock || !_.state.enabled) return;
        if (level < _.state.min_level) return;

        let merged = ManagedVec<OwnedContextField>.init(_.allocator);
        errdefer {
            for (i of 0..merged.items.len) {
                merged.items[i].deinit(_.allocator);
            }
            merged.deinit();
        }

        for (f of _.context_fields.items) {
            const cloned = try f.clone(_.allocator);
            try merged.push(cloned);
        }

        for (ef of extra_fields) {
            let replaced = false;
            for (i of 0..merged.items.len) {
                if (std.mem.eql(u8, merged.items[i].key, ef.key)) {
                    merged.items[i].deinit(_.allocator);
                    merged.items[i] = try OwnedContextField.fromField(_.allocator, ef);
                    replaced = true;
                    break;
                }
            }
            if (!replaced) {
                const owned = try OwnedContextField.fromField(_.allocator, ef);
                try merged.push(owned);
            }
        }

        const level_field = ContextField.int("logLevel", @as(i64, level));
        let replaced_lvl = false;
        for (i of 0..merged.items.len) {
            if (std.mem.eql(u8, merged.items[i].key, "logLevel")) {
                merged.items[i].deinit(_.allocator);
                merged.items[i] = try OwnedContextField.fromField(_.allocator, level_field);
                replaced_lvl = true;
                break;
            }
        }
        if (!replaced_lvl) {
            try merged.push(try OwnedContextField.fromField(_.allocator, level_field));
        }

        const formatted = try formatPrintf(_.allocator, msg, args);
        errdefer { unsafe { _.allocator.free(formatted); } }

        const seq = try _.state.nextSequence();
        errdefer { unsafe { _.allocator.free(seq); } }

        const ts: i64 = _.fixed_time orelse realtimeMs();

        let rec = RoarrRecord {
            sequence: seq,
            time: ts,
            version: ROARR_LOG_FORMAT_VERSION,
            text: formatted,
            log_level: level,
            context_fields: merged,
        };

        const line = try serializeRecordWithBreadth(_.allocator, rec, _.state.max_breadth);
        errdefer { unsafe { _.allocator.free(line); } }
        try _.written_lines.append(_.allocator, line);

        if (_.store_records) {
            try _.recorded_items.append(_.allocator, rec);
        } else {
            rec.deinit(_.allocator);
        }
    }

    pub fn emitOnce(*_, level: u8, extra_fields: []const ContextField, msg: []const u8, args: []const PrintfArg): !void {
        if (_.is_mock || !_.state.enabled) return;
        const key = try buildOnceKey(_.allocator, level, msg, extra_fields);
        defer { unsafe { _.allocator.free(key); } }
        const inserted = try _.state.recordOnceKey(key);
        if (!inserted) return;
        try _.emit(level, extra_fields, msg, args);
    }

    pub fn log(*_, msg: []const u8): !void {
        try _.emit(LogLevels.info, &.{}, msg, &.{});
    }

    pub fn logCtx(*_, fields: []const ContextField, msg: []const u8): !void {
        try _.emit(LogLevels.info, fields, msg, &.{});
    }

    pub fn logFmt(*_, msg: []const u8, args: []const PrintfArg): !void {
        try _.emit(LogLevels.info, &.{}, msg, args);
    }

    pub fn trace(*_, msg: []const u8): !void {
        try _.emit(LogLevels.trace, &.{}, msg, &.{});
    }
    pub fn traceCtx(*_, fields: []const ContextField, msg: []const u8): !void {
        try _.emit(LogLevels.trace, fields, msg, &.{});
    }
    pub fn traceOnce(*_, msg: []const u8): !void {
        try _.emitOnce(LogLevels.trace, &.{}, msg, &.{});
    }

    pub fn debug(*_, msg: []const u8): !void {
        try _.emit(LogLevels.debug, &.{}, msg, &.{});
    }
    pub fn debugCtx(*_, fields: []const ContextField, msg: []const u8): !void {
        try _.emit(LogLevels.debug, fields, msg, &.{});
    }
    pub fn debugOnce(*_, msg: []const u8): !void {
        try _.emitOnce(LogLevels.debug, &.{}, msg, &.{});
    }

    pub fn info(*_, msg: []const u8): !void {
        try _.emit(LogLevels.info, &.{}, msg, &.{});
    }
    pub fn infoCtx(*_, fields: []const ContextField, msg: []const u8): !void {
        try _.emit(LogLevels.info, fields, msg, &.{});
    }
    pub fn infoFmt(*_, msg: []const u8, args: []const PrintfArg): !void {
        try _.emit(LogLevels.info, &.{}, msg, args);
    }
    pub fn infoOnce(*_, msg: []const u8): !void {
        try _.emitOnce(LogLevels.info, &.{}, msg, &.{});
    }

    pub fn warn(*_, msg: []const u8): !void {
        try _.emit(LogLevels.warn, &.{}, msg, &.{});
    }
    pub fn warnCtx(*_, fields: []const ContextField, msg: []const u8): !void {
        try _.emit(LogLevels.warn, fields, msg, &.{});
    }
    pub fn warnOnce(*_, msg: []const u8): !void {
        try _.emitOnce(LogLevels.warn, &.{}, msg, &.{});
    }

    pub fn err(*_, msg: []const u8): !void {
        try _.emit(LogLevels.err, &.{}, msg, &.{});
    }
    pub fn errCtx(*_, fields: []const ContextField, msg: []const u8): !void {
        try _.emit(LogLevels.err, fields, msg, &.{});
    }
    pub fn errOnce(*_, msg: []const u8): !void {
        try _.emitOnce(LogLevels.err, &.{}, msg, &.{});
    }

    pub fn fatal(*_, msg: []const u8): !void {
        try _.emit(LogLevels.fatal, &.{}, msg, &.{});
    }
    pub fn fatalCtx(*_, fields: []const ContextField, msg: []const u8): !void {
        try _.emit(LogLevels.fatal, fields, msg, &.{});
    }
    pub fn fatalOnce(*_, msg: []const u8): !void {
        try _.emitOnce(LogLevels.fatal, &.{}, msg, &.{});
    }

    pub fn lines(): []const []u8 {
        return _.written_lines.items;
    }

    pub fn records(): []const RoarrRecord {
        return _.recorded_items.items;
    }

    pub fn lastLine(): ([]const u8)? {
        if (_.written_lines.items.len == 0) return null;
        return _.written_lines.items[_.written_lines.items.len - 1];
    }

    pub fn clear(*_) {
        for (line of _.written_lines.items) {
            unsafe { _.allocator.free(line); }
        }
        _.written_lines.clearRetainingCapacity();
        for (i of 0.._.recorded_items.items.len) {
            _.recorded_items.items[i].deinit(_.allocator);
        }
        _.recorded_items.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        _.clear();
        _.written_lines.deinit(_.allocator);
        _.recorded_items.deinit(_.allocator);
        for (i of 0.._.context_fields.items.len) {
            _.context_fields.items[i].deinit(_.allocator);
        }
        _.context_fields.deinit(_.allocator);
        _.state.deinit();
    }
}

pub fn createLogger(allocator: std.mem.Allocator): RoarrLogger {
    return RoarrLogger.init(allocator);
}

pub fn createMockLogger(allocator: std.mem.Allocator): RoarrLogger {
    return RoarrLogger.initMock(allocator);
}
