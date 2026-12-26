// @agent/browser/recovery — Browser Context-Loss Error Classifier, Bounded Retry
// Recovery Runner & Pure Read-Only Human-Gate / Login-Wall Detector.
//
// Security Boundary:
//   `detectHumanGate` is strictly read-only pattern classification. Whenever a
//   login wall, MFA prompt, verification challenge, or consent gate is detected,
//   it emits `ActionDirective.AwaitHuman` so automation pauses cleanly and hands
//   control to a human user in a visible UI. It NEVER attempts to solve, click
//   through, wait out, or bypass any access control or verification gate.
//
// 100% Pure-CP, Zero-FFI, Zero `unsafe`, Strict-RAII (`~init()` / `deinit()`), 0 leaks.

const std = @import("std");
import { OwnedBytes } from "cap:col";

pub err RecoveryError {
    OutOfMemory,
    NonTransientFailure,
    RetriesExhausted,
}

// ============================================================================
// 1. Browser Failure Classification & Recovery Strategy
// ============================================================================

/// Recommended recovery action for a classified browser/CDP failure.
pub enum RecoveryStrategy: u8 {
    /// Unrecoverable error — fail fast and surface to caller.
    None = 0,
    /// Brief transient glitch — short backoff retry without full DOM refresh.
    ShortRetry = 1,
    /// Frame navigated or DOM node detached — re-capture A11y/DOM snapshot and retry.
    RefreshAndRetry = 2,
    /// Access control or human gate — pause automation and hand off to human user.
    AwaitHuman = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .ShortRetry => "short_retry",
            .RefreshAndRetry => "refresh_and_retry",
            .AwaitHuman => "await_human",
        };
    }
}

/// Structured browser/CDP failure categories inspired by browser-use `ax.py`.
pub enum BrowserFailureKind: u8 {
    Unknown = 0,
    ExecutionContextDestroyed = 1,
    NodeDetached = 2,
    TransientTimeout = 3,
    TargetClosed = 4,
    PermanentError = 5,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Unknown => "unknown",
            .ExecutionContextDestroyed => "execution_context_destroyed",
            .NodeDetached => "node_detached",
            .TransientTimeout => "transient_timeout",
            .TargetClosed => "target_closed",
            .PermanentError => "permanent_error",
        };
    }
}

