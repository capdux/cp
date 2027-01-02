// packages/chromium-bidi/src/log_emulation.cp
// Pure-CP port of `src/bidiMapper/modules/log/` (`LogManager.js`, `logHelper.js`)
// and `src/bidiMapper/modules/emulation/EmulationProcessor.js`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { eqIgnoreCase } from "cap:ascii";
import { BidiException } from "./protocol_errors.cp";

/// WebDriver BiDi `log.Level`.
pub enum BidiLogLevel {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3,
}

pub fn bidiLogLevelStr(l: BidiLogLevel): string {
    return switch (l) {
        BidiLogLevel.Debug => "debug",
        BidiLogLevel.Info => "info",
        BidiLogLevel.Warn => "warn",
        BidiLogLevel.Error => "error",
    };
}

/// Map CDP `Runtime.consoleAPICalled` method name to BiDi `log.Level` (`LogManager.js`).
pub fn consoleMethodToLogLevel(method: string): BidiLogLevel {
    if (eqIgnoreCase(method, "error") || eqIgnoreCase(method, "assert")) return BidiLogLevel.Error;
    if (eqIgnoreCase(method, "warning") || eqIgnoreCase(method, "warn")) return BidiLogLevel.Warn;
    if (eqIgnoreCase(method, "debug") || eqIgnoreCase(method, "trace")) return BidiLogLevel.Debug;
    return BidiLogLevel.Info;
}

/// WebDriver BiDi `log.Entry` (`console` | `javascript`).
pub struct BidiLogEntry {
    pub entryType: string = "console";
    pub level: BidiLogLevel = BidiLogLevel.Info;
    pub method: string = "log";
    pub text: string = "";
    pub realmId: string = "";
    pub contextId: string = "";
    pub timestampMs: u64 = 0;
}

/// Manages `log.entryAdded` translation from CDP console/exception events (`LogManager.js`).
pub struct LogManager {
    pub entries: ManagedVec<BidiLogEntry>;

    pub static fn init(): LogManager {
        return LogManager{ entries: ManagedVec<BidiLogEntry>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.entries.deinit();
    }

    pub fn onConsoleApiCalled(
        *_,
        alloc: std.mem.Allocator,
        method: string,
        text: string,
        realmId: string,
        contextId: string,
        timestampMs: u64,
    ): BidiLogEntry! {
        const entry = BidiLogEntry{
            entryType: "console",
            level: consoleMethodToLogLevel(method),
            method: method,
            text: text,
            realmId: realmId,
            contextId: contextId,
            timestampMs: timestampMs,
        };
        if (_.entries.capacity() == 0) _.entries.alloc = alloc;
        try _.entries.push(entry);
        return entry;
    }

    pub fn onExceptionThrown(
        *_,
        alloc: std.mem.Allocator,
        text: string,
        realmId: string,
        contextId: string,
        timestampMs: u64,
    ): BidiLogEntry! {
        const entry = BidiLogEntry{
            entryType: "javascript",
            level: BidiLogLevel.Error,
            method: "",
            text: text,
            realmId: realmId,
            contextId: contextId,
            timestampMs: timestampMs,
        };
        if (_.entries.capacity() == 0) _.entries.alloc = alloc;
        try _.entries.push(entry);
        return entry;
    }
}

/// `emulation.GeolocationCoordinates`.
pub struct GeolocationOverride {
    pub latitude: f64 = 0.0;
    pub longitude: f64 = 0.0;
    pub accuracy: f64 = 1.0;
    pub altitude: f64? = null;
    pub heading: f64? = null;
    pub speed: f64? = null;

