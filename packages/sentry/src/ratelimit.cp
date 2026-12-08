// Sentry RateLimiter, RateLimitTimeout, HTTP-date parsing, and ClientReportRecorder.
// Faithful 1:1 port of `crates.io/sentry@0.49.6/src/transports/ratelimit/{mod.rs,timeout.rs}`.

const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";
import { Envelope, EnvelopeItem, EnvelopeItemKind, nowUnixMs } from "./protocol.cp";

pub const DEFAULT_RATE_LIMIT_DELAY_MS: i64 = 60_000;

pub enum ClientReportReason {
    QueueOverflow,
    CacheOverflow,
    RatelimitBackoff,
    NetworkError,
    SampleRate,
    BeforeSend,
    EventProcessor,
    SendError,
    InternalError,

    pub fn asStr(): []const u8 {
        if (_ == ClientReportReason.QueueOverflow) return "queue_overflow";
        if (_ == ClientReportReason.CacheOverflow) return "cache_overflow";
        if (_ == ClientReportReason.RatelimitBackoff) return "ratelimit_backoff";
        if (_ == ClientReportReason.NetworkError) return "network_error";
        if (_ == ClientReportReason.SampleRate) return "sample_rate";
        if (_ == ClientReportReason.BeforeSend) return "before_send";
        if (_ == ClientReportReason.EventProcessor) return "event_processor";
        if (_ == ClientReportReason.SendError) return "send_error";
        return "internal_error";
    }
}

pub enum RateLimitingCategory {
    Any,
    Error,
    Session,
    Transaction,
    Attachment,
    LogItem,
    TraceMetric,

    pub fn asStr(): []const u8 {
        if (_ == RateLimitingCategory.Any) return "any";
        if (_ == RateLimitingCategory.Error) return "error";
        if (_ == RateLimitingCategory.Session) return "session";
        if (_ == RateLimitingCategory.Transaction) return "transaction";
        if (_ == RateLimitingCategory.Attachment) return "attachment";
        if (_ == RateLimitingCategory.LogItem) return "log_item";
        return "trace_metric";
    }

    pub static fn fromStr(s: []const u8): RateLimitingCategory? {
        if (std.mem.eql(u8, s, "error")) return RateLimitingCategory.Error;
        if (std.mem.eql(u8, s, "session")) return RateLimitingCategory.Session;
        if (std.mem.eql(u8, s, "transaction")) return RateLimitingCategory.Transaction;
        if (std.mem.eql(u8, s, "attachment")) return RateLimitingCategory.Attachment;
        if (std.mem.eql(u8, s, "log_item")) return RateLimitingCategory.LogItem;
        if (std.mem.eql(u8, s, "trace_metric")) return RateLimitingCategory.TraceMetric;
        return null;
    }

    pub static fn fromEnvelopeItemKind(kind: EnvelopeItemKind): RateLimitingCategory {
        if (kind == EnvelopeItemKind.Event) return RateLimitingCategory.Error;
        if (kind == EnvelopeItemKind.Session) return RateLimitingCategory.Session;
        if (kind == EnvelopeItemKind.Transaction) return RateLimitingCategory.Transaction;
        if (kind == EnvelopeItemKind.Attachment) return RateLimitingCategory.Attachment;
        if (kind == EnvelopeItemKind.Logs) return RateLimitingCategory.LogItem;
        if (kind == EnvelopeItemKind.Metrics) return RateLimitingCategory.TraceMetric;
        return RateLimitingCategory.Any;
    }
}

pub struct DiscardedEvent {
    pub reason: ClientReportReason,
    pub category: RateLimitingCategory,
    pub quantity: u64,
}

pub struct ClientReportRecorder {
    pub alloc: std.mem.Allocator,
    pub outcomes: std.ArrayList(DiscardedEvent),

    pub static fn new(alloc: std.mem.Allocator): ClientReportRecorder {
        return ClientReportRecorder { alloc: alloc, outcomes: std.ArrayList(DiscardedEvent).empty };
    }

    pub fn deinit(*_) {
        _.outcomes.deinit(_.alloc);
    }

