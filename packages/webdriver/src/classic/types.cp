// Source: crates.io/moli-protocol-webdriver-bidi, crates.io/moli-protocol-webdriver-classic (https://github.com/capsurf/moli)
// W3C WebDriver Classic Core Types: Reference Keys, Timeouts, PageLoadStrategy,
// UnhandledPromptBehavior, Window Rect/State, Cookie Validation, Element/Shadow ID Codec & Session Registry.

import {
    ClassicError,
    ClassicErrorCode,
    WireJsonBuf,
    strEq,
    strStartsWith,
} from "./errors.cp";

pub const CLASSIC_ELEMENT_REFERENCE_KEY: string = "element-6066-11e4-a52e-4f735466cecf";
pub const CLASSIC_SHADOW_ROOT_REFERENCE_KEY: string = "shadow-6066-11e4-a52e-4f735466cecf";
pub const CLASSIC_FRAME_REFERENCE_KEY: string = "frame-075b-4da1-b6ba-e579c2d3230a";
pub const CLASSIC_WINDOW_REFERENCE_KEY: string = "window-fcc6-11e5-b4f8-330a88ab9d7f";

pub const CLASSIC_HEADLESS_SCREEN_WIDTH: u32 = 1920;
pub const CLASSIC_HEADLESS_SCREEN_HEIGHT: u32 = 1080;
pub const CLASSIC_HEADLESS_AVAILABLE_HEIGHT: u32 = 1040;

pub const MAX_SAFE_INTEGER: u64 = 9007199254740991;

/// W3C WebDriver Classic Timeouts (milliseconds, null = no timeout).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicTimeouts {
    pub has_script: bool = true,
    pub script: u64 = 30000,
    pub has_page_load: bool = true,
    pub page_load: u64 = 300000,
    pub has_implicit: bool = true,
    pub implicit: u64 = 0,

    pub static fn defaults(): ClassicTimeouts {
        return ClassicTimeouts{
            has_script: true,
            script: 30000,
            has_page_load: true,
            page_load: 300000,
            has_implicit: true,
            implicit: 0,
        };
    }

    pub fn validate(): ClassicError? {
        if (_.has_script && _.script > MAX_SAFE_INTEGER) {
            return ClassicError.init(ClassicErrorCode.InvalidArgument, "script must be a safe integer");
        }
        if (_.has_page_load && _.page_load > MAX_SAFE_INTEGER) {
            return ClassicError.init(ClassicErrorCode.InvalidArgument, "pageLoad must be a safe integer");
        }
        if (_.has_implicit && _.implicit > MAX_SAFE_INTEGER) {
            return ClassicError.init(ClassicErrorCode.InvalidArgument, "implicit must be a safe integer");
        }
        return null;
    }

    pub fn toJson(): WireJsonBuf {
        let buf = WireJsonBuf.init();
        buf.pushStr("{\"script\":");
        if (_.has_script) {
            buf.pushU64(_.script);
        } else {
            buf.pushStr("null");
        }
        buf.pushStr(",\"pageLoad\":");
        if (_.has_page_load) {
            buf.pushU64(_.page_load);
        } else {
            buf.pushStr("null");
        }
        buf.pushStr(",\"implicit\":");
        if (_.has_implicit) {
            buf.pushU64(_.implicit);
        } else {
            buf.pushStr("null");
        }
        buf.pushByte('}');
        return buf;
    }
}

/// W3C Page Load Strategy.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicPageLoadStrategy {
    None,
    Eager,
    Normal,
}

pub fn pageLoadStrategyAsStr(s: ClassicPageLoadStrategy): string {
    return switch (s) {
        .None => "none",
        .Eager => "eager",
        .Normal => "normal",
    };
}

pub fn parsePageLoadStrategy(s: string): ClassicPageLoadStrategy? {
    if (strEq(s, "none")) return ClassicPageLoadStrategy.None;
    if (strEq(s, "eager")) return ClassicPageLoadStrategy.Eager;
    if (strEq(s, "normal")) return ClassicPageLoadStrategy.Normal;
    return null;
}

