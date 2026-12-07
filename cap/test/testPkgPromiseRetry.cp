// Tests for promise-retry (npm/promise-retry@2.0.1)
import { test, expect } from "cap:test";
import { strEq } from "cap:ascii";
import { promiseRetry, RetryOptions, AttemptOutcome, isRetryError, EPROMISERETRY } from "promise-retry";

fn succeedOnThird(target: u32, attempt: u32): AttemptOutcome(i32) {
    if (attempt < target) {
        return AttemptOutcome(i32) { .retry = "transient" };
    }
    return AttemptOutcome(i32) { .ok = 200 };
}

fn alwaysRetry(_: u32, _: u32): AttemptOutcome(i32) {
    return AttemptOutcome(i32) { .retry = "still down" };
}

fn immediateFail(_: u32, _: u32): AttemptOutcome(i32) {
    return AttemptOutcome(i32) { .fail = "fatal error" };
}

test("promise-retry: succeeds after retries with exponential backoff", () => {
    const opts = RetryOptions {
        retries: 5,
        min_timeout_ms: 100,
        max_timeout_ms: 1000,
        factor_num: 200,
        factor_den: 100,
    };
    const res = promiseRetry(i32, u32, opts, 3, succeedOnThird);
    expect(res.isOk()).toBe(true);
    expect(res.value.?).toBe(200);
    expect(res.attempts).toBe(3);
    // attempt 1 -> delay 100ms, attempt 2 -> delay 200ms => total 300ms
    expect(res.total_delay_ms).toBe(300);
});

test("promise-retry: exhausts retries and returns last retry error", () => {
    const opts = RetryOptions { retries: 2, min_timeout_ms: 50 };
    const res = promiseRetry(i32, u32, opts, 0, alwaysRetry);
    expect(res.isOk()).toBe(false);
    expect(res.attempts).toBe(3);
    expect(strEq(res.err_msg.?, "still down")).toBe(true);
    expect(res.total_delay_ms).toBe(150); // 50 + 100
});

test("promise-retry: non-retry error aborts immediately and isRetryError", () => {
    const opts = RetryOptions { retries: 5, min_timeout_ms: 100 };
    const res = promiseRetry(i32, u32, opts, 0, immediateFail);
    expect(res.isOk()).toBe(false);
    expect(res.attempts).toBe(1);
    expect(res.total_delay_ms).toBe(0);
    expect(strEq(res.err_msg.?, "fatal error")).toBe(true);

    expect(isRetryError(EPROMISERETRY)).toBe(true);
    expect(isRetryError("OTHER")).toBe(false);
});
