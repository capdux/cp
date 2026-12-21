// CoreWebView2EnvironmentOptions (1..8) and CoreWebView2CustomSchemeRegistration
// Ported from crates.io/webview2-com@0.39.1/src/options.rs
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { HResult, S_OK, E_POINTER, E_UNEXPECTED, WebView2Error } from "./error.cp";
import { Pwstr, Pcwstr, pwstrFromStr, stringFromPcwstr } from "./pwstr.cp";

pub const CORE_WEBVIEW_TARGET_PRODUCT_VERSION: []const u8 = "136.0.3240.48";

pub enum ChannelSearchKind: i32 {
    MostStable = 0,
    LeastStable = 1,
}

pub enum ScrollbarStyle: i32 {
    Default = 0,
    FluentOverlay = 1,
}

pub const RELEASE_CHANNEL_NONE: u32 = 0x0;
pub const RELEASE_CHANNEL_STABLE: u32 = 0x1;
pub const RELEASE_CHANNEL_BETA: u32 = 0x2;
pub const RELEASE_CHANNEL_DEV: u32 = 0x4;
pub const RELEASE_CHANNEL_CANARY: u32 = 0x8;
pub const RELEASE_CHANNEL_ALL: u32 =
    RELEASE_CHANNEL_STABLE | RELEASE_CHANNEL_BETA | RELEASE_CHANNEL_DEV | RELEASE_CHANNEL_CANARY;

pub struct ReleaseChannels {
    pub bits: u32,

    pub static fn all(): ReleaseChannels {
        return ReleaseChannels { bits: RELEASE_CHANNEL_ALL };
    }

    pub static fn none(): ReleaseChannels {
        return ReleaseChannels { bits: RELEASE_CHANNEL_NONE };
    }

    pub static fn fromBits(bits: u32): ReleaseChannels {
        return ReleaseChannels { bits: bits & RELEASE_CHANNEL_ALL };
    }

    pub fn hasStable(): bool {
        return (_.bits & RELEASE_CHANNEL_STABLE) != 0;
    }

    pub fn hasBeta(): bool {
        return (_.bits & RELEASE_CHANNEL_BETA) != 0;
    }

    pub fn hasDev(): bool {
        return (_.bits & RELEASE_CHANNEL_DEV) != 0;
    }

    pub fn hasCanary(): bool {
        return (_.bits & RELEASE_CHANNEL_CANARY) != 0;
    }

    pub fn withChannel(channel_bit: u32): ReleaseChannels {
        return ReleaseChannels { bits: (_.bits | channel_bit) & RELEASE_CHANNEL_ALL };
    }

    pub fn withoutChannel(channel_bit: u32): ReleaseChannels {
        return ReleaseChannels { bits: _.bits & ~channel_bit };
    }

    pub fn count(): u32 {
        let c: u32 = 0;
        if (_.hasStable()) c += 1;
        if (_.hasBeta()) c += 1;
        if (_.hasDev()) c += 1;
        if (_.hasCanary()) c += 1;
        return c;
    }
}

/// Implements ICoreWebView2CustomSchemeRegistration.
pub struct CoreWebView2CustomSchemeRegistration {
    pub scheme_name: []u8,
    pub treat_as_secure: bool,
    pub allowed_origins: std.ArrayList([]u8),
    pub has_authority_component: bool,

    pub static fn init(allocator: std.mem.Allocator, scheme_name: []const u8): !CoreWebView2CustomSchemeRegistration {
        const dup = try unsafe { allocator.dupe(u8, scheme_name) };
        return CoreWebView2CustomSchemeRegistration {
            scheme_name: dup,
            treat_as_secure: false,
            allowed_origins: .empty,
            has_authority_component: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.scheme_name); }
        for (origin of _.allowed_origins.items) {
            unsafe { allocator.free(origin); }
        }
        _.allowed_origins.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !CoreWebView2CustomSchemeRegistration {
        let copy = try CoreWebView2CustomSchemeRegistration.init(allocator, _.scheme_name);
        errdefer copy.deinit(allocator);
        copy.treat_as_secure = _.treat_as_secure;
        copy.has_authority_component = _.has_authority_component;
        for (origin of _.allowed_origins.items) {
            try copy.addAllowedOrigin(allocator, origin);
        }
        return copy;
    }