/// W3C Unhandled Prompt Handler.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicPromptHandler {
    Accept,
    AcceptAndNotify,
    Dismiss,
    DismissAndNotify,
    Ignore,
}

pub fn parsePromptHandler(s: string): ClassicPromptHandler? {
    if (strEq(s, "accept")) return ClassicPromptHandler.Accept;
    if (strEq(s, "accept and notify")) return ClassicPromptHandler.AcceptAndNotify;
    if (strEq(s, "dismiss")) return ClassicPromptHandler.Dismiss;
    if (strEq(s, "dismiss and notify")) return ClassicPromptHandler.DismissAndNotify;
    if (strEq(s, "ignore")) return ClassicPromptHandler.Ignore;
    return null;
}

pub fn promptHandlerAsStr(h: ClassicPromptHandler): string {
    return switch (h) {
        .Accept => "accept",
        .AcceptAndNotify => "accept and notify",
        .Dismiss => "dismiss",
        .DismissAndNotify => "dismiss and notify",
        .Ignore => "ignore",
    };
}

pub fn promptHandlerShouldNotify(h: ClassicPromptHandler): bool {
    return switch (h) {
        .AcceptAndNotify => true,
        .DismissAndNotify => true,
        .Accept => false,
        .Dismiss => false,
        .Ignore => false,
    };
}

/// W3C Unhandled Prompt Behavior (supports both string shorthand and per-prompt-type object).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicUnhandledPromptBehavior {
    pub default_handler: ClassicPromptHandler = ClassicPromptHandler.DismissAndNotify,
    pub alert: ClassicPromptHandler? = null,
    pub before_unload: ClassicPromptHandler? = null,
    pub confirm: ClassicPromptHandler? = null,
    pub file: ClassicPromptHandler? = null,
    pub prompt: ClassicPromptHandler? = null,
    pub file_uses_default_handler: bool = false,

    pub static fn defaults(): ClassicUnhandledPromptBehavior {
        return ClassicUnhandledPromptBehavior{
            default_handler: ClassicPromptHandler.DismissAndNotify,
            alert: null,
            before_unload: null,
            confirm: null,
            file: null,
            prompt: null,
            file_uses_default_handler: false,
        };
    }

    pub static fn fromString(s: string): ClassicUnhandledPromptBehavior? {
        const h = parsePromptHandler(s);
        if (h == null) return null;
        return ClassicUnhandledPromptBehavior{
            default_handler: h.?,
            alert: null,
            before_unload: null,
            confirm: null,
            file: null,
            prompt: null,
            file_uses_default_handler: true,
        };
    }

    pub fn setForPromptType(*_, prompt_type: string, handler_str: string): ClassicError? {
        const h = parsePromptHandler(handler_str);
        if (h == null) {
            return ClassicError.init(
                ClassicErrorCode.InvalidArgument,
                "unhandledPromptBehavior handler value is not supported",
            );
        }
        if (strEq(prompt_type, "default")) {
            _.default_handler = h.?;
            if (_.file == null) {
                _.file_uses_default_handler = true;
            }
            return null;
        }
        if (strEq(prompt_type, "alert")) {
            _.alert = h.?;
            return null;
        }
        if (strEq(prompt_type, "beforeUnload")) {
            _.before_unload = h.?;
            return null;
        }
        if (strEq(prompt_type, "confirm")) {
            _.confirm = h.?;
            return null;
        }
        if (strEq(prompt_type, "file")) {
            _.file = h.?;
            _.file_uses_default_handler = false;
            return null;
        }
        if (strEq(prompt_type, "prompt")) {
            _.prompt = h.?;
            return null;
        }
        return ClassicError.init(
            ClassicErrorCode.InvalidArgument,
            "unhandledPromptBehavior prompt type is not supported",
        );
    }

    pub fn handlerForPromptType(prompt_type: string): ClassicPromptHandler {
        if (strEq(prompt_type, "alert") && _.alert != null) return _.alert.?;
        if ((strEq(prompt_type, "beforeunload") || strEq(prompt_type, "beforeUnload")) && _.before_unload != null) {
            return _.before_unload.?;
        }
        if (strEq(prompt_type, "confirm") && _.confirm != null) return _.confirm.?;
        if (strEq(prompt_type, "file") && _.file != null) return _.file.?;
        if (strEq(prompt_type, "prompt") && _.prompt != null) return _.prompt.?;
        return _.default_handler;
    }
}

