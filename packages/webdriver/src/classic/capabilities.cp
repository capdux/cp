// Source: crates.io/moli-protocol-webdriver-bidi, crates.io/moli-protocol-webdriver-classic (https://github.com/capsurf/moli)
// W3C WebDriver Classic Capabilities Negotiation Engine.
// Implements alwaysMatch + firstMatch merging, conflict detection, browserName/pageLoadStrategy/
// timeouts/proxy/acceptInsecureCerts/unhandledPromptBehavior validation & matching.

import {
    ClassicError,
    ClassicErrorCode,
    strEq,
} from "./errors.cp";

import {
    ClassicPageLoadStrategy,
    ClassicTimeouts,
    ClassicUnhandledPromptBehavior,
    parsePageLoadStrategy,
} from "./types.cp";

pub const CLASSIC_BROWSER_NAME: string = "moli";
pub const MAX_FIRST_MATCH_CANDIDATES: usize = 16;

/// W3C Proxy Configuration (`proxy` capability).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicProxyConfig {
    pub proxy_type: string = "",
    pub proxy_autoconfig_url: string = "",
    pub http_proxy: string = "",
    pub ssl_proxy: string = "",
    pub ftp_proxy: string = "",
    pub socks_proxy: string = "",
    pub has_socks_version: bool = false,
    pub socks_version: i32 = 0,
}

pub fn validateProxyConfig(proxy: ClassicProxyConfig): ClassicError? {
    if (proxy.proxy_type.len == 0) {
        return ClassicError.init(ClassicErrorCode.InvalidArgument, "proxyType must be a string");
    }
    const is_pac = strEq(proxy.proxy_type, "pac");
    const is_direct = strEq(proxy.proxy_type, "direct");
    const is_autodetect = strEq(proxy.proxy_type, "autodetect");
    const is_system = strEq(proxy.proxy_type, "system");
    const is_manual = strEq(proxy.proxy_type, "manual");

    if (!is_pac && !is_direct && !is_autodetect && !is_system && !is_manual) {
        return ClassicError.init(
            ClassicErrorCode.InvalidArgument,
            "proxyType must be pac, direct, autodetect, system, or manual",
        );
    }
    if (is_pac && proxy.proxy_autoconfig_url.len == 0) {
        return ClassicError.init(
            ClassicErrorCode.InvalidArgument,
            "proxyAutoconfigUrl is required when proxyType is pac",
        );
    }
    if (!is_pac && proxy.proxy_autoconfig_url.len > 0) {
        return ClassicError.init(
            ClassicErrorCode.InvalidArgument,
            "proxyAutoconfigUrl is only allowed when proxyType is pac",
        );
    }
    if (!is_manual && (proxy.http_proxy.len > 0 || proxy.ssl_proxy.len > 0 || proxy.ftp_proxy.len > 0 || proxy.socks_proxy.len > 0 || proxy.has_socks_version)) {
        return ClassicError.init(
            ClassicErrorCode.InvalidArgument,
            "manual proxy fields are only allowed when proxyType is manual",
        );
    }
    if (proxy.has_socks_version) {
        if (proxy.socks_proxy.len == 0) {
            return ClassicError.init(
                ClassicErrorCode.InvalidArgument,
                "socksVersion requires socksProxy",
            );
        }
        if (proxy.socks_version < 0 || proxy.socks_version > 255) {
            return ClassicError.init(
                ClassicErrorCode.InvalidArgument,
                "socksVersion must be between 0 and 255",
            );
        }
    }
    return null;
}