/// Result of classifying a browser/CDP error message.
pub struct BrowserErrorClassification {
    pub kind: BrowserFailureKind = .Unknown,
    pub strategy: RecoveryStrategy = .None,
    pub retryable: bool = false,
    pub needs_refresh: bool = false,
    pub is_context_loss: bool = false,
    pub recommended_delay_ms: u32 = 0,
}

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        let j: usize = 0;
        let ok = true;
        while (j < needle.len) : (j += 1) {
            if (toLowerAscii(haystack[i + j]) != toLowerAscii(needle[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return true;
    }
    return false;
}

/// Returns true when `err_msg` matches a CDP navigation / execution-context loss error
/// (aligned with `browser-use` `ax.py` `CONTEXT_LOSS` patterns).
pub fn isContextLossError(err_msg: []const u8): bool {
    return containsIgnoreCase(err_msg, "Execution context was destroyed")
        || containsIgnoreCase(err_msg, "Execution context destroyed")
        || containsIgnoreCase(err_msg, "Cannot find context")
        || containsIgnoreCase(err_msg, "Cannot find default execution context")
        || containsIgnoreCase(err_msg, "Inspected target navigated")
        || containsIgnoreCase(err_msg, "Target closed")
        || containsIgnoreCase(err_msg, "No frame");
}

/// Classifies a CDP / headless-browser error message into a concrete `BrowserFailureKind`
/// and recovery policy (`RefreshAndRetry` vs `ShortRetry` vs unrecoverable `None`).
pub fn classifyBrowserError(err_msg: []const u8): BrowserErrorClassification {
    if (err_msg.len == 0) {
        return BrowserErrorClassification {};
    }

    // 1. Target / browser process closed -> unrecoverable (cannot retry on a dead target).
    if (
        containsIgnoreCase(err_msg, "Target closed")
        || containsIgnoreCase(err_msg, "Session closed")
        || containsIgnoreCase(err_msg, "Target crashed")
        || containsIgnoreCase(err_msg, "Browser has been closed")
        || containsIgnoreCase(err_msg, "detached from target")
    ) {
        return BrowserErrorClassification {
            kind: .TargetClosed,
            strategy: .None,
            retryable: false,
            needs_refresh: false,
            is_context_loss: true,
            recommended_delay_ms: 0,
        };
    }

    // 2. Execution context / frame navigation loss -> re-capture A11y/DOM snapshot & retry.
    if (
        containsIgnoreCase(err_msg, "Execution context was destroyed")
        || containsIgnoreCase(err_msg, "Execution context destroyed")
        || containsIgnoreCase(err_msg, "Cannot find context")
        || containsIgnoreCase(err_msg, "Cannot find default execution context")
        || containsIgnoreCase(err_msg, "Inspected target navigated")
        || containsIgnoreCase(err_msg, "No frame")
    ) {
        return BrowserErrorClassification {
            kind: .ExecutionContextDestroyed,
            strategy: .RefreshAndRetry,
            retryable: true,
            needs_refresh: true,
            is_context_loss: true,
            recommended_delay_ms: 50,
        };
    }

    // 3. Detached / stale DOM node -> re-index element refs & retry.
    if (
        containsIgnoreCase(err_msg, "Node is detached")
        || containsIgnoreCase(err_msg, "Target detached")
        || containsIgnoreCase(err_msg, "No node with given id")
        || containsIgnoreCase(err_msg, "Could not find node")
        || containsIgnoreCase(err_msg, "Node unavailable")
        || containsIgnoreCase(err_msg, "stale element")
    ) {
        return BrowserErrorClassification {
            kind: .NodeDetached,
            strategy: .RefreshAndRetry,
            retryable: true,
            needs_refresh: true,
            is_context_loss: false,
            recommended_delay_ms: 50,
        };
    }

    // 4. Short-lived transient errors -> brief backoff retry without full refresh.
    if (
        containsIgnoreCase(err_msg, "Timeout")
        || containsIgnoreCase(err_msg, "timed out")
        || containsIgnoreCase(err_msg, "Target covered")
        || containsIgnoreCase(err_msg, "Target outside viewport")
        || containsIgnoreCase(err_msg, "ERR_TIMED_OUT")
        || containsIgnoreCase(err_msg, "temporarily unavailable")
    ) {
        return BrowserErrorClassification {
            kind: .TransientTimeout,
            strategy: .ShortRetry,
            retryable: true,
            needs_refresh: false,
            is_context_loss: false,
            recommended_delay_ms: 150,
        };
    }

    // 5. Known non-transient / permanent failures -> fail fast.
    if (
        containsIgnoreCase(err_msg, "Permission denied")
        || containsIgnoreCase(err_msg, "Target disabled")
        || containsIgnoreCase(err_msg, "Target hidden")
        || containsIgnoreCase(err_msg, "Invalid native date/time")
        || containsIgnoreCase(err_msg, "File input")
        || containsIgnoreCase(err_msg, "ERR_NAME_NOT_RESOLVED")
        || containsIgnoreCase(err_msg, "ERR_CERT_")
        || containsIgnoreCase(err_msg, "ERR_BLOCKED")
        || containsIgnoreCase(err_msg, "403 Forbidden")
    ) {
        return BrowserErrorClassification {
            kind: .PermanentError,
            strategy: .None,
            retryable: false,
            needs_refresh: false,
            is_context_loss: false,
            recommended_delay_ms: 0,
        };
    }

    return BrowserErrorClassification {};
}

// ============================================================================
// 2. Non-Destructive Page Text Normalization (Preserving Interior U+00A0)
// ============================================================================

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C;
}

fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn isLoneSurrogateEscape(s: []const u8, pos: usize): bool {
    if (pos + 6 > s.len) return false;
    if (s[pos] != '\\' || (s[pos + 1] != 'u' && s[pos + 1] != 'U')) return false;
    const h0 = toLowerAscii(s[pos + 2]);
    const h1 = toLowerAscii(s[pos + 3]);
    if (h0 != 'd') return false;
    if (!(h1 == '8' || h1 == '9' || h1 == 'a' || h1 == 'b' || h1 == 'c' || h1 == 'd' || h1 == 'e' || h1 == 'f')) {
        return false;
    }
    return isHexDigit(s[pos + 4]) && isHexDigit(s[pos + 5]);
}

/// Normalizes visible page text: collapses ASCII whitespace runs into single spaces,
/// trims leading/trailing ASCII spaces, preserves UTF-8 non-breaking spaces (U+00A0),
/// and replaces escaped lone UTF-16 surrogates (`\ud800`..`\udfff`) with U+FFFD.
pub fn normalizePageText(alloc: std.mem.Allocator, raw: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    let in_space = false;
    let started = false;
    let i: usize = 0;
    while (i < raw.len) {
        if (isLoneSurrogateEscape(raw, i)) {
            if (in_space && started) {
                out.appendByte(' ') catch return RecoveryError.OutOfMemory;
                in_space = false;
            }
            // UTF-8 encoding of U+FFFD (EF BF BD)
            out.appendSlice("\xEF\xBF\xBD") catch return RecoveryError.OutOfMemory;
            started = true;
            i += 6;
            continue;
        }
        const c = raw[i];
        if (isAsciiSpace(c)) {
            if (started) in_space = true;
            i += 1;
            continue;
        }
        if (in_space && started) {
            out.appendByte(' ') catch return RecoveryError.OutOfMemory;
            in_space = false;
        }
        out.appendByte(c) catch return RecoveryError.OutOfMemory;
        started = true;
        i += 1;
    }
    return out;
}

// ============================================================================
// 3. Bounded Context-Loss Action Recovery Runner
// ============================================================================

pub struct RecoveryAttemptResult {
    pub ok: bool = false,
    pub error_msg: []const u8 = "",
    pub payload: []const u8 = "",
}

pub struct RecoverySummary {
    pub attempts: u32 = 0,
    pub refreshes: u32 = 0,
    pub payload: OwnedBytes,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.payload.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }
}