/// W3C Window Rect and State.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicWindowRect {
    pub x: i32 = 0,
    pub y: i32 = 0,
    pub width: u32 = CLASSIC_HEADLESS_SCREEN_WIDTH,
    pub height: u32 = CLASSIC_HEADLESS_SCREEN_HEIGHT,

    pub fn withUpdate(update: ClassicWindowRectUpdate): ClassicWindowRect {
        return ClassicWindowRect{
            x: if (update.x != null) update.x.? else _.x,
            y: if (update.y != null) update.y.? else _.y,
            width: if (update.width != null) update.width.? else _.width,
            height: if (update.height != null) update.height.? else _.height,
        };
    }

    pub fn toJson(): WireJsonBuf {
        let buf = WireJsonBuf.init();
        buf.pushStr("{\"x\":");
        buf.pushI32(_.x);
        buf.pushStr(",\"y\":");
        buf.pushI32(_.y);
        buf.pushStr(",\"width\":");
        buf.pushU64(_.width as u64);
        buf.pushStr(",\"height\":");
        buf.pushU64(_.height as u64);
        buf.pushByte('}');
        return buf;
    }
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicWindowRectUpdate {
    pub x: i32? = null,
    pub y: i32? = null,
    pub width: u32? = null,
    pub height: u32? = null,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClassicWindowState {
    Maximized,
    Minimized,
    Fullscreen,
}

pub fn classicWindowRectForState(current: ClassicWindowRect, state: ClassicWindowState): ClassicWindowRect {
    return switch (state) {
        .Maximized => ClassicWindowRect{
            x: 0,
            y: 0,
            width: CLASSIC_HEADLESS_SCREEN_WIDTH,
            height: CLASSIC_HEADLESS_AVAILABLE_HEIGHT,
        },
        .Minimized => current,
        .Fullscreen => ClassicWindowRect{
            x: 0,
            y: 0,
            width: CLASSIC_HEADLESS_SCREEN_WIDTH,
            height: CLASSIC_HEADLESS_SCREEN_HEIGHT,
        },
    };
}

/// W3C Cookie model & validation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicCookie {
    pub name: string,
    pub value: string,
    pub path: string = "/",
    pub domain: string = "",
    pub secure: bool = false,
    pub http_only: bool = false,
    pub same_site: string = "None",
    pub has_expiry: bool = false,
    pub expiry: u64 = 0,
}

pub fn validateCookie(cookie: ClassicCookie): ClassicError? {
    if (cookie.name.len == 0) {
        return ClassicError.init(ClassicErrorCode.InvalidArgument, "cookie name must not be empty");
    }
    if (!strEq(cookie.same_site, "None") && !strEq(cookie.same_site, "Lax") && !strEq(cookie.same_site, "Strict")) {
        return ClassicError.init(ClassicErrorCode.InvalidArgument, "sameSite must be None, Lax, or Strict");
    }
    if (cookie.has_expiry && cookie.expiry > MAX_SAFE_INTEGER) {
        return ClassicError.init(ClassicErrorCode.InvalidArgument, "expiry must be a safe integer");
    }
    return null;
}

/// Parse an unsigned 32-bit decimal integer from ASCII string.
fn parseU32Decimal(s: string): u32? {
    if (s.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        acc = acc * 10 + ((c - '0') as u64);
        if (acc > 4294967295) return null;
    }
    return acc as u32;
}