    pub fn schemeName(): []const u8 {
        return _.scheme_name;
    }

    pub fn schemeNamePwstr(allocator: std.mem.Allocator): !Pwstr {
        return pwstrFromStr(allocator, _.scheme_name);
    }

    pub fn treatAsSecure(): bool {
        return _.treat_as_secure;
    }

    pub fn setTreatAsSecure(*_, value: bool) {
        _.treat_as_secure = value;
    }

    pub fn hasAuthorityComponent(): bool {
        return _.has_authority_component;
    }

    pub fn setHasAuthorityComponent(*_, value: bool) {
        _.has_authority_component = value;
    }

    pub fn addAllowedOrigin(*_, allocator: std.mem.Allocator, origin: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, origin) };
        try _.allowed_origins.append(allocator, dup);
    }

    pub fn setAllowedOrigins(*_, allocator: std.mem.Allocator, origins: []const []const u8): !void {
        for (existing of _.allowed_origins.items) {
            unsafe { allocator.free(existing); }
        }
        _.allowed_origins.clearRetainingCapacity();
        for (origin of origins) {
            const dup = try unsafe { allocator.dupe(u8, origin) };
            try _.allowed_origins.append(allocator, dup);
        }
    }

    pub fn allowedOriginCount(): usize {
        return _.allowed_origins.items.len;
    }

    pub fn allowedOriginAt(idx: usize): ([]const u8)? {
        if (idx >= _.allowed_origins.items.len) return null;
        return _.allowed_origins.items[idx];
    }

    /// COM-style GetAllowedOrigins returning a freshly allocated slice of PWSTRs.
    pub fn getAllowedOriginsPwstr(allocator: std.mem.Allocator): ![]Pwstr {
        const count = _.allowed_origins.items.len;
        if (count == 0) {
            return unsafe { allocator.alloc(Pwstr, 0) };
        }
        let out = try unsafe { allocator.alloc(Pwstr, count) };
        let built: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < built) {
                out[k].free(allocator);
                k += 1;
            }
            unsafe { allocator.free(out); }
        }
        for (origin of _.allowed_origins.items) {
            out[built] = try pwstrFromStr(allocator, origin);
            built += 1;
        }
        return out;
    }

    /// Check whether a candidate origin is permitted by this scheme registration (supports '*' wildcard).
    pub fn isOriginAllowed(origin: []const u8): bool {
        for (pattern of _.allowed_origins.items) {
            if (std.mem.eql(u8, pattern, "*")) return true;
            if (std.mem.eql(u8, pattern, origin)) return true;
            if (pattern.len > 1 and pattern[pattern.len - 1] == '*') {
                const prefix = pattern[0..pattern.len - 1];
                if (std.mem.startsWith(u8, origin, prefix)) return true;
            }
        }
        return false;
    }
}

/// Implements ICoreWebView2EnvironmentOptions through ICoreWebView2EnvironmentOptions8.
pub struct CoreWebView2EnvironmentOptions {
    pub additional_browser_arguments: []u8,
    pub language: []u8,
    pub target_compatible_browser_version: []u8,
    pub allow_single_sign_on_using_os_primary_account: bool,
    pub exclusive_user_data_folder_access: bool,
    pub is_custom_crash_reporting_enabled: bool,
    pub scheme_registrations: std.ArrayList(CoreWebView2CustomSchemeRegistration),
    pub enable_tracking_prevention: bool,
    pub are_browser_extensions_enabled: bool,
    pub channel_search_kind: ChannelSearchKind,
    pub release_channels: ReleaseChannels,
    pub scroll_bar_style: ScrollbarStyle,