pub type ActionAttemptFn = fn(attempt: u32, userdata: usize): RecoveryAttemptResult;
pub type RefreshSnapshotFn = fn(userdata: usize): void;

/// Executes a browser action with bounded automatic recovery on transient
/// `CONTEXT_LOSS` / detached-node errors: refreshes the A11y snapshot before
/// each refresh-and-retry attempt, and fails fast on non-transient errors.
pub fn executeWithContextLossRecovery(
    alloc: std.mem.Allocator,
    max_retries: u32,
    attempt_fn: ActionAttemptFn,
    refresh_fn: RefreshSnapshotFn?,
    userdata: usize,
): RecoverySummary! {
    let attempt: u32 = 0;
    let refreshes: u32 = 0;
    while (attempt <= max_retries) : (attempt += 1) {
        const res = attempt_fn(attempt, userdata);
        if (res.ok) {
            let owned = OwnedBytes.fromSlice(alloc, res.payload) catch return RecoveryError.OutOfMemory;
            return RecoverySummary {
                attempts: attempt + 1,
                refreshes: refreshes,
                payload: move owned,
                active: true,
            };
        }
        const cls = classifyBrowserError(res.error_msg);
        if (!cls.retryable && !isContextLossError(res.error_msg)) {
            return RecoveryError.NonTransientFailure;
        }
        if (cls.kind == BrowserFailureKind.TargetClosed) {
            return RecoveryError.NonTransientFailure;
        }
        if (attempt < max_retries) {
            if (cls.needs_refresh || isContextLossError(res.error_msg)) {
                if (rf := refresh_fn) {
                    rf(userdata);
                    refreshes += 1;
                }
            }
        }
    }
    return RecoveryError.RetriesExhausted;
}