    pub fn validate(): BidiException? {
        if (_.latitude < -90.0 || _.latitude > 90.0) {
            return BidiException.invalidArgument("latitude must be between -90 and 90");
        }
        if (_.longitude < -180.0 || _.longitude > 180.0) {
            return BidiException.invalidArgument("longitude must be between -180 and 180");
        }
        if (_.accuracy < 0.0) {
            return BidiException.invalidArgument("accuracy must be >= 0");
        }
        return null;
    }
}

/// `emulation.ScreenOrientation`.
pub enum ScreenOrientationType {
    PortraitPrimary = 0,
    PortraitSecondary = 1,
    LandscapePrimary = 2,
    LandscapeSecondary = 3,
}

pub struct ScreenOrientationOverride {
    pub orientationType: ScreenOrientationType = ScreenOrientationType.PortraitPrimary,
    pub naturalAngle: u16 = 0,
}

/// `emulation.ForcedColorsModeTheme`.
pub enum ForcedColorsTheme {
    None = 0,
    Light = 1,
    Dark = 2,
}

/// Emulation state snapshot per browsing/user context (`EmulationProcessor.js`).
pub struct EmulationState {
    pub scopeId: string = "global";
    pub geolocation: GeolocationOverride? = null;
    pub locale: string? = null;
    pub timezone: string? = null;
    pub userAgent: string? = null;
    pub scriptingEnabled: bool = true;
    pub offline: bool = false;
    pub maxTouchPoints: u32? = null;
    pub screenOrientation: ScreenOrientationOverride? = null;
    pub forcedColors: ForcedColorsTheme = ForcedColorsTheme.None;
}

/// Emulation override processor (`EmulationProcessor.js`).
pub struct EmulationProcessor {
    pub states: ManagedVec<EmulationState>;

    pub static fn init(): EmulationProcessor {
        return EmulationProcessor{ states: ManagedVec<EmulationState>.init(std.heap.page_allocator) };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.states.deinit();
    }

    fn getOrCreate(*_, alloc: std.mem.Allocator, scopeId: string): usize! {
        let i: usize = 0;
        while (i < _.states.items.len) {
            if (std.mem.eql(u8, _.states.items[i].scopeId, scopeId)) return i;
            i += 1;
        }
        if (_.states.capacity() == 0) _.states.alloc = alloc;
        try _.states.push(EmulationState{ scopeId: scopeId });
        return _.states.items.len - 1;
    }

    pub fn setGeolocationOverride(*_, alloc: std.mem.Allocator, scopeId: string, coords: GeolocationOverride?): BidiException?! {
        if (c := coords) {
            if (err := c.validate()) return err;
        }
        const idx = try _.getOrCreate(alloc, scopeId);
        _.states.items[idx].geolocation = coords;
        return null;
    }

    pub fn setTimezoneOverride(*_, alloc: std.mem.Allocator, scopeId: string, tz: string?): void! {
        const idx = try _.getOrCreate(alloc, scopeId);
        _.states.items[idx].timezone = tz;
    }

    pub fn setLocaleOverride(*_, alloc: std.mem.Allocator, scopeId: string, locale: string?): void! {
        const idx = try _.getOrCreate(alloc, scopeId);
        _.states.items[idx].locale = locale;
    }

    pub fn setUserAgentOverride(*_, alloc: std.mem.Allocator, scopeId: string, ua: string?): void! {
        const idx = try _.getOrCreate(alloc, scopeId);
        _.states.items[idx].userAgent = ua;
    }

    pub fn setNetworkConditions(*_, alloc: std.mem.Allocator, scopeId: string, offline: bool): void! {
        const idx = try _.getOrCreate(alloc, scopeId);
        _.states.items[idx].offline = offline;
    }

    pub fn setScriptingEnabled(*_, alloc: std.mem.Allocator, scopeId: string, enabled: bool): void! {
        const idx = try _.getOrCreate(alloc, scopeId);
        _.states.items[idx].scriptingEnabled = enabled;
    }

    pub fn getState(scopeId: string): EmulationState? {
        let i: usize = 0;
        while (i < _.states.items.len) {
            if (std.mem.eql(u8, _.states.items[i].scopeId, scopeId)) return _.states.items[i];
            i += 1;
        }
        return null;
    }
}