    pub static fn init(allocator: std.mem.Allocator): !CoreWebView2EnvironmentOptions {
        const args = try unsafe { allocator.dupe(u8, "") };
        errdefer { unsafe { allocator.free(args); } }
        const lang = try unsafe { allocator.dupe(u8, "") };
        errdefer { unsafe { allocator.free(lang); } }
        const ver = try unsafe { allocator.dupe(u8, CORE_WEBVIEW_TARGET_PRODUCT_VERSION) };
        return CoreWebView2EnvironmentOptions {
            additional_browser_arguments: args,
            language: lang,
            target_compatible_browser_version: ver,
            allow_single_sign_on_using_os_primary_account: false,
            exclusive_user_data_folder_access: false,
            is_custom_crash_reporting_enabled: false,
            scheme_registrations: .empty,
            enable_tracking_prevention: true,
            are_browser_extensions_enabled: false,
            channel_search_kind: ChannelSearchKind.MostStable,
            release_channels: ReleaseChannels.all(),
            scroll_bar_style: ScrollbarStyle.Default,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.additional_browser_arguments); }
        unsafe { allocator.free(_.language); }
        unsafe { allocator.free(_.target_compatible_browser_version); }
        for (*reg of _.scheme_registrations.items) {
            reg.deinit(allocator);
        }
        _.scheme_registrations.deinit(allocator);
    }

    // --- ICoreWebView2EnvironmentOptions (v1) ---

    pub fn additionalBrowserArguments(): []const u8 {
        return _.additional_browser_arguments;
    }

    pub fn setAdditionalBrowserArguments(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        const copy = try unsafe { allocator.dupe(u8, value) };
        unsafe { allocator.free(_.additional_browser_arguments); }
        _.additional_browser_arguments = copy;
    }

    pub fn getAdditionalBrowserArgumentsPwstr(allocator: std.mem.Allocator): !Pwstr {
        return pwstrFromStr(allocator, _.additional_browser_arguments);
    }

    pub fn setAdditionalBrowserArgumentsPcwstr(*_, allocator: std.mem.Allocator, value: Pcwstr): !void {
        const str = try stringFromPcwstr(allocator, value);
        unsafe { allocator.free(_.additional_browser_arguments); }
        _.additional_browser_arguments = str;
    }

    pub fn getLanguage(): []const u8 {
        return _.language;
    }

    pub fn setLanguage(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        const copy = try unsafe { allocator.dupe(u8, value) };
        unsafe { allocator.free(_.language); }
        _.language = copy;
    }

    pub fn getLanguagePwstr(allocator: std.mem.Allocator): !Pwstr {
        return pwstrFromStr(allocator, _.language);
    }

    pub fn setLanguagePcwstr(*_, allocator: std.mem.Allocator, value: Pcwstr): !void {
        const str = try stringFromPcwstr(allocator, value);
        unsafe { allocator.free(_.language); }
        _.language = str;
    }

    pub fn targetCompatibleBrowserVersion(): []const u8 {
        return _.target_compatible_browser_version;
    }

    pub fn setTargetCompatibleBrowserVersion(*_, allocator: std.mem.Allocator, value: []const u8): !void {
        const copy = try unsafe { allocator.dupe(u8, value) };
        unsafe { allocator.free(_.target_compatible_browser_version); }
        _.target_compatible_browser_version = copy;
    }

    pub fn getTargetCompatibleBrowserVersionPwstr(allocator: std.mem.Allocator): !Pwstr {
        return pwstrFromStr(allocator, _.target_compatible_browser_version);
    }

    pub fn setTargetCompatibleBrowserVersionPcwstr(*_, allocator: std.mem.Allocator, value: Pcwstr): !void {
        const str = try stringFromPcwstr(allocator, value);
        unsafe { allocator.free(_.target_compatible_browser_version); }
        _.target_compatible_browser_version = str;
    }

    pub fn allowSingleSignOnUsingOsPrimaryAccount(): bool {
        return _.allow_single_sign_on_using_os_primary_account;
    }

    pub fn setAllowSingleSignOnUsingOsPrimaryAccount(*_, value: bool) {
        _.allow_single_sign_on_using_os_primary_account = value;
    }

    // --- ICoreWebView2EnvironmentOptions2 ---

    pub fn exclusiveUserDataFolderAccess(): bool {
        return _.exclusive_user_data_folder_access;
    }

    pub fn setExclusiveUserDataFolderAccess(*_, value: bool) {
        _.exclusive_user_data_folder_access = value;
    }

    // --- ICoreWebView2EnvironmentOptions3 ---

    pub fn isCustomCrashReportingEnabled(): bool {
        return _.is_custom_crash_reporting_enabled;
    }

    pub fn setIsCustomCrashReportingEnabled(*_, value: bool) {
        _.is_custom_crash_reporting_enabled = value;
    }

    // --- ICoreWebView2EnvironmentOptions4 ---

    pub fn addCustomSchemeRegistration(*_, allocator: std.mem.Allocator, reg: CoreWebView2CustomSchemeRegistration): !void {
        try _.scheme_registrations.append(allocator, reg);
    }

    pub fn schemeRegistrationCount(): usize {
        return _.scheme_registrations.items.len;
    }

    pub fn schemeRegistrationAt(*_, idx: usize): (*const CoreWebView2CustomSchemeRegistration)? {
        if (idx >= _.scheme_registrations.items.len) return null;
        return &_.scheme_registrations.items[idx];
    }

    pub fn findCustomScheme(*_, scheme: []const u8): (*const CoreWebView2CustomSchemeRegistration)? {
        let idx: usize = 0;
        while (idx < _.scheme_registrations.items.len) : (idx += 1) {
            if (std.ascii.eqlIgnoreCase(_.scheme_registrations.items[idx].scheme_name, scheme)) {
                return &_.scheme_registrations.items[idx];
            }
        }
        return null;
    }

    pub fn clearCustomSchemeRegistrations(*_, allocator: std.mem.Allocator) {
        for (*reg of _.scheme_registrations.items) {
            reg.deinit(allocator);
        }
        _.scheme_registrations.clearRetainingCapacity();
    }

    // --- ICoreWebView2EnvironmentOptions5 ---

    pub fn enableTrackingPrevention(): bool {
        return _.enable_tracking_prevention;
    }

    pub fn setEnableTrackingPrevention(*_, value: bool) {
        _.enable_tracking_prevention = value;
    }

    // --- ICoreWebView2EnvironmentOptions6 ---

    pub fn areBrowserExtensionsEnabled(): bool {
        return _.are_browser_extensions_enabled;
    }

    pub fn setAreBrowserExtensionsEnabled(*_, value: bool) {
        _.are_browser_extensions_enabled = value;
    }

    // --- ICoreWebView2EnvironmentOptions7 ---

    pub fn channelSearchKind(): ChannelSearchKind {
        return _.channel_search_kind;
    }

    pub fn setChannelSearchKind(*_, value: ChannelSearchKind) {
        _.channel_search_kind = value;
    }

    pub fn releaseChannels(): ReleaseChannels {
        return _.release_channels;
    }

    pub fn setReleaseChannels(*_, value: ReleaseChannels) {
        _.release_channels = value;
    }

    // --- ICoreWebView2EnvironmentOptions8 ---

    pub fn scrollBarStyle(): ScrollbarStyle {
        return _.scroll_bar_style;
    }

    pub fn setScrollBarStyle(*_, value: ScrollbarStyle) {
        _.scroll_bar_style = value;
    }

    /// COM-style out-parameter validation helper (returns E_POINTER when target is null).
    pub fn writeBoolOutParam(out_ptr: (*bool)?, value: bool): HResult {
        if (p := out_ptr) {
            p.* = value;
            return HResult.fromCode(S_OK);
        }
        return HResult.fromCode(E_POINTER);
    }

    /// Validate that the options configuration is internally consistent for environment creation.
    pub fn validate(): !void {
        if (_.release_channels.bits == 0) {
            return WebView2Error.InvalidArgument;
        }
        for (reg of _.scheme_registrations.items) {
            if (reg.scheme_name.len == 0) {
                return WebView2Error.InvalidArgument;
            }
        }
    }

    /// Build a formatted command-line summary of active options.
    pub fn buildSummary(allocator: std.mem.Allocator): ![]u8 {
        let buf = OwnedBytes.init(allocator);
        try buf.appendSlice("ver=");
        try buf.appendSlice(_.target_compatible_browser_version);
        if (_.language.len > 0) {
            try buf.appendSlice(";lang=");
            try buf.appendSlice(_.language);
        }
        if (_.additional_browser_arguments.len > 0) {
            try buf.appendSlice(";args=");
            try buf.appendSlice(_.additional_browser_arguments);
        }
        if (_.enable_tracking_prevention) {
            try buf.appendSlice(";tracking_prevention=1");
        }
        if (_.are_browser_extensions_enabled) {
            try buf.appendSlice(";extensions=1");
        }
        if (_.scroll_bar_style == ScrollbarStyle.FluentOverlay) {
            try buf.appendSlice(";scrollbar=fluent");
        }
        return buf.toOwnedSlice();
    }
}