// ============================================================================
// 4. Pure Read-Only Human-Gate / Login-Wall Detector (Strict Compliance)
// ============================================================================

/// Access-control or human-verification boundary detected on a web page.
/// Any non-`None` classification MUST pause automation via `ActionDirective.AwaitHuman`.
pub enum HumanGateKind: u8 {
    None = 0,
    LoginWall = 1,
    VerificationChallenge = 2,
    MfaRequired = 3,
    ConsentWall = 4,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "none",
            .LoginWall => "login_wall",
            .VerificationChallenge => "verification_challenge",
            .MfaRequired => "mfa_required",
            .ConsentWall => "consent_wall",
        };
    }
}

/// Execution directive emitted by `detectHumanGate`.
pub enum ActionDirective: u8 {
    Proceed = 0,
    AwaitHuman = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Proceed => "proceed",
            .AwaitHuman => "await_human",
        };
    }
}

/// Read-only detection verdict for human gates and access boundaries.
pub struct HumanGateDetection {
    pub kind: HumanGateKind = .None,
    pub directive: ActionDirective = .Proceed,
    pub confidence_bps: u16 = 0,
    pub matched_signal: []const u8 = "",

    pub fn requiresHuman(): bool {
        return _.directive == ActionDirective.AwaitHuman;
    }
}

fn matchVerificationSignal(text: []const u8): []const u8 {
    if (containsIgnoreCase(text, "verify you are human")) return "verify_you_are_human";
    if (containsIgnoreCase(text, "human verification")) return "human_verification";
    if (containsIgnoreCase(text, "are you a robot")) return "are_you_a_robot";
    if (containsIgnoreCase(text, "turnstile")) return "turnstile";
    if (containsIgnoreCase(text, "recaptcha")) return "recaptcha";
    if (containsIgnoreCase(text, "hcaptcha")) return "hcaptcha";
    if (containsIgnoreCase(text, "captcha")) return "captcha";
    if (containsIgnoreCase(text, "just a moment")) return "challenge_interstitial";
    if (containsIgnoreCase(text, "checking your browser")) return "browser_check";
    if (containsIgnoreCase(text, "attention required")) return "attention_required";
    if (containsIgnoreCase(text, "security check")) return "security_check";
    return "";
}

fn matchMfaSignal(text: []const u8): []const u8 {
    if (containsIgnoreCase(text, "two-factor")) return "two_factor";
    if (containsIgnoreCase(text, "multi-factor")) return "multi_factor";
    if (containsIgnoreCase(text, "2fa")) return "2fa";
    if (containsIgnoreCase(text, "mfa")) return "mfa";
    if (containsIgnoreCase(text, "one-time password")) return "one_time_password";
    if (containsIgnoreCase(text, "authenticator code")) return "authenticator_code";
    if (containsIgnoreCase(text, "verification code")) return "verification_code";
    if (containsIgnoreCase(text, "enter the 6-digit code")) return "otp_code";
    if (containsIgnoreCase(text, "security code")) return "security_code";
    return "";
}

fn matchLoginUrlSignal(url: []const u8): []const u8 {
    if (containsIgnoreCase(url, "/login")) return "url_login";
    if (containsIgnoreCase(url, "/signin")) return "url_signin";
    if (containsIgnoreCase(url, "/sign-in")) return "url_sign_in";
    if (containsIgnoreCase(url, "/auth/")) return "url_auth";
    if (containsIgnoreCase(url, "/sso/")) return "url_sso";
    if (containsIgnoreCase(url, "/oauth/authorize")) return "url_oauth";
    return "";
}

