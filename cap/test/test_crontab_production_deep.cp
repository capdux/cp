// Source: cp/cap/test/test_crontab_production_deep.cp
const std = @import("std");
import { test, expect_eq } from "cap:test";
import cap from "cap";
import { CronError, DateTime, CronExpr } from "cap:conf";

test("crontab: step, range, list, and named months/weekdays", () => {
    const cron = CronExpr.parse("*/15 9-17 * NOV MON-FRI")?;
    // 2026-11-23 is Monday
    const mon = DateTime{ year: 2026, month: 11, day: 23, hour: 9, minute: 15 };
    expect_eq(mon.weekday(), 1);
    expect_eq(cron.matches(mon), true);

    // 2026-11-21 is Saturday
    const sat = DateTime{ year: 2026, month: 11, day: 21, hour: 9, minute: 15 };
    expect_eq(sat.weekday(), 6);
    expect_eq(cron.matches(sat), false);
});

test("crontab: nextAfter across day/month/leap-year boundaries", () => {
    const cron = CronExpr.parse("30 0 29 2 *")?;
    const start = DateTime{ year: 2026, month: 11, day: 21, hour: 12, minute: 0 };
    if (next := cron.nextAfter(start)) {
        expect_eq(next.year, 2028);
        expect_eq(next.month, 2);
        expect_eq(next.day, 29);
        expect_eq(next.hour, 0);
        expect_eq(next.minute, 30);
    } else {
        expect_eq(true, false);
    }
});

test("crontab: macros @daily, @hourly, @weekly and POSIX OR semantics", () => {
    const daily = CronExpr.parse("@daily")?;
    expect_eq(daily.matches(DateTime{ year: 2026, month: 1, day: 1, hour: 0, minute: 0 }), true);
    expect_eq(daily.matches(DateTime{ year: 2026, month: 1, day: 1, hour: 0, minute: 1 }), false);

    // 1st of month OR Friday
    const or_cron = CronExpr.parse("0 12 1 * FRI")?;
    // 2026-11-01 is Sunday, 1st of month
    expect_eq(or_cron.matches(DateTime{ year: 2026, month: 11, day: 1, hour: 12, minute: 0 }), true);
    // 2026-11-20 is Friday
    expect_eq(or_cron.matches(DateTime{ year: 2026, month: 11, day: 20, hour: 12, minute: 0 }), true);
});

test("crontab: fromUnixSeconds and error guards", () => {
    const dt = DateTime.fromUnixSeconds(0);
    expect_eq(dt.year, 1970);
    expect_eq(dt.month, 1);
    expect_eq(dt.day, 1);

    let e1 = false;
    * = CronExpr.parse("* * * *") catch |e| {
        e1 = e == CronError.InvalidFieldCount;
    };
    expect_eq(e1, true);

    let e2 = false;
    * = CronExpr.parse("60 * * * *") catch |e| {
        e2 = e == CronError.OutOfRange;
    };
    expect_eq(e2, true);

    let e3 = false;
    * = CronExpr.parse("*/0 * * * *") catch |e| {
        e3 = e == CronError.InvalidStep;
    };
    expect_eq(e3, true);

    let e4 = false;
    * = CronExpr.parse("5-2 * * * *") catch |e| {
        e4 = e == CronError.InvalidRange;
    };
    expect_eq(e4, true);
});

test("crontab: cap.crontab dynamic mount", () => {
    const cron = cap.conf.CronExpr.parse("@hourly")?;
    if (next := cron.nextAfter(cap.conf.DateTime{ year: 2026, month: 5, day: 10, hour: 14, minute: 45 })) {
        expect_eq(next.hour, 15);
        expect_eq(next.minute, 0);
    } else {
        expect_eq(true, false);
    }
});
