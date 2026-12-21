// WorkDoneProgress & Partial Result Progress Reporters
// Ported from vscode-languageserver@11.0.2 (lib/common/progress.js)

const std = @import("std");
import {
    ProgressToken,
    CancellationToken,
    CancellationTokenSource,
    WorkDoneProgress,
    WorkDoneProgressBegin,
    WorkDoneProgressReport,
    WorkDoneProgressEnd,
    encodeLspNotification,
    writeJsonEscaped,
    listWriter,
} from "../../vscode-languageserver-protocol/src/index.cp";

pub enum ProgressState {
    idle,
    active,
    ended,
    cancelled,
}

pub struct ProgressNotificationRecord {
    token: ProgressToken;
    payload_json: []u8;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.payload_json); }
    }
}

pub struct WorkDoneProgressReporter {
    allocator: std.mem.Allocator;
    token: ProgressToken;
    state: ProgressState = .idle;
    cancellable: bool = false;
    last_percentage: u32? = null;
    cancellation: CancellationTokenSource;
    notifications: std.ArrayList(ProgressNotificationRecord);

    pub static fn init(allocator: std.mem.Allocator, token: ProgressToken): WorkDoneProgressReporter {
        return WorkDoneProgressReporter{
            .allocator = allocator,
            .token = token,
            .cancellation = CancellationTokenSource.init(),
            .notifications = std.ArrayList(ProgressNotificationRecord).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.notifications.items.len) : (i += 1) {
            _.notifications.items[i].deinit();
        }
        _.notifications.deinit(_.allocator);
        _.cancellation.dispose();
    }

    fn recordProgress(*_, value_json: []const u8): void! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(_.allocator);
        let w = listWriter(&buf, _.allocator);
        try w.writeAll("{\"token\":");
        try _.token.formatJson(w);
        try w.writeAll(",\"value\":");
        try w.writeAll(value_json);
        try w.writeByte('}');
        try _.notifications.append(_.allocator, ProgressNotificationRecord{
            .token = _.token,
            .payload_json = try buf.toOwnedSlice(_.allocator),
            .allocator = _.allocator,
        });
    }

    pub fn begin(*_, title: []const u8, percentage: u32?, message: ([]const u8)?, cancellable: bool?): void! {
        if (_.state != .idle) { return; }
        _.state = .active;
        _.cancellable = cancellable orelse false;
        let clamped_pct: u32? = null;
        if (p := percentage) {
            clamped_pct = if (p > 100) 100 else p;
            _.last_percentage = clamped_pct;
        }
        const begin_val = WorkDoneProgressBegin{
            .title = title,
            .cancellable = cancellable,
            .message = message,
            .percentage = clamped_pct,
        };
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        try begin_val.writeJson(listWriter(&buf, _.allocator));
        try _.recordProgress(buf.items);
    }

    pub fn report(*_, percentage: u32?, message: ([]const u8)?, cancellable: bool?): void! {
        if (_.state != .active) { return; }
        let clamped_pct: u32? = null;
        if (p := percentage) {
            clamped_pct = if (p > 100) 100 else p;
            _.last_percentage = clamped_pct;
        }
        const rep = WorkDoneProgressReport{
            .cancellable = cancellable,
            .message = message,
            .percentage = clamped_pct,
        };
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        try rep.writeJson(listWriter(&buf, _.allocator));
        try _.recordProgress(buf.items);
    }

    pub fn done(*_, message: ([]const u8)?): void! {
        if (_.state != .active) { return; }
        _.state = .ended;
        const end_val = WorkDoneProgressEnd{ .message = message };
        let buf = std.ArrayList(u8).empty;
        defer buf.deinit(_.allocator);
        try end_val.writeJson(listWriter(&buf, _.allocator));
        try _.recordProgress(buf.items);
    }

    pub fn cancel(*_) {
        if (_.state == .active) {
            _.state = .cancelled;
            _.cancellation.cancel();
        }
    }

    pub fn isCancelled(): bool {
        return _.cancellation.isCancelled();
    }

    pub fn notificationCount(): usize {
        return _.notifications.items.len;
    }

    pub fn encodeLastFrame(alloc: std.mem.Allocator): ([]u8)? {
        if (_.notifications.items.len == 0) { return null; }
        const last = _.notifications.items[_.notifications.items.len - 1];
        return encodeLspNotification(alloc, WorkDoneProgress.method, last.payload_json) catch null;
    }
}

pub struct ResultProgressReporter {
    allocator: std.mem.Allocator;
    token: ProgressToken;
    chunks: std.ArrayList([]u8);

    pub static fn init(allocator: std.mem.Allocator, token: ProgressToken): ResultProgressReporter {
        return ResultProgressReporter{
            .allocator = allocator,
            .token = token,
            .chunks = std.ArrayList([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.chunks.items.len) : (i += 1) {
            unsafe { _.allocator.free(_.chunks.items[i]); }
        }
        _.chunks.deinit(_.allocator);
    }

    pub fn report(*_, value_json: []const u8): void! {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(_.allocator);
        let w = listWriter(&buf, _.allocator);
        try w.writeAll("{\"token\":");
        try _.token.formatJson(w);
        try w.writeAll(",\"value\":");
        try w.writeAll(value_json);
        try w.writeByte('}');
        try _.chunks.append(_.allocator, try buf.toOwnedSlice(_.allocator));
    }

    pub fn count(): usize {
        return _.chunks.items.len;
    }
}

pub struct ProgressManager {
    allocator: std.mem.Allocator;
    next_token_id: i64 = 1;
    reporters: std.ArrayList(WorkDoneProgressReporter);

    pub static fn init(allocator: std.mem.Allocator): ProgressManager {
        return ProgressManager{
            .allocator = allocator,
            .reporters = std.ArrayList(WorkDoneProgressReporter).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.reporters.items.len) : (i += 1) {
            _.reporters.items[i].deinit();
        }
        _.reporters.deinit(_.allocator);
    }

    pub fn createWorkDoneProgress(*_): (*WorkDoneProgressReporter)! {
        const tok = ProgressToken.fromInt(_.next_token_id);
        _.next_token_id += 1;
        try _.reporters.append(_.allocator, WorkDoneProgressReporter.init(_.allocator, tok));
        return &_.reporters.items[_.reporters.items.len - 1];
    }

    pub fn attachWorkDoneProgress(*_, token: ProgressToken): (*WorkDoneProgressReporter)! {
        try _.reporters.append(_.allocator, WorkDoneProgressReporter.init(_.allocator, token));
        return &_.reporters.items[_.reporters.items.len - 1];
    }

    pub fn cancelByToken(*_, token: ProgressToken): bool {
        let i: usize = 0;
        while (i < _.reporters.items.len) : (i += 1) {
            if (_.reporters.items[i].token.eql(token)) {
                _.reporters.items[i].cancel();
                return true;
            }
        }
        return false;
    }

    pub fn activeCount(): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.reporters.items.len) : (i += 1) {
            if (_.reporters.items[i].state == .active) {
                n += 1;
            }
        }
        return n;
    }
}