fn matchLoginTextSignal(text: []const u8): []const u8 {
    if (containsIgnoreCase(text, "login required")) return "login_required";
    if (containsIgnoreCase(text, "sign in to continue")) return "sign_in_to_continue";
    if (containsIgnoreCase(text, "log in to continue")) return "log_in_to_continue";
    if (containsIgnoreCase(text, "enter your password")) return "enter_password";
    if (containsIgnoreCase(text, "sign in")) return "sign_in";
    if (containsIgnoreCase(text, "log in")) return "log_in";
    if (containsIgnoreCase(text, "session expired")) return "session_expired";
    return "";
}

fn matchConsentSignal(text: []const u8): []const u8 {
    if (containsIgnoreCase(text, "cookie consent")) return "cookie_consent";
    if (containsIgnoreCase(text, "accept all cookies")) return "accept_all_cookies";
    if (containsIgnoreCase(text, "manage cookie preferences")) return "cookie_preferences";
    if (containsIgnoreCase(text, "your privacy choices")) return "privacy_choices";
    if (containsIgnoreCase(text, "before you continue to")) return "consent_interstitial";
    if (containsIgnoreCase(text, "consent required")) return "consent_required";
    if (containsIgnoreCase(text, "accept terms and conditions")) return "terms_consent";
    return "";
}

/// Purely read-only detector for human-verification challenges, MFA prompts,
/// login walls, and consent walls.
///
/// Whenever any gate is detected, returns `ActionDirective.AwaitHuman` so the
/// caller pauses automation and lets the human user resolve it in a visible UI.
pub fn detectHumanGate(
    url: []const u8,
    title: []const u8,
    body_snippet: []const u8,
): HumanGateDetection {
    // Priority 1: Human verification / anti-bot challenge
    let sig = matchVerificationSignal(title);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .VerificationChallenge,
            directive: .AwaitHuman,
            confidence_bps: 9_500,
            matched_signal: sig,
        };
    }
    sig = matchVerificationSignal(url);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .VerificationChallenge,
            directive: .AwaitHuman,
            confidence_bps: 9_200,
            matched_signal: sig,
        };
    }
    sig = matchVerificationSignal(body_snippet);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .VerificationChallenge,
            directive: .AwaitHuman,
            confidence_bps: 8_800,
            matched_signal: sig,
        };
    }

    // Priority 2: Multi-factor / OTP authentication prompt
    sig = matchMfaSignal(title);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .MfaRequired,
            directive: .AwaitHuman,
            confidence_bps: 9_400,
            matched_signal: sig,
        };
    }
    sig = matchMfaSignal(url);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .MfaRequired,
            directive: .AwaitHuman,
            confidence_bps: 9_000,
            matched_signal: sig,
        };
    }
    sig = matchMfaSignal(body_snippet);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .MfaRequired,
            directive: .AwaitHuman,
            confidence_bps: 8_600,
            matched_signal: sig,
        };
    }

    // Priority 3: Login / authentication wall
    sig = matchLoginUrlSignal(url);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .LoginWall,
            directive: .AwaitHuman,
            confidence_bps: 9_200,
            matched_signal: sig,
        };
    }
    sig = matchLoginTextSignal(title);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .LoginWall,
            directive: .AwaitHuman,
            confidence_bps: 8_900,
            matched_signal: sig,
        };
    }
    sig = matchLoginTextSignal(body_snippet);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .LoginWall,
            directive: .AwaitHuman,
            confidence_bps: 8_200,
            matched_signal: sig,
        };
    }

    // Priority 4: Cookie / privacy / terms consent wall
    sig = matchConsentSignal(title);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .ConsentWall,
            directive: .AwaitHuman,
            confidence_bps: 8_800,
            matched_signal: sig,
        };
    }
    sig = matchConsentSignal(body_snippet);
    if (sig.len > 0) {
        return HumanGateDetection {
            kind: .ConsentWall,
            directive: .AwaitHuman,
            confidence_bps: 8_000,
            matched_signal: sig,
        };
    }

    return HumanGateDetection {
        kind: .None,
        directive: .Proceed,
        confidence_bps: 0,
        matched_signal: "",
    };
}