/// A single W3C capability set (used for `alwaysMatch` or an entry in `firstMatch`).
/// Each capability tracks an explicit `has_*` flag so conflict detection between
/// `alwaysMatch` and `firstMatch[i]` follows W3C WebDriver §7.2 merging rules strictly.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicCapabilitySet {
    pub has_browser_name: bool = false,
    pub browser_name: string? = null,
    pub invalid_browser_name_type: bool = false,

    pub has_browser_version: bool = false,
    pub browser_version: string? = null,

    pub has_platform_name: bool = false,
    pub platform_name: string? = null,

    pub has_accept_insecure_certs: bool = false,
    pub accept_insecure_certs: bool = false,

    pub has_page_load_strategy: bool = false,
    pub page_load_strategy_str: string = "normal",

    pub has_proxy: bool = false,
    pub proxy: ClassicProxyConfig = ClassicProxyConfig{},

    pub has_timeouts: bool = false,
    pub timeouts: ClassicTimeouts = ClassicTimeouts{},

    pub has_strict_file_interactability: bool = false,
    pub strict_file_interactability: bool = false,

    pub has_set_window_rect: bool = false,
    pub set_window_rect: bool = true,

    pub has_unhandled_prompt_behavior: bool = false,
    pub unhandled_prompt_behavior_str: string = "",
    pub has_unhandled_prompt_behavior_obj: bool = false,
    pub unhandled_prompt_behavior_obj: ClassicUnhandledPromptBehavior = ClassicUnhandledPromptBehavior{},

    pub static fn empty(): ClassicCapabilitySet {
        return ClassicCapabilitySet{
            has_browser_name: false,
            browser_name: null,
            invalid_browser_name_type: false,
            has_browser_version: false,
            browser_version: null,
            has_platform_name: false,
            platform_name: null,
            has_accept_insecure_certs: false,
            accept_insecure_certs: false,
            has_page_load_strategy: false,
            page_load_strategy_str: "normal",
            has_proxy: false,
            proxy: ClassicProxyConfig{},
            has_timeouts: false,
            timeouts: ClassicTimeouts.defaults(),
            has_strict_file_interactability: false,
            strict_file_interactability: false,
            has_set_window_rect: false,
            set_window_rect: true,
            has_unhandled_prompt_behavior: false,
            unhandled_prompt_behavior_str: "",
            has_unhandled_prompt_behavior_obj: false,
            unhandled_prompt_behavior_obj: ClassicUnhandledPromptBehavior.defaults(),
        };
    }
}

/// New Session `capabilities` request container (`alwaysMatch` + `firstMatch`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicCapabilitiesRequest {
    pub always_match: ClassicCapabilitySet,
    pub has_first_match: bool = false,
    pub first_match: [MAX_FIRST_MATCH_CANDIDATES]ClassicCapabilitySet,
    pub first_match_len: usize = 0,

    pub static fn init(): ClassicCapabilitiesRequest {
        const empty = ClassicCapabilitySet.empty();
        return ClassicCapabilitiesRequest{
            always_match: empty,
            has_first_match: false,
            first_match: [empty; MAX_FIRST_MATCH_CANDIDATES],
            first_match_len: 0,
        };
    }

    pub fn addFirstMatch(*_, candidate: ClassicCapabilitySet): bool {
        _.has_first_match = true;
        if (_.first_match_len >= MAX_FIRST_MATCH_CANDIDATES) return false;
        _.first_match[_.first_match_len] = candidate;
        _.first_match_len += 1;
        return true;
    }
}

/// Validated & matched capabilities returned by negotiation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicMatchedCapabilities {
    pub browser_name: string,
    pub browser_version: string,
    pub platform_name: string,
    pub accept_insecure_certs: bool,
    pub page_load_strategy: ClassicPageLoadStrategy,
    pub has_proxy: bool,
    pub proxy: ClassicProxyConfig,
    pub timeouts: ClassicTimeouts,
    pub strict_file_interactability: bool,
    pub set_window_rect: bool,
    pub unhandled_prompt_behavior: ClassicUnhandledPromptBehavior,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CapabilityNegotiationResult {
    pub ok: bool = false,
    pub matched: ClassicMatchedCapabilities = ClassicMatchedCapabilities{
        browser_name: CLASSIC_BROWSER_NAME,
        browser_version: "0.1.0",
        platform_name: "linux",
        accept_insecure_certs: false,
        page_load_strategy: ClassicPageLoadStrategy.Normal,
        has_proxy: false,
        proxy: ClassicProxyConfig{},
        timeouts: ClassicTimeouts{},
        strict_file_interactability: false,
        set_window_rect: true,
        unhandled_prompt_behavior: ClassicUnhandledPromptBehavior{},
    },
    pub err: ClassicError = ClassicError{
        code: ClassicErrorCode.SessionNotCreated,
        message: "",
        stacktrace: "",
        has_data: false,
        data_json: "",
    },

    pub static fn success(m: ClassicMatchedCapabilities): CapabilityNegotiationResult {
        return CapabilityNegotiationResult{
            ok: true,
            matched: m,
            err: ClassicError.init(ClassicErrorCode.UnknownError, ""),
        };
    }

    pub static fn failure(e: ClassicError): CapabilityNegotiationResult {
        return CapabilityNegotiationResult{
            ok: false,
            matched: ClassicMatchedCapabilities{
                browser_name: CLASSIC_BROWSER_NAME,
                browser_version: "0.1.0",
                platform_name: "linux",
                accept_insecure_certs: false,
                page_load_strategy: ClassicPageLoadStrategy.Normal,
                has_proxy: false,
                proxy: ClassicProxyConfig{},
                timeouts: ClassicTimeouts.defaults(),
                strict_file_interactability: false,
                set_window_rect: true,
                unhandled_prompt_behavior: ClassicUnhandledPromptBehavior.defaults(),
            },
            err: e,
        };
    }
}

