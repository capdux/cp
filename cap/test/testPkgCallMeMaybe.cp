// Tests for call-me-maybe (npm/call-me-maybe@1.0.2)
import { test, expect } from "cap:test";
import { SettledResult, maybe } from "call-me-maybe";

let last_err: ([]const u8)? = null;
let last_val: ([]const u8)? = null;
let cb_calls: usize = 0;

fn recordCb(err_msg: ([]const u8)?, value: ([]const u8)?) {
    last_err = err_msg;
    last_val = value;
    cb_calls += 1;
}

test("call-me-maybe: returns settled result when callback is null", () => {
    const res = maybe(null, SettledResult.fulfilled("hello"));
    expect(res != null).toBe(true);
    if (r := res) {
        expect(r.ok).toBe(true);
        expect(r.value).toBe("hello");
    }
});

test("call-me-maybe: invokes callback on fulfillment and rejection", () => {
    cb_calls = 0;
    last_err = null;
    last_val = null;
    const r1 = maybe(&recordCb, SettledResult.fulfilled("ok-data"));
    expect(r1 == null).toBe(true);
    expect(cb_calls).toBe(1);
    expect(last_err == null).toBe(true);
    if (v := last_val) expect(v).toBe("ok-data");

    const r2 = maybe(&recordCb, SettledResult.rejected("boom"));
    expect(r2 == null).toBe(true);
    expect(cb_calls).toBe(2);
    expect(last_val == null).toBe(true);
    if (e := last_err) expect(e).toBe("boom");
});
