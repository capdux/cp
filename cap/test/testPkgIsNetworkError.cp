// Tests for is-network-error (npm/is-network-error@1.3.2)
import { test, expect } from "cap:test";
import { isNetworkError, ErrorInfo, NETWORK_ERROR_MESSAGES } from "is-network-error";

test("is-network-error: detects Chrome, Firefox, Safari, Undici, Deno, Bun, CF Workers", () => {
    expect(NETWORK_ERROR_MESSAGES.len == 8).toBe(true);
    expect(isNetworkError(ErrorInfo.typeError("Failed to fetch", "at fetch"))).toBe(true);
    expect(isNetworkError(ErrorInfo.typeError("Failed to fetch (example.com)", "at fetch"))).toBe(true);
    expect(isNetworkError(ErrorInfo.typeError("fetch failed", "at undici"))).toBe(true);
    expect(isNetworkError(ErrorInfo.typeError("NetworkError when attempting to fetch resource.", "at ff"))).toBe(true);
    expect(isNetworkError(ErrorInfo.typeError("error sending request for url (https://x.io)", "at deno"))).toBe(true);
    expect(isNetworkError(ErrorInfo.typeError("Load failed", null))).toBe(true);
    expect(isNetworkError(ErrorInfo.typeError("Load failed", "at user.js:1"))).toBe(false);
    expect(isNetworkError(ErrorInfo {
        is_error: true,
        name: "TypeError",
        message: "Load failed (example.com)",
        stack: "sentry",
        sentry_captured: true,
    })).toBe(true);
    expect(isNetworkError(ErrorInfo {
        is_error: true,
        name: "Error",
        message: "fetch failed",
        stack: null,
        sentry_captured: false,
    })).toBe(false);
});