/// Decode a W3C Classic element ID (`moli-node-{id}` or `moli-node-{id}-element-{serial}`) to its CDP node ID.
pub fn cdpNodeIdFromClassicElementId(element_id: string): u32? {
    const prefix = "moli-node-";
    if (!strStartsWith(element_id, prefix)) return null;
    const rest = element_id[prefix.len..element_id.len];
    if (rest.len == 0) return null;

    // Look for optional "-element-" suffix
    const marker = "-element-";
    let split_idx: usize = rest.len;
    if (rest.len > marker.len) {
        let i: usize = 0;
        while (i + marker.len <= rest.len) : (i += 1) {
            if (strStartsWith(rest[i..rest.len], marker)) {
                split_idx = i;
                break;
            }
        }
    }
    if (split_idx < rest.len) {
        const serial = rest[split_idx + marker.len..rest.len];
        if (serial.len == 0) return null;
        let j: usize = 0;
        while (j < serial.len) : (j += 1) {
            if (serial[j] < '0' || serial[j] > '9') return null;
        }
    }
    return parseU32Decimal(rest[0..split_idx]);
}

/// Decode a W3C Classic shadow root ID (`moli-shadow-{id}` or `moli-shadow-{id}-shadow-{serial}`) to its CDP node ID.
pub fn cdpNodeIdFromClassicShadowRootId(shadow_id: string): u32? {
    const prefix = "moli-shadow-";
    if (!strStartsWith(shadow_id, prefix)) return null;
    const rest = shadow_id[prefix.len..shadow_id.len];
    if (rest.len == 0) return null;

    const marker = "-shadow-";
    let split_idx: usize = rest.len;
    if (rest.len > marker.len) {
        let i: usize = 0;
        while (i + marker.len <= rest.len) : (i += 1) {
            if (strStartsWith(rest[i..rest.len], marker)) {
                split_idx = i;
                break;
            }
        }
    }
    if (split_idx < rest.len) {
        const serial = rest[split_idx + marker.len..rest.len];
        if (serial.len == 0) return null;
        let j: usize = 0;
        while (j < serial.len) : (j += 1) {
            if (serial[j] < '0' || serial[j] > '9') return null;
        }
    }
    return parseU32Decimal(rest[0..split_idx]);
}

/// Format `moli-node-{id}`.
pub fn classicElementId(node_id: u32): WireJsonBuf {
    let buf = WireJsonBuf.init();
    buf.pushStr("moli-node-");
    buf.pushU64(node_id as u64);
    return buf;
}

/// Format `moli-shadow-{id}`.
pub fn classicShadowRootId(node_id: u32): WireJsonBuf {
    let buf = WireJsonBuf.init();
    buf.pushStr("moli-shadow-");
    buf.pushU64(node_id as u64);
    return buf;
}

/// Validate a W3C element locator strategy (`css selector`, `id`, `name`, `class name`, `tag name`, `link text`, `partial link text`, `xpath`).
pub fn validateLocatorStrategy(using: string, value: string): ClassicError? {
    if (strEq(using, "css selector")) {
        if (value.len == 0) {
            return ClassicError.init(ClassicErrorCode.InvalidSelector, "selector cannot be empty");
        }
        return null;
    }
    if (strEq(using, "class name")) {
        if (value.len == 0) {
            return ClassicError.init(ClassicErrorCode.InvalidSelector, "class name cannot be empty");
        }
        let i: usize = 0;
        while (i < value.len) : (i += 1) {
            const c = value[i];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                return ClassicError.init(ClassicErrorCode.InvalidSelector, "compound class names are not allowed");
            }
        }
        return null;
    }
    if (strEq(using, "id")
        || strEq(using, "name")
        || strEq(using, "tag name")
        || strEq(using, "link text")
        || strEq(using, "partial link text")
        || strEq(using, "xpath"))
    {
        return null;
    }
    return ClassicError.init(ClassicErrorCode.InvalidArgument, "unsupported locator strategy");
}