/// Validate a single capability set per W3C WebDriver §7.2.
pub fn validateCapabilitySet(cap: ClassicCapabilitySet): ClassicError? {
    if (cap.invalid_browser_name_type) {
        return ClassicError.init(ClassicErrorCode.InvalidArgument, "browserName must be a string or null");
    }
    if (cap.has_page_load_strategy) {
        if (parsePageLoadStrategy(cap.page_load_strategy_str) == null) {
            return ClassicError.init(
                ClassicErrorCode.InvalidArgument,
                "pageLoadStrategy must be none, eager, or normal",
            );
        }
    }
    if (cap.has_timeouts) {
        const terr = cap.timeouts.validate();
        if (terr != null) return terr;
    }
    if (cap.has_proxy) {
        const perr = validateProxyConfig(cap.proxy);
        if (perr != null) return perr;
    }
    if (cap.has_unhandled_prompt_behavior && !cap.has_unhandled_prompt_behavior_obj) {
        if (ClassicUnhandledPromptBehavior.fromString(cap.unhandled_prompt_behavior_str) == null) {
            return ClassicError.init(
                ClassicErrorCode.InvalidArgument,
                "unhandledPromptBehavior handler value is not supported",
            );
        }
    }
    return null;
}

/// Detect whether `alwaysMatch` and `firstMatch[i]` define any overlapping capability key.
pub fn hasCapabilityConflict(a: ClassicCapabilitySet, b: ClassicCapabilitySet): bool {
    if (a.has_browser_name && b.has_browser_name) return true;
    if (a.has_browser_version && b.has_browser_version) return true;
    if (a.has_platform_name && b.has_platform_name) return true;
    if (a.has_accept_insecure_certs && b.has_accept_insecure_certs) return true;
    if (a.has_page_load_strategy && b.has_page_load_strategy) return true;
    if (a.has_proxy && b.has_proxy) return true;
    if (a.has_timeouts && b.has_timeouts) return true;
    if (a.has_strict_file_interactability && b.has_strict_file_interactability) return true;
    if (a.has_set_window_rect && b.has_set_window_rect) return true;
    if (a.has_unhandled_prompt_behavior && b.has_unhandled_prompt_behavior) return true;
    return false;
}

/// Merge disjoint `alwaysMatch` and `firstMatch[i]` capability sets.
fn mergeCapabilitySets(a: ClassicCapabilitySet, b: ClassicCapabilitySet): ClassicCapabilitySet {
    return ClassicCapabilitySet{
        has_browser_name: a.has_browser_name || b.has_browser_name,
        browser_name: if (b.has_browser_name) b.browser_name else a.browser_name,
        invalid_browser_name_type: a.invalid_browser_name_type || b.invalid_browser_name_type,
        has_browser_version: a.has_browser_version || b.has_browser_version,
        browser_version: if (b.has_browser_version) b.browser_version else a.browser_version,
        has_platform_name: a.has_platform_name || b.has_platform_name,
        platform_name: if (b.has_platform_name) b.platform_name else a.platform_name,
        has_accept_insecure_certs: a.has_accept_insecure_certs || b.has_accept_insecure_certs,
        accept_insecure_certs: if (b.has_accept_insecure_certs) b.accept_insecure_certs else a.accept_insecure_certs,
        has_page_load_strategy: a.has_page_load_strategy || b.has_page_load_strategy,
        page_load_strategy_str: if (b.has_page_load_strategy) b.page_load_strategy_str else a.page_load_strategy_str,
        has_proxy: a.has_proxy || b.has_proxy,
        proxy: if (b.has_proxy) b.proxy else a.proxy,
        has_timeouts: a.has_timeouts || b.has_timeouts,
        timeouts: if (b.has_timeouts) b.timeouts else a.timeouts,
        has_strict_file_interactability: a.has_strict_file_interactability || b.has_strict_file_interactability,
        strict_file_interactability: if (b.has_strict_file_interactability) b.strict_file_interactability else a.strict_file_interactability,
        has_set_window_rect: a.has_set_window_rect || b.has_set_window_rect,
        set_window_rect: if (b.has_set_window_rect) b.set_window_rect else a.set_window_rect,
        has_unhandled_prompt_behavior: a.has_unhandled_prompt_behavior || b.has_unhandled_prompt_behavior,
        unhandled_prompt_behavior_str: if (b.has_unhandled_prompt_behavior) b.unhandled_prompt_behavior_str else a.unhandled_prompt_behavior_str,
        has_unhandled_prompt_behavior_obj: if (b.has_unhandled_prompt_behavior) b.has_unhandled_prompt_behavior_obj else a.has_unhandled_prompt_behavior_obj,
        unhandled_prompt_behavior_obj: if (b.has_unhandled_prompt_behavior) b.unhandled_prompt_behavior_obj else a.unhandled_prompt_behavior_obj,
    };
}

