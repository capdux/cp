// GraphiQL / Playground / Altair / Sandbox HTML Generators and IDE Plugin Configuration DTOs
const std = @import("std");
import { GqlErr, appendEscapedJsonString } from "./value.cp";

fn pushGqlU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushGqlI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return GqlErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct GraphiQLPluginMeta {
    pub name: string = "";
    pub cdn_url: string = "";
    pub enabled: bool = true;

    pub static fn init(): GraphiQLPluginMeta { return GraphiQLPluginMeta{}; }

    pub fn withName(*_, val: string): *GraphiQLPluginMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withCdnUrl(*_, val: string): *GraphiQLPluginMeta {
        _.cdn_url = val;
        return _;
    }

    pub fn getCdnUrl(): string {
        return _.cdn_url;
    }

    pub fn withEnabled(*_, val: bool): *GraphiQLPluginMeta {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn reset(*_) {
        _.name = "";
        _.cdn_url = "";
        _.enabled = true;
    }

    pub fn eql(other: GraphiQLPluginMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.cdn_url, other.cdn_url)) { return false; }
        if (_.enabled != other.enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cdn_url\":")?;
        appendEscapedJsonString(alloc, &out, _.cdn_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct GraphiQLHeaderDefault {
    pub name: string = "";
    pub value: string = "";
    pub editable: bool = true;

    pub static fn init(): GraphiQLHeaderDefault { return GraphiQLHeaderDefault{}; }

    pub fn withName(*_, val: string): *GraphiQLHeaderDefault {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withValue(*_, val: string): *GraphiQLHeaderDefault {
        _.value = val;
        return _;
    }

    pub fn getValue(): string {
        return _.value;
    }

    pub fn withEditable(*_, val: bool): *GraphiQLHeaderDefault {
        _.editable = val;
        return _;
    }

    pub fn getEditable(): bool {
        return _.editable;
    }

    pub fn reset(*_) {
        _.name = "";
        _.value = "";
        _.editable = true;
    }

    pub fn eql(other: GraphiQLHeaderDefault): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.value, other.value)) { return false; }
        if (_.editable != other.editable) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"value\":")?;
        appendEscapedJsonString(alloc, &out, _.value)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"editable\":")?;
        out.appendSlice(alloc, if (_.editable) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PlaygroundTabMeta {
    pub name: string = "Query";
    pub endpoint: string = "/graphql";
    pub query: string = "";
    pub variables: string = "{}";

    pub static fn init(): PlaygroundTabMeta { return PlaygroundTabMeta{}; }

    pub fn withName(*_, val: string): *PlaygroundTabMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withEndpoint(*_, val: string): *PlaygroundTabMeta {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withQuery(*_, val: string): *PlaygroundTabMeta {
        _.query = val;
        return _;
    }

    pub fn getQuery(): string {
        return _.query;
    }

    pub fn withVariables(*_, val: string): *PlaygroundTabMeta {
        _.variables = val;
        return _;
    }

    pub fn getVariables(): string {
        return _.variables;
    }

    pub fn reset(*_) {
        _.name = "Query";
        _.endpoint = "/graphql";
        _.query = "";
        _.variables = "{}";
    }

    pub fn eql(other: PlaygroundTabMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.query, other.query)) { return false; }
        if (!std.mem.eql(u8, _.variables, other.variables)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"query\":")?;
        appendEscapedJsonString(alloc, &out, _.query)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"variables\":")?;
        appendEscapedJsonString(alloc, &out, _.variables)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct PlaygroundSettingsDto {
    pub editor_theme: string = "dark";
    pub font_size: u16 = 14;
    pub cursor_shape: string = "line";
    pub polling_enabled: bool = false;

    pub static fn init(): PlaygroundSettingsDto { return PlaygroundSettingsDto{}; }

    pub fn withEditorTheme(*_, val: string): *PlaygroundSettingsDto {
        _.editor_theme = val;
        return _;
    }

    pub fn getEditorTheme(): string {
        return _.editor_theme;
    }

    pub fn withFontSize(*_, val: u16): *PlaygroundSettingsDto {
        _.font_size = val;
        return _;
    }

    pub fn getFontSize(): u16 {
        return _.font_size;
    }

    pub fn withCursorShape(*_, val: string): *PlaygroundSettingsDto {
        _.cursor_shape = val;
        return _;
    }

    pub fn getCursorShape(): string {
        return _.cursor_shape;
    }

    pub fn withPollingEnabled(*_, val: bool): *PlaygroundSettingsDto {
        _.polling_enabled = val;
        return _;
    }

    pub fn getPollingEnabled(): bool {
        return _.polling_enabled;
    }

    pub fn reset(*_) {
        _.editor_theme = "dark";
        _.font_size = 14;
        _.cursor_shape = "line";
        _.polling_enabled = false;
    }

    pub fn eql(other: PlaygroundSettingsDto): bool {
        if (!std.mem.eql(u8, _.editor_theme, other.editor_theme)) { return false; }
        if (_.font_size != other.font_size) { return false; }
        if (!std.mem.eql(u8, _.cursor_shape, other.cursor_shape)) { return false; }
        if (_.polling_enabled != other.polling_enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"editor_theme\":")?;
        appendEscapedJsonString(alloc, &out, _.editor_theme)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"font_size\":")?;
        pushGqlU64(alloc, &out, _.font_size as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"cursor_shape\":")?;
        appendEscapedJsonString(alloc, &out, _.cursor_shape)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"polling_enabled\":")?;
        out.appendSlice(alloc, if (_.polling_enabled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AltairPluginMeta {
    pub name: string = "";
    pub version: string = "1.0.0";
    pub enabled: bool = true;

    pub static fn init(): AltairPluginMeta { return AltairPluginMeta{}; }

    pub fn withName(*_, val: string): *AltairPluginMeta {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn withVersion(*_, val: string): *AltairPluginMeta {
        _.version = val;
        return _;
    }

    pub fn getVersion(): string {
        return _.version;
    }

    pub fn withEnabled(*_, val: bool): *AltairPluginMeta {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn reset(*_) {
        _.name = "";
        _.version = "1.0.0";
        _.enabled = true;
    }

    pub fn eql(other: AltairPluginMeta): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.version, other.version)) { return false; }
        if (_.enabled != other.enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        appendEscapedJsonString(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        appendEscapedJsonString(alloc, &out, _.version)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AltairWindowState {
    pub endpoint: string = "/graphql";
    pub subscriptions_url: string = "";
    pub query: string = "";
    pub variables: string = "{}";

    pub static fn init(): AltairWindowState { return AltairWindowState{}; }

    pub fn withEndpoint(*_, val: string): *AltairWindowState {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withSubscriptionsUrl(*_, val: string): *AltairWindowState {
        _.subscriptions_url = val;
        return _;
    }

    pub fn getSubscriptionsUrl(): string {
        return _.subscriptions_url;
    }

    pub fn withQuery(*_, val: string): *AltairWindowState {
        _.query = val;
        return _;
    }

    pub fn getQuery(): string {
        return _.query;
    }

    pub fn withVariables(*_, val: string): *AltairWindowState {
        _.variables = val;
        return _;
    }

    pub fn getVariables(): string {
        return _.variables;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.subscriptions_url = "";
        _.query = "";
        _.variables = "{}";
    }

    pub fn eql(other: AltairWindowState): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (!std.mem.eql(u8, _.subscriptions_url, other.subscriptions_url)) { return false; }
        if (!std.mem.eql(u8, _.query, other.query)) { return false; }
        if (!std.mem.eql(u8, _.variables, other.variables)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subscriptions_url\":")?;
        appendEscapedJsonString(alloc, &out, _.subscriptions_url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"query\":")?;
        appendEscapedJsonString(alloc, &out, _.query)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"variables\":")?;
        appendEscapedJsonString(alloc, &out, _.variables)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SandboxEmbedConfig {
    pub endpoint: string = "/graphql";
    pub include_cookies: bool = false;
    pub hide_cookie_toggle: bool = false;
    pub poll_interval_ms: u64 = 10000;

    pub static fn init(): SandboxEmbedConfig { return SandboxEmbedConfig{}; }

    pub fn withEndpoint(*_, val: string): *SandboxEmbedConfig {
        _.endpoint = val;
        return _;
    }

    pub fn getEndpoint(): string {
        return _.endpoint;
    }

    pub fn withIncludeCookies(*_, val: bool): *SandboxEmbedConfig {
        _.include_cookies = val;
        return _;
    }

    pub fn getIncludeCookies(): bool {
        return _.include_cookies;
    }

    pub fn withHideCookieToggle(*_, val: bool): *SandboxEmbedConfig {
        _.hide_cookie_toggle = val;
        return _;
    }

    pub fn getHideCookieToggle(): bool {
        return _.hide_cookie_toggle;
    }

    pub fn withPollIntervalMs(*_, val: u64): *SandboxEmbedConfig {
        _.poll_interval_ms = val;
        return _;
    }

    pub fn getPollIntervalMs(): u64 {
        return _.poll_interval_ms;
    }

    pub fn reset(*_) {
        _.endpoint = "/graphql";
        _.include_cookies = false;
        _.hide_cookie_toggle = false;
        _.poll_interval_ms = 10000;
    }

    pub fn eql(other: SandboxEmbedConfig): bool {
        if (!std.mem.eql(u8, _.endpoint, other.endpoint)) { return false; }
        if (_.include_cookies != other.include_cookies) { return false; }
        if (_.hide_cookie_toggle != other.hide_cookie_toggle) { return false; }
        if (_.poll_interval_ms != other.poll_interval_ms) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"endpoint\":")?;
        appendEscapedJsonString(alloc, &out, _.endpoint)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"include_cookies\":")?;
        out.appendSlice(alloc, if (_.include_cookies) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"hide_cookie_toggle\":")?;
        out.appendSlice(alloc, if (_.hide_cookie_toggle) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"poll_interval_ms\":")?;
        pushGqlU64(alloc, &out, _.poll_interval_ms as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdeCspPolicyMeta {
    pub script_src: string = "https://unpkg.com";
    pub style_src: string = "https://unpkg.com";
    pub connect_src: string = "self";

    pub static fn init(): IdeCspPolicyMeta { return IdeCspPolicyMeta{}; }

    pub fn withScriptSrc(*_, val: string): *IdeCspPolicyMeta {
        _.script_src = val;
        return _;
    }

    pub fn getScriptSrc(): string {
        return _.script_src;
    }

    pub fn withStyleSrc(*_, val: string): *IdeCspPolicyMeta {
        _.style_src = val;
        return _;
    }

    pub fn getStyleSrc(): string {
        return _.style_src;
    }

    pub fn withConnectSrc(*_, val: string): *IdeCspPolicyMeta {
        _.connect_src = val;
        return _;
    }

    pub fn getConnectSrc(): string {
        return _.connect_src;
    }

    pub fn reset(*_) {
        _.script_src = "https://unpkg.com";
        _.style_src = "https://unpkg.com";
        _.connect_src = "self";
    }

    pub fn eql(other: IdeCspPolicyMeta): bool {
        if (!std.mem.eql(u8, _.script_src, other.script_src)) { return false; }
        if (!std.mem.eql(u8, _.style_src, other.style_src)) { return false; }
        if (!std.mem.eql(u8, _.connect_src, other.connect_src)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"script_src\":")?;
        appendEscapedJsonString(alloc, &out, _.script_src)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"style_src\":")?;
        appendEscapedJsonString(alloc, &out, _.style_src)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"connect_src\":")?;
        appendEscapedJsonString(alloc, &out, _.connect_src)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdeRenderMetrics {
    pub ide_kind: string = "GraphiQL";
    pub html_bytes: usize = 0;
    pub has_subscriptions: bool = false;

    pub static fn init(): IdeRenderMetrics { return IdeRenderMetrics{}; }

    pub fn withIdeKind(*_, val: string): *IdeRenderMetrics {
        _.ide_kind = val;
        return _;
    }

    pub fn getIdeKind(): string {
        return _.ide_kind;
    }

    pub fn withHtmlBytes(*_, val: usize): *IdeRenderMetrics {
        _.html_bytes = val;
        return _;
    }

    pub fn getHtmlBytes(): usize {
        return _.html_bytes;
    }

    pub fn withHasSubscriptions(*_, val: bool): *IdeRenderMetrics {
        _.has_subscriptions = val;
        return _;
    }

    pub fn getHasSubscriptions(): bool {
        return _.has_subscriptions;
    }

    pub fn reset(*_) {
        _.ide_kind = "GraphiQL";
        _.html_bytes = 0;
        _.has_subscriptions = false;
    }

    pub fn eql(other: IdeRenderMetrics): bool {
        if (!std.mem.eql(u8, _.ide_kind, other.ide_kind)) { return false; }
        if (_.html_bytes != other.html_bytes) { return false; }
        if (_.has_subscriptions != other.has_subscriptions) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"ide_kind\":")?;
        appendEscapedJsonString(alloc, &out, _.ide_kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"html_bytes\":")?;
        pushGqlU64(alloc, &out, _.html_bytes as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"has_subscriptions\":")?;
        out.appendSlice(alloc, if (_.has_subscriptions) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdeStaticAssetRef {
    pub kind: string = "script";
    pub url: string = "";
    pub integrity: string = "";

    pub static fn init(): IdeStaticAssetRef { return IdeStaticAssetRef{}; }

    pub fn withKind(*_, val: string): *IdeStaticAssetRef {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn withUrl(*_, val: string): *IdeStaticAssetRef {
        _.url = val;
        return _;
    }

    pub fn getUrl(): string {
        return _.url;
    }

    pub fn withIntegrity(*_, val: string): *IdeStaticAssetRef {
        _.integrity = val;
        return _;
    }

    pub fn getIntegrity(): string {
        return _.integrity;
    }

    pub fn reset(*_) {
        _.kind = "script";
        _.url = "";
        _.integrity = "";
    }

    pub fn eql(other: IdeStaticAssetRef): bool {
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (!std.mem.eql(u8, _.url, other.url)) { return false; }
        if (!std.mem.eql(u8, _.integrity, other.integrity)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"kind\":")?;
        appendEscapedJsonString(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"url\":")?;
        appendEscapedJsonString(alloc, &out, _.url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"integrity\":")?;
        appendEscapedJsonString(alloc, &out, _.integrity)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdeAuthBannerConfig {
    pub enabled: bool = false;
    pub header_name: string = "Authorization";
    pub prefix: string = "Bearer ";

    pub static fn init(): IdeAuthBannerConfig { return IdeAuthBannerConfig{}; }

    pub fn withEnabled(*_, val: bool): *IdeAuthBannerConfig {
        _.enabled = val;
        return _;
    }

    pub fn getEnabled(): bool {
        return _.enabled;
    }

    pub fn withHeaderName(*_, val: string): *IdeAuthBannerConfig {
        _.header_name = val;
        return _;
    }

    pub fn getHeaderName(): string {
        return _.header_name;
    }

    pub fn withPrefix(*_, val: string): *IdeAuthBannerConfig {
        _.prefix = val;
        return _;
    }

    pub fn getPrefix(): string {
        return _.prefix;
    }

    pub fn reset(*_) {
        _.enabled = false;
        _.header_name = "Authorization";
        _.prefix = "Bearer ";
    }

    pub fn eql(other: IdeAuthBannerConfig): bool {
        if (_.enabled != other.enabled) { return false; }
        if (!std.mem.eql(u8, _.header_name, other.header_name)) { return false; }
        if (!std.mem.eql(u8, _.prefix, other.prefix)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"enabled\":")?;
        out.appendSlice(alloc, if (_.enabled) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"header_name\":")?;
        appendEscapedJsonString(alloc, &out, _.header_name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"prefix\":")?;
        appendEscapedJsonString(alloc, &out, _.prefix)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdeEndpointPreset {
    pub label: string = "Local";
    pub url: string = "/graphql";
    pub is_default: bool = true;

    pub static fn init(): IdeEndpointPreset { return IdeEndpointPreset{}; }

    pub fn withLabel(*_, val: string): *IdeEndpointPreset {
        _.label = val;
        return _;
    }

    pub fn getLabel(): string {
        return _.label;
    }

    pub fn withUrl(*_, val: string): *IdeEndpointPreset {
        _.url = val;
        return _;
    }

    pub fn getUrl(): string {
        return _.url;
    }

    pub fn withIsDefault(*_, val: bool): *IdeEndpointPreset {
        _.is_default = val;
        return _;
    }

    pub fn getIsDefault(): bool {
        return _.is_default;
    }

    pub fn reset(*_) {
        _.label = "Local";
        _.url = "/graphql";
        _.is_default = true;
    }

    pub fn eql(other: IdeEndpointPreset): bool {
        if (!std.mem.eql(u8, _.label, other.label)) { return false; }
        if (!std.mem.eql(u8, _.url, other.url)) { return false; }
        if (_.is_default != other.is_default) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"label\":")?;
        appendEscapedJsonString(alloc, &out, _.label)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"url\":")?;
        appendEscapedJsonString(alloc, &out, _.url)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"is_default\":")?;
        out.appendSlice(alloc, if (_.is_default) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdeSchemaDocsConfig {
    pub show_deprecated: bool = true;
    pub expand_depth: usize = 2;
    pub search_enabled: bool = true;

    pub static fn init(): IdeSchemaDocsConfig { return IdeSchemaDocsConfig{}; }

    pub fn withShowDeprecated(*_, val: bool): *IdeSchemaDocsConfig {
        _.show_deprecated = val;
        return _;
    }

    pub fn getShowDeprecated(): bool {
        return _.show_deprecated;
    }

    pub fn withExpandDepth(*_, val: usize): *IdeSchemaDocsConfig {
        _.expand_depth = val;
        return _;
    }

    pub fn getExpandDepth(): usize {
        return _.expand_depth;
    }

    pub fn withSearchEnabled(*_, val: bool): *IdeSchemaDocsConfig {
        _.search_enabled = val;
        return _;
    }

    pub fn getSearchEnabled(): bool {
        return _.search_enabled;
    }

    pub fn reset(*_) {
        _.show_deprecated = true;
        _.expand_depth = 2;
        _.search_enabled = true;
    }

    pub fn eql(other: IdeSchemaDocsConfig): bool {
        if (_.show_deprecated != other.show_deprecated) { return false; }
        if (_.expand_depth != other.expand_depth) { return false; }
        if (_.search_enabled != other.search_enabled) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"show_deprecated\":")?;
        out.appendSlice(alloc, if (_.show_deprecated) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"expand_depth\":")?;
        pushGqlU64(alloc, &out, _.expand_depth as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"search_enabled\":")?;
        out.appendSlice(alloc, if (_.search_enabled) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct IdeExportBundleMeta {
    pub format: string = "html";
    pub minified: bool = false;
    pub size_bytes: usize = 0;

    pub static fn init(): IdeExportBundleMeta { return IdeExportBundleMeta{}; }

    pub fn withFormat(*_, val: string): *IdeExportBundleMeta {
        _.format = val;
        return _;
    }

    pub fn getFormat(): string {
        return _.format;
    }

    pub fn withMinified(*_, val: bool): *IdeExportBundleMeta {
        _.minified = val;
        return _;
    }

    pub fn getMinified(): bool {
        return _.minified;
    }

    pub fn withSizeBytes(*_, val: usize): *IdeExportBundleMeta {
        _.size_bytes = val;
        return _;
    }

    pub fn getSizeBytes(): usize {
        return _.size_bytes;
    }

    pub fn reset(*_) {
        _.format = "html";
        _.minified = false;
        _.size_bytes = 0;
    }

    pub fn eql(other: IdeExportBundleMeta): bool {
        if (!std.mem.eql(u8, _.format, other.format)) { return false; }
        if (_.minified != other.minified) { return false; }
        if (_.size_bytes != other.size_bytes) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"format\":")?;
        appendEscapedJsonString(alloc, &out, _.format)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"minified\":")?;
        out.appendSlice(alloc, if (_.minified) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"size_bytes\":")?;
        pushGqlU64(alloc, &out, _.size_bytes as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub fn buildGraphiQLHtml(alloc: std.mem.Allocator, endpoint: string, title: string): ![]u8 {
    return std.fmt.allocPrint(alloc, "<!DOCTYPE html><html><head><title>{s}</title></head><body><div id=\"graphiql\" data-endpoint=\"{s}\"></div></body></html>", .{ title, endpoint });
}