    pub fn recordLost(*_, reason: ClientReportReason, category: RateLimitingCategory, quantity: u64) {
        if (quantity == 0) return;
        let i: usize = 0;
        while (i < _.outcomes.items.len) {
            if (_.outcomes.items[i].reason == reason && _.outcomes.items[i].category == category) {
                _.outcomes.items[i].quantity += quantity;
                return;
            }
            i += 1;
        }
        _.outcomes.append(_.alloc, DiscardedEvent {
            reason: reason, category: category, quantity: quantity,
        }) catch {};
    }

    pub fn recordLostItem(*_, item: *const EnvelopeItem, reason: ClientReportReason) {
        if (item.kind == EnvelopeItemKind.ClientReport) return;
        const cat = RateLimitingCategory.fromEnvelopeItemKind(item.kind);
        const qty: u64 = if (item.item_count == 0) 1 else item.item_count as u64;
        _.recordLost(reason, cat, qty);
    }

    pub fn recordLostEnvelope(*_, envelope: *const Envelope, reason: ClientReportReason) {
        let i: usize = 0;
        while (i < envelope.items.items.len) {
            _.recordLostItem(&envelope.items.items[i], reason);
            i += 1;
        }
    }

    pub fn totalDiscarded(): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.outcomes.items.len) {
            total += _.outcomes.items[i].quantity;
            i += 1;
        }
        return total;
    }

    pub fn discardedForReason(reason: ClientReportReason): u64 {
        let total: u64 = 0;
        let i: usize = 0;
        while (i < _.outcomes.items.len) {
            if (_.outcomes.items[i].reason == reason) total += _.outcomes.items[i].quantity;
            i += 1;
        }
        return total;
    }

    pub fn clear(*_) {
        _.outcomes.clearRetainingCapacity();
    }
}

/// The time (Unix epoch ms) until which a rate limit is active (monotonic extend-only).
pub struct RateLimitTimeout {
    pub until_ms: i64?,

    pub static fn none(): RateLimitTimeout {
        return RateLimitTimeout { until_ms: null };
    }

    pub fn update(*_, until_ms: i64) {
        if (cur := _.until_ms) {
            if (until_ms > cur) _.until_ms = until_ms;
        } else {
            _.until_ms = until_ms;
        }
    }

    pub fn remainingMs(now_ms: i64): u64? {
        const until = _.until_ms orelse return null;
        if (until <= now_ms) return null;
        return (until - now_ms) as u64;
    }
}

fn parseMonth(s: []const u8): i32? {
    if (eqIgnoreCase(s, "Jan")) return 1;
    if (eqIgnoreCase(s, "Feb")) return 2;
    if (eqIgnoreCase(s, "Mar")) return 3;
    if (eqIgnoreCase(s, "Apr")) return 4;
    if (eqIgnoreCase(s, "May")) return 5;
    if (eqIgnoreCase(s, "Jun")) return 6;
    if (eqIgnoreCase(s, "Jul")) return 7;
    if (eqIgnoreCase(s, "Aug")) return 8;
    if (eqIgnoreCase(s, "Sep")) return 9;
    if (eqIgnoreCase(s, "Oct")) return 10;
    if (eqIgnoreCase(s, "Nov")) return 11;
    if (eqIgnoreCase(s, "Dec")) return 12;
    return null;
}