/// Negotiate W3C WebDriver Classic capabilities against target browser & platform.
pub fn negotiateCapabilitiesWithTarget(
    req: ClassicCapabilitiesRequest,
    target_browser: string,
    target_platform: string,
): CapabilityNegotiationResult {
    const a_err = validateCapabilitySet(req.always_match);
    if (a_err != null) {
        return CapabilityNegotiationResult.failure(a_err.?);
    }

    // Explicit empty firstMatch array is an invalid argument per W3C §7.2
    if (req.has_first_match && req.first_match_len == 0) {
        return CapabilityNegotiationResult.failure(
            ClassicError.init(ClassicErrorCode.InvalidArgument, "firstMatch must contain at least one entry"),
        );
    }

    const candidate_count: usize = if (req.has_first_match) req.first_match_len else 1;
    let merged: [MAX_FIRST_MATCH_CANDIDATES]ClassicCapabilitySet = [ClassicCapabilitySet.empty(); MAX_FIRST_MATCH_CANDIDATES];

    // Step 1: Validate all firstMatch entries and check conflicts before matching
    let i: usize = 0;
    while (i < candidate_count) : (i += 1) {
        const cand = if (req.has_first_match) req.first_match[i] else ClassicCapabilitySet.empty();
        const c_err = validateCapabilitySet(cand);
        if (c_err != null) {
            return CapabilityNegotiationResult.failure(c_err.?);
        }
        if (hasCapabilityConflict(req.always_match, cand)) {
            return CapabilityNegotiationResult.failure(
                ClassicError.init(
                    ClassicErrorCode.InvalidArgument,
                    "unable to merge alwaysMatch with firstMatch entry",
                ),
            );
        }
        merged[i] = mergeCapabilitySets(req.always_match, cand);
    }

    // Step 2: Find first matching candidate
    let j: usize = 0;
    while (j < candidate_count) : (j += 1) {
        const cand = merged[j];
        // browserName check
        if (cand.has_browser_name && cand.browser_name != null) {
            if (!strEq(cand.browser_name.?, target_browser)) {
                continue;
            }
        }
        // platformName check
        if (cand.has_platform_name && cand.platform_name != null) {
            if (!strEq(cand.platform_name.?, target_platform)) {
                continue;
            }
        }

        const pls = if (cand.has_page_load_strategy)
            parsePageLoadStrategy(cand.page_load_strategy_str).?
        else
            ClassicPageLoadStrategy.Normal;

        const upb = if (cand.has_unhandled_prompt_behavior)
            (if (cand.has_unhandled_prompt_behavior_obj)
                cand.unhandled_prompt_behavior_obj
            else
                ClassicUnhandledPromptBehavior.fromString(cand.unhandled_prompt_behavior_str).?)
        else
            ClassicUnhandledPromptBehavior.defaults();

        const timeouts = if (cand.has_timeouts) cand.timeouts else ClassicTimeouts.defaults();

        return CapabilityNegotiationResult.success(ClassicMatchedCapabilities{
            browser_name: target_browser,
            browser_version: "0.1.0",
            platform_name: target_platform,
            accept_insecure_certs: if (cand.has_accept_insecure_certs) cand.accept_insecure_certs else false,
            page_load_strategy: pls,
            has_proxy: cand.has_proxy,
            proxy: cand.proxy,
            timeouts: timeouts,
            strict_file_interactability: if (cand.has_strict_file_interactability) cand.strict_file_interactability else false,
            set_window_rect: if (cand.has_set_window_rect) cand.set_window_rect else true,
            unhandled_prompt_behavior: upb,
        });
    }

    return CapabilityNegotiationResult.failure(
        ClassicError.init(ClassicErrorCode.SessionNotCreated, "No matching capabilities found"),
    );
}

/// Negotiate capabilities using default `moli` browser on `linux`.
pub fn negotiateCapabilities(req: ClassicCapabilitiesRequest): CapabilityNegotiationResult {
    return negotiateCapabilitiesWithTarget(req, CLASSIC_BROWSER_NAME, "linux");
}