/// Session state & registry.
pub const MAX_CLASSIC_SESSIONS: usize = 64;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicSessionState {
    pub active: bool = false,
    pub session_id: string = "",
    pub current_target_id: string? = null,
    pub current_frame_id: string? = null,
    pub timeouts: ClassicTimeouts = ClassicTimeouts{},
    pub page_load_strategy: ClassicPageLoadStrategy = ClassicPageLoadStrategy.Normal,
    pub unhandled_prompt_behavior: ClassicUnhandledPromptBehavior = ClassicUnhandledPromptBehavior{},
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClassicSessionRegistry {
    sessions: [MAX_CLASSIC_SESSIONS]ClassicSessionState,
    count: usize,

    pub static fn init(): ClassicSessionRegistry {
        let empty = ClassicSessionState{
            active: false,
            session_id: "",
            current_target_id: null,
            current_frame_id: null,
            timeouts: ClassicTimeouts.defaults(),
            page_load_strategy: ClassicPageLoadStrategy.Normal,
            unhandled_prompt_behavior: ClassicUnhandledPromptBehavior.defaults(),
        };
        return ClassicSessionRegistry{
            sessions: [empty; MAX_CLASSIC_SESSIONS],
            count: 0,
        };
    }

    pub fn sessionCount(): usize {
        return _.count;
    }

    pub fn createSession(
        *_,
        session_id: string,
        page_load_strategy: ClassicPageLoadStrategy,
        unhandled_prompt_behavior: ClassicUnhandledPromptBehavior,
        initial_timeouts: ClassicTimeouts,
    ): bool {
        if (session_id.len == 0) return false;
        // Reject duplicate session ID
        if (_.hasSession(session_id)) return false;
        let i: usize = 0;
        while (i < MAX_CLASSIC_SESSIONS) : (i += 1) {
            if (!_.sessions[i].active) {
                _.sessions[i] = ClassicSessionState{
                    active: true,
                    session_id: session_id,
                    current_target_id: null,
                    current_frame_id: null,
                    timeouts: initial_timeouts,
                    page_load_strategy: page_load_strategy,
                    unhandled_prompt_behavior: unhandled_prompt_behavior,
                };
                _.count += 1;
                return true;
            }
        }
        return false;
    }

    pub fn findIndex(session_id: string): usize? {
        let i: usize = 0;
        while (i < MAX_CLASSIC_SESSIONS) : (i += 1) {
            if (_.sessions[i].active && strEq(_.sessions[i].session_id, session_id)) {
                return i;
            }
        }
        return null;
    }

    pub fn hasSession(session_id: string): bool {
        return _.findIndex(session_id) != null;
    }

    pub fn releaseSession(*_, session_id: string): bool {
        const idx = _.findIndex(session_id);
        if (idx == null) return false;
        _.sessions[idx.?].active = false;
        _.count -= 1;
        return true;
    }

    pub fn setCurrentTargetId(*_, session_id: string, target_id: string): bool {
        const idx = _.findIndex(session_id);
        if (idx == null) return false;
        _.sessions[idx.?].current_target_id = target_id;
        _.sessions[idx.?].current_frame_id = null;
        return true;
    }

    pub fn currentTargetId(session_id: string): string? {
        const idx = _.findIndex(session_id);
        if (idx == null) return null;
        return _.sessions[idx.?].current_target_id;
    }

    pub fn setCurrentFrameId(*_, session_id: string, frame_id: string?): bool {
        const idx = _.findIndex(session_id);
        if (idx == null) return false;
        _.sessions[idx.?].current_frame_id = frame_id;
        return true;
    }

    pub fn currentFrameId(session_id: string): string? {
        const idx = _.findIndex(session_id);
        if (idx == null) return null;
        return _.sessions[idx.?].current_frame_id;
    }

    pub fn timeouts(session_id: string): ClassicTimeouts? {
        const idx = _.findIndex(session_id);
        if (idx == null) return null;
        return _.sessions[idx.?].timeouts;
    }

    pub fn setTimeouts(*_, session_id: string, new_timeouts: ClassicTimeouts): bool {
        const idx = _.findIndex(session_id);
        if (idx == null) return false;
        _.sessions[idx.?].timeouts = new_timeouts;
        return true;
    }

    pub fn pageLoadStrategy(session_id: string): ClassicPageLoadStrategy? {
        const idx = _.findIndex(session_id);
        if (idx == null) return null;
        return _.sessions[idx.?].page_load_strategy;
    }
}