fn daysFromCivilUtc(year_in: i64, month_in: i64, day_in: i64): i64 {
    const y = if (month_in <= 2) year_in - 1 else year_in;
    const era = @divFloor(y, 400);
    const yoe = y - era * 400;
    const m_adj = if (month_in > 2) month_in - 3 else month_in + 9;
    const doy = @divTrunc(153 * m_adj + 2, 5) + day_in - 1;
    const doe = yoe * 365 + @divTrunc(yoe, 4) - @divTrunc(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

/// Parse an RFC 7231 IMF-fixdate (`Wed, 21 Oct 2015 07:28:00 GMT`) into Unix epoch ms.
pub fn parseHttpDateMs(header: []const u8): i64? {
    const s = trim(header);
    if (s.len < 25) return null;
    const comma = std.mem.indexOfScalar(u8, s, ',') orelse return null;
    let it = std.mem.tokenizeScalar(u8, trim(s[comma + 1 ..]), ' ');
    const day = std.fmt.parseInt(i64, it.next() orelse return null, 10) catch return null;
    const mon = parseMonth(it.next() orelse return null) orelse return null;
    const year = std.fmt.parseInt(i64, it.next() orelse return null, 10) catch return null;
    const time_s = it.next() orelse return null;
    if (day < 1 || day > 31 || year < 1970 || time_s.len != 8 || time_s[2] != ':' || time_s[5] != ':') return null;
    const hour = std.fmt.parseInt(i64, time_s[0..2], 10) catch return null;
    const min = std.fmt.parseInt(i64, time_s[3..5], 10) catch return null;
    const sec = std.fmt.parseInt(i64, time_s[6..8], 10) catch return null;
    if (hour < 0 || hour > 23 || min < 0 || min > 59 || sec < 0 || sec > 60) return null;
    return (daysFromCivilUtc(year, mon as i64, day) * 86400 + hour * 3600 + min * 60 + sec) * 1000;
}

fn timeAfterMs(now_ms: i64, duration_ms: i64): i64 {
    const res = @addWithOverflow(now_ms, duration_ms);
    if (res[1] != 0) {
        const def = @addWithOverflow(now_ms, DEFAULT_RATE_LIMIT_DELAY_MS);
        return if (def[1] != 0) now_ms else def[0];
    }
    return res[0];
}

fn parseSecondsCeilMs(s: []const u8): i64? {
    const t = trim(s);
    if (t.len == 0) return null;
    const val = std.fmt.parseFloat(f64, t) catch return null;
    if (std.math.isNan(val) || std.math.isInf(val) || val < 0.0) return null;
    const ceiled = @ceil(val);
    if (ceiled > 1e12) return DEFAULT_RATE_LIMIT_DELAY_MS;
    return @as(i64, @intFromFloat(ceiled)) * 1000;
}

/// Utility that tracks per-category and global rate limits imposed by Sentry responses.
pub struct RateLimiter {
    pub global: RateLimitTimeout,
    pub error_limit: RateLimitTimeout,
    pub session: RateLimitTimeout,
    pub transaction: RateLimitTimeout,
    pub attachment: RateLimitTimeout,
    pub log_item: RateLimitTimeout,
    pub trace_metric: RateLimitTimeout,

    pub static fn new(): RateLimiter {
        return RateLimiter {
            global: RateLimitTimeout.none(), error_limit: RateLimitTimeout.none(),
            session: RateLimitTimeout.none(), transaction: RateLimitTimeout.none(),
            attachment: RateLimitTimeout.none(), log_item: RateLimitTimeout.none(),
            trace_metric: RateLimitTimeout.none(),
        };
    }

    pub fn updateFromRetryAfterAt(*_, header: []const u8, now_ms: i64) {
        let new_time: i64 = timeAfterMs(now_ms, DEFAULT_RATE_LIMIT_DELAY_MS);
        if (dur_ms := parseSecondsCeilMs(header)) {
            new_time = timeAfterMs(now_ms, dur_ms);
        } else if (epoch_ms := parseHttpDateMs(header)) {
            new_time = epoch_ms;
        }
        _.global.update(new_time);
    }

    pub fn updateFromRetryAfter(*_, header: []const u8) {
        _.updateFromRetryAfterAt(header, nowUnixMs());
    }

    pub fn updateFromSentryHeaderAt(*_, header: []const u8, now_ms: i64) {
        let group_it = std.mem.splitScalar(u8, header, ',');
        while (raw_group := group_it.next()) {
            const group = trim(raw_group);
            if (group.len == 0) continue;

            let parts = std.mem.splitScalar(u8, group, ':');
            const sec_str = parts.next() orelse continue;
            const categories = parts.next() orelse continue;
            const scope_val = parts.next() orelse continue;
            * = scope_val;

            const dur_ms = parseSecondsCeilMs(sec_str) orelse continue;
            const new_time = timeAfterMs(now_ms, dur_ms);

            if (categories.len == 0) _.global.update(new_time);

            let cat_it = std.mem.splitScalar(u8, categories, ';');
            while (cat_raw := cat_it.next()) {
                const cat = trim(cat_raw);
                if (std.mem.eql(u8, cat, "error")) {
                    _.error_limit.update(new_time);
                } else if (std.mem.eql(u8, cat, "session")) {
                    _.session.update(new_time);
                } else if (std.mem.eql(u8, cat, "transaction")) {
                    _.transaction.update(new_time);
                } else if (std.mem.eql(u8, cat, "attachment")) {
                    _.attachment.update(new_time);
                } else if (std.mem.eql(u8, cat, "log_item")) {
                    _.log_item.update(new_time);
                } else if (std.mem.eql(u8, cat, "trace_metric")) {
                    _.trace_metric.update(new_time);
                }
            }
        }
    }

    pub fn updateFromSentryHeader(*_, header: []const u8) {
        _.updateFromSentryHeaderAt(header, nowUnixMs());
    }

    pub fn updateFrom429At(*_, now_ms: i64) {
        _.global.update(timeAfterMs(now_ms, DEFAULT_RATE_LIMIT_DELAY_MS));
    }

    pub fn updateFrom429(*_) {
        _.updateFrom429At(nowUnixMs());
    }

    pub fn updateFromHeaders(*_, sentry_rate_limits: ([]const u8)?, retry_after: ([]const u8)?, status_code: u16, now_ms: i64) {
        if (sh := sentry_rate_limits) {
            _.updateFromSentryHeaderAt(sh, now_ms);
        } else if (ra := retry_after) {
            _.updateFromRetryAfterAt(ra, now_ms);
        } else if (status_code == 429) {
            _.updateFrom429At(now_ms);
        }
    }

    pub fn isDisabledAt(category: RateLimitingCategory, now_ms: i64): u64? {
        if (rem := _.global.remainingMs(now_ms)) return rem;
        if (category == RateLimitingCategory.Any) return _.global.remainingMs(now_ms);
        if (category == RateLimitingCategory.Error) return _.error_limit.remainingMs(now_ms);
        if (category == RateLimitingCategory.Session) return _.session.remainingMs(now_ms);
        if (category == RateLimitingCategory.Transaction) return _.transaction.remainingMs(now_ms);
        if (category == RateLimitingCategory.Attachment) return _.attachment.remainingMs(now_ms);
        if (category == RateLimitingCategory.LogItem) return _.log_item.remainingMs(now_ms);
        return _.trace_metric.remainingMs(now_ms);
    }

    pub fn isDisabled(category: RateLimitingCategory): u64? {
        return _.isDisabledAt(category, nowUnixMs());
    }

    pub fn isEnabledAt(category: RateLimitingCategory, now_ms: i64): bool {
        return _.isDisabledAt(category, now_ms) == null;
    }

    pub fn isEnabled(category: RateLimitingCategory): bool {
        return _.isDisabled(category) == null;
    }

    pub fn nextUpdate(now_ms: i64): u64? {
        let max_rem: u64 = 0;
        let active = false;
        const slots: [7]RateLimitTimeout = [
            _.global, _.error_limit, _.session, _.transaction,
            _.attachment, _.log_item, _.trace_metric,
        ];
        let i: usize = 0;
        while (i < 7) {
            if (rem := slots[i].remainingMs(now_ms)) {
                if (!active || rem > max_rem) {
                    max_rem = rem;
                    active = true;
                }
            }
            i += 1;
        }
        return if (active) max_rem else null;
    }

    pub fn filterAt(alloc: std.mem.Allocator, envelope: *const Envelope, recorder: (*ClientReportRecorder)?, now_ms: i64): !Envelope? {
        let filtered = Envelope.new(alloc);
        errdefer filtered.deinit();
        filtered.header = envelope.header;

        let i: usize = 0;
        while (i < envelope.items.items.len) {
            const item = &envelope.items.items[i];
            const cat = RateLimitingCategory.fromEnvelopeItemKind(item.kind);
            if (_.isEnabledAt(cat, now_ms)) {
                try filtered.items.append(alloc, try item.clone(alloc));
            } else if (rec := recorder) {
                rec.recordLostItem(item, ClientReportReason.RatelimitBackoff);
            }
            i += 1;
        }

        if (filtered.items.items.len == 0) {
            filtered.deinit();
            return null;
        }
        return filtered;
    }

    pub fn filterEnvelope(alloc: std.mem.Allocator, envelope: *const Envelope): !Envelope? {
        return try _.filterAt(alloc, envelope, null, nowUnixMs());
    }
}
