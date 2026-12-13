// Type definitions for CP

export class HResult {
    code: i32,
    fn ok(): HResult;
    fn fromCode(code: i32): HResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn toError(): !void;
    fn facility(): u16;
    fn statusCode(): u16;
    fn severity(): u1;
    fn description(): &[]u8;
}

export class WinMsg {
    hwnd: usize,
    message: u32,
    wparam: usize,
    lparam: isize,
    time: u32,
    pt_x: i32,
    pt_y: i32,
    fn empty(): WinMsg;
    fn appWakeup(): WinMsg;
    fn quit(exit_code: usize): WinMsg;
}

export class OneshotSlot {
    has_value: bool,
    result_code: i32,
    payload: ([]u8)?,
    canceled: bool,
    fn init(): OneshotSlot;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn send(_: auto, allocator: std.mem.Allocator, hr: i32, text: (&[]u8)?): !void;
    fn cancel(_: auto);
    fn tryRecv(): i32?;
}

export class MessagePump {
    queue: std.ArrayList(WinMsg),
    dispatched_count: usize,
    translated_count: usize,
    quit_received: bool,
    fn init(): MessagePump;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn postMessage(_: auto, allocator: std.mem.Allocator, msg: WinMsg): !void;
    fn postThreadAppKick(_: auto, allocator: std.mem.Allocator): !void;
    fn postQuit(_: auto, allocator: std.mem.Allocator, exit_code: usize): !void;
    fn pendingCount(): usize;
    fn pumpOnce(_: auto): !bool;
    fn waitWithPump(_: auto, slot: &mut OneshotSlot, max_iterations: usize): !HResult;
}

import { WebView2Error } from "./error.cp";
export class Pcwstr {
    units: (&[]u16)?,
    fn nullPtr(): Pcwstr;
    fn fromSlice(units: &[]u16): Pcwstr;
    fn isNull(): bool;
    fn lenW(): usize;
    fn isEmpty(): bool;
    fn codeUnits(): &[]u16;
}

export class Pwstr {
    units: ([]u16)?,
    fn nullPtr(): Pwstr;
    fn fromSlice(units: []u16): Pwstr;
    fn isNull(): bool;
    fn asPcwstr(): Pcwstr;
    fn lenW(): usize;
    fn capacityW(): usize;
    fn free(_: auto, allocator: std.mem.Allocator);
}

export class CoTaskMemRef {
    inner: Pcwstr,
    fn asPcwstr(): Pcwstr;
    fn isNull(): bool;
    fn lenW(): usize;
}

export class CoTaskMemMut {
    inner: Pwstr,
    fn asPwstr(): Pwstr;
    fn isNull(): bool;
}

