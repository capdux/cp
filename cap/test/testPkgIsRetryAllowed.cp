// Tests for is-retry-allowed (npm/is-retry-allowed@3.0.0)
import { test, expect } from "cap:test";
import { isRetryAllowed, denyList } from "is-retry-allowed";

test("is-retry-allowed: allows null and unknown or transient error codes", () => {
    expect(isRetryAllowed(null)).toBe(true);
    expect(isRetryAllowed("")).toBe(true);
    expect(isRetryAllowed("ETIMEDOUT")).toBe(true);
    expect(isRetryAllowed("ECONNRESET")).toBe(true);
    expect(isRetryAllowed("ECONNREFUSED")).toBe(true);
    expect(isRetryAllowed("EPIPE")).toBe(true);
    expect(isRetryAllowed("CUSTOM_ERROR")).toBe(true);
});

test("is-retry-allowed: denies network and SSL denyList codes", () => {
    expect(denyList.len).toBe(30);
    expect(isRetryAllowed("ENOTFOUND")).toBe(false);
    expect(isRetryAllowed("ENETUNREACH")).toBe(false);
    expect(isRetryAllowed("CERT_HAS_EXPIRED")).toBe(false);
    expect(isRetryAllowed("DEPTH_ZERO_SELF_SIGNED_CERT")).toBe(false);
    expect(isRetryAllowed("SELF_SIGNED_CERT_IN_CHAIN")).toBe(false);
    expect(isRetryAllowed("HOSTNAME_MISMATCH")).toBe(false);
    expect(isRetryAllowed("OUT_OF_MEM")).toBe(false);

    for (code of denyList) {
        expect(isRetryAllowed(code)).toBe(false);
    }
});