export class CoTaskMemPwstr {
    ptr: Pwstr,
    owned: bool,
    fn empty(): CoTaskMemPwstr;
    fn fromPwstr(raw: Pwstr): CoTaskMemPwstr;
    fn fromStr(allocator: std.mem.Allocator, value: &[]u8): !CoTaskMemPwstr;
    fn asRef(): CoTaskMemRef;
    fn asMut(): CoTaskMemMut;
    fn take(_: auto): Pwstr;
    fn toString(allocator: std.mem.Allocator): ![]u8;
    fn isNull(): bool;
    fn lenW(): usize;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn encodeUtf16LeNullTerminated(allocator: std.mem.Allocator, source: &[]u8): ![]u16;
export fn decodeUtf16Lossy(allocator: std.mem.Allocator, units: &[]u16): ![]u8;
export fn stringFromPcwstr(allocator: std.mem.Allocator, source: Pcwstr): ![]u8;
export fn takePwstr(allocator: std.mem.Allocator, source: Pwstr): ![]u8;
export fn pwstrFromStr(allocator: std.mem.Allocator, source: &[]u8): !Pwstr;
export fn pcwstrEql(a: Pcwstr, b: Pcwstr): bool;
import { HResult, S_OK, E_POINTER, E_UNEXPECTED, WebView2Error } from "./error.cp";
import { Pwstr, Pcwstr, pwstrFromStr, stringFromPcwstr } from "./pwstr.cp";
export enum ChannelSearchKind {
    MostStable = 0,
    LeastStable = 1
}

export enum ScrollbarStyle {
    Default = 0,
    FluentOverlay = 1
}

export class ReleaseChannels {
    bits: u32,
    fn all(): ReleaseChannels;
    fn none(): ReleaseChannels;
    fn fromBits(bits: u32): ReleaseChannels;
    fn hasStable(): bool;
    fn hasBeta(): bool;
    fn hasDev(): bool;
    fn hasCanary(): bool;
    fn withChannel(channel_bit: u32): ReleaseChannels;
    fn withoutChannel(channel_bit: u32): ReleaseChannels;
    fn count(): u32;
}

export class CoreWebView2CustomSchemeRegistration {
    scheme_name: []u8,
    treat_as_secure: bool,
    allowed_origins: std.ArrayList([]u8),
    has_authority_component: bool,
    fn init(allocator: std.mem.Allocator, scheme_name: &[]u8): !CoreWebView2CustomSchemeRegistration;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !CoreWebView2CustomSchemeRegistration;
    fn schemeName(): &[]u8;
    fn schemeNamePwstr(allocator: std.mem.Allocator): !Pwstr;
    fn treatAsSecure(): bool;
    fn setTreatAsSecure(_: auto, value: bool);
    fn hasAuthorityComponent(): bool;
    fn setHasAuthorityComponent(_: auto, value: bool);
    fn addAllowedOrigin(_: auto, allocator: std.mem.Allocator, origin: &[]u8): !void;
    fn setAllowedOrigins(_: auto, allocator: std.mem.Allocator, origins: &[]&[]u8): !void;
    fn allowedOriginCount(): usize;
    fn allowedOriginAt(idx: usize): (&[]u8)?;
    fn getAllowedOriginsPwstr(allocator: std.mem.Allocator): ![]Pwstr;
    fn isOriginAllowed(origin: &[]u8): bool;
}

export class CoreWebView2EnvironmentOptions {
    additional_browser_arguments: []u8,
    language: []u8,
    target_compatible_browser_version: []u8,
    allow_single_sign_on_using_os_primary_account: bool,
    exclusive_user_data_folder_access: bool,
    is_custom_crash_reporting_enabled: bool,
    scheme_registrations: std.ArrayList(CoreWebView2CustomSchemeRegistration),
    enable_tracking_prevention: bool,
    are_browser_extensions_enabled: bool,
    channel_search_kind: ChannelSearchKind,
    release_channels: ReleaseChannels,
    scroll_bar_style: ScrollbarStyle,
    fn init(allocator: std.mem.Allocator): !CoreWebView2EnvironmentOptions;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn additionalBrowserArguments(): &[]u8;
    fn setAdditionalBrowserArguments(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn getAdditionalBrowserArgumentsPwstr(allocator: std.mem.Allocator): !Pwstr;
    fn setAdditionalBrowserArgumentsPcwstr(_: auto, allocator: std.mem.Allocator, value: Pcwstr): !void;
    fn getLanguage(): &[]u8;
    fn setLanguage(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn getLanguagePwstr(allocator: std.mem.Allocator): !Pwstr;
    fn setLanguagePcwstr(_: auto, allocator: std.mem.Allocator, value: Pcwstr): !void;
    fn targetCompatibleBrowserVersion(): &[]u8;
    fn setTargetCompatibleBrowserVersion(_: auto, allocator: std.mem.Allocator, value: &[]u8): !void;
    fn getTargetCompatibleBrowserVersionPwstr(allocator: std.mem.Allocator): !Pwstr;
    fn setTargetCompatibleBrowserVersionPcwstr(_: auto, allocator: std.mem.Allocator, value: Pcwstr): !void;
    fn allowSingleSignOnUsingOsPrimaryAccount(): bool;
    fn setAllowSingleSignOnUsingOsPrimaryAccount(_: auto, value: bool);
    fn exclusiveUserDataFolderAccess(): bool;
    fn setExclusiveUserDataFolderAccess(_: auto, value: bool);
    fn isCustomCrashReportingEnabled(): bool;
    fn setIsCustomCrashReportingEnabled(_: auto, value: bool);
    fn addCustomSchemeRegistration(_: auto, allocator: std.mem.Allocator, reg: CoreWebView2CustomSchemeRegistration): !void;
    fn schemeRegistrationCount(): usize;
    fn schemeRegistrationAt(_: auto, idx: usize): (&CoreWebView2CustomSchemeRegistration)?;
    fn findCustomScheme(_: auto, scheme: &[]u8): (&CoreWebView2CustomSchemeRegistration)?;
    fn clearCustomSchemeRegistrations(_: auto, allocator: std.mem.Allocator);
    fn enableTrackingPrevention(): bool;
    fn setEnableTrackingPrevention(_: auto, value: bool);
    fn areBrowserExtensionsEnabled(): bool;
    fn setAreBrowserExtensionsEnabled(_: auto, value: bool);
    fn channelSearchKind(): ChannelSearchKind;
    fn setChannelSearchKind(_: auto, value: ChannelSearchKind);
    fn releaseChannels(): ReleaseChannels;
    fn setReleaseChannels(_: auto, value: ReleaseChannels);
    fn scrollBarStyle(): ScrollbarStyle;
    fn setScrollBarStyle(_: auto, value: ScrollbarStyle);
    fn writeBoolOutParam(out_ptr: (&mut bool)?, value: bool): HResult;
    fn validate(): !void;
    fn buildSummary(allocator: std.mem.Allocator): ![]u8;
}

import { HResult, S_OK, E_FAIL, WebView2Error } from "./error.cp";
import { CoreWebView2EnvironmentOptions } from "./options.cp";
export class EventRegistrationToken {
    value: i64,
    fn invalid(): EventRegistrationToken;
    fn isValid(): bool;
}

export enum WebView2EventKind {
    IsDefaultDownloadDialogOpenChanged,
    IsDocumentPlayingAudioChanged,
    IsMutedChanged,
    NewBrowserVersionAvailable,
    ContainsFullScreenElementChanged,
    ContentLoading,
    DocumentTitleChanged,
    DOMContentLoaded,
    HistoryChanged,
    NavigationCompleted,
    NavigationStarting,
    NewWindowRequested,
    PermissionRequested,
    ProcessFailed,
    ScriptDialogOpening,
    SourceChanged,
    WebMessageReceived,
    WebResourceRequested,
    WebResourceResponseReceived,
    WindowCloseRequested,
    AcceleratorKeyPressed,
    FocusChanged,
    MoveFocusRequested,
    RasterizationScaleChanged,
    ZoomFactorChanged,
    BytesReceivedChanged,
    DownloadStarting,
    EstimatedEndTimeChanged,
    StateChanged,
    FrameCreated,
    FrameDestroyed,
    FrameNameChanged,
    FrameNavigationStarting,
    FrameNavigationCompleted,
    FrameContentLoading,
    FrameDOMContentLoaded,
    FrameWebMessageReceived,
    FramePermissionRequested,
    DevToolsProtocolEventReceived,
    CursorChanged,
    BasicAuthenticationRequested,
    ContextMenuRequested,
    CustomItemSelected,
    StatusBarTextChanged,
    ServerCertificateErrorDetected,
    FaviconChanged,
    LaunchingExternalUriScheme,
    ClientCertificateRequested,
    BrowserProcessExited,
    ProcessInfosChanged,
    NonClientRegionChanged,
    NotificationReceived,
    NotificationCloseRequested,
    SaveAsUIShowing,
    ScreenCaptureStarting,
    SaveFileSecurityCheckStarting,
    ProfileDeleted
}

export enum WebView2CompletedKind {
    CreateCoreWebView2EnvironmentCompleted,
    CreateCoreWebView2ControllerCompleted,
    CreateCoreWebView2CompositionControllerCompleted,
    AddScriptToExecuteOnDocumentCreatedCompleted,
    CallDevToolsProtocolMethodCompleted,
    CapturePreviewCompleted,
    ExecuteScriptCompleted,
    ExecuteScriptWithResultCompleted,
    GetCookiesCompleted,
    TrySuspendCompleted,
    PrintToPdfCompleted,
    PrintToPdfStreamCompleted,
    PrintCompleted,
    ClearBrowsingDataCompleted,
    ClearServerCertificateErrorActionsCompleted,
    GetFaviconCompleted,
    BrowserExtensionEnableCompleted,
    BrowserExtensionRemoveCompleted,
    ProfileAddBrowserExtensionCompleted,
    ProfileGetBrowserExtensionsCompleted,
    ShowSaveAsUICompleted,
    GetProcessExtendedInfosCompleted
}

export fn eventKindName(kind: WebView2EventKind): &[]u8;
export fn completedKindName(kind: WebView2CompletedKind): &[]u8;
export class WebView2EventArgs {
    uri: &[]u8,
    payload: &[]u8,
    navigation_id: u64,
    is_user_initiated: bool,
    is_redirected: bool,
    cancel: bool,
    handled: bool,
    http_status_code: i32,
    fn navigation(uri: &[]u8, nav_id: u64): WebView2EventArgs;
    fn webMessage(source_uri: &[]u8, json_payload: &[]u8): WebView2EventArgs;
    fn empty(): WebView2EventArgs;
}

export class EventHandlerEntry {
    token: EventRegistrationToken,
    kind: WebView2EventKind,
    callback: EventCallbackFn,
    user_data: usize,
    invoke_count: usize,
    active: bool,
}

export class CompletedHandlerEntry {
    id: u64,
    kind: WebView2CompletedKind,
    callback: CompletedCallbackFn,
    user_data: usize,
    completed: bool,
    last_hr: HResult,
}

export class CallbackRegistry {
    events: std.ArrayList(EventHandlerEntry),
    completions: std.ArrayList(CompletedHandlerEntry),
    next_token: i64,
    next_completion_id: u64,
    fn init(): CallbackRegistry;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn addEventHandler(_: auto, allocator: std.mem.Allocator, kind: WebView2EventKind, callback: EventCallbackFn, user_data: usize): !EventRegistrationToken;
    fn removeEventHandler(_: auto, token: EventRegistrationToken): bool;
    fn dispatchEvent(_: auto, kind: WebView2EventKind, args: &mut WebView2EventArgs): HResult;
    fn activeEventCount(kind: WebView2EventKind): usize;
    fn registerCompleted(_: auto, allocator: std.mem.Allocator, kind: WebView2CompletedKind, callback: CompletedCallbackFn, user_data: usize): !u64;
    fn invokeCompleted(_: auto, id: u64, hr: HResult, result_json: &[]u8): !HResult;
}

export class CoreWebView2Settings {
    is_script_enabled: bool,
    is_web_message_enabled: bool,
    are_default_script_dialogs_enabled: bool,
    is_status_bar_enabled: bool,
    are_dev_tools_enabled: bool,
    are_default_context_menus_enabled: bool,
    are_host_objects_allowed: bool,
    is_zoom_control_enabled: bool,
    is_built_in_error_page_enabled: bool,
    are_browser_accelerator_keys_enabled: bool,
    is_general_autofill_enabled: bool,
    is_password_autosave_enabled: bool,
    is_pinch_zoom_enabled: bool,
    is_swipe_navigation_enabled: bool,
    user_agent: []u8,
    fn init(allocator: std.mem.Allocator): !CoreWebView2Settings;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setUserAgent(_: auto, allocator: std.mem.Allocator, ua: &[]u8): !void;
}

export class RectI32 {
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,
    fn width(): i32;
    fn height(): i32;
}

export class CoreWebView2Controller {
    parent_hwnd: usize,
    bounds: RectI32,
    is_visible: bool,
    zoom_factor: f64,
    current_source: []u8,
    document_title: []u8,
    next_nav_id: u64,
    settings: CoreWebView2Settings,
    callbacks: CallbackRegistry,
    closed: bool,
    fn create(allocator: std.mem.Allocator, parent_hwnd: usize, options: &CoreWebView2EnvironmentOptions): !CoreWebView2Controller;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn setBounds(_: auto, bounds: RectI32);
    fn setIsVisible(_: auto, visible: bool);
    fn setZoomFactor(_: auto, factor: f64): !void;
    fn navigate(_: auto, allocator: std.mem.Allocator, uri: &[]u8): !bool;
    fn postWebMessageAsJson(_: auto, json_msg: &[]u8): !void;
    fn executeScript(_: auto, allocator: std.mem.Allocator, script: &[]u8, callback: CompletedCallbackFn, user_data: usize): !HResult;
    fn close(_: auto);
}

