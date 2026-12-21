// WebView2 COM event & completed callbacks, controller, environment, and settings
// Ported from crates.io/webview2-com@0.39.1/src/callback.rs
const std = @import("std");
import { HResult, S_OK, E_FAIL, WebView2Error } from "./error.cp";
import { CoreWebView2EnvironmentOptions } from "./options.cp";

pub struct EventRegistrationToken {
    pub value: i64,

    pub static fn invalid(): EventRegistrationToken {
        return EventRegistrationToken { value: 0 };
    }

    pub fn isValid(): bool {
        return _.value != 0;
    }
}

/// Complete catalog of WebView2 COM event handler interfaces (matching callback.rs).
pub enum WebView2EventKind: u16 {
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
    ProfileDeleted,
}

/// Complete catalog of WebView2 COM completed handler interfaces (matching callback.rs).
pub enum WebView2CompletedKind: u16 {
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
    GetProcessExtendedInfosCompleted,
}

pub fn eventKindName(kind: WebView2EventKind): []const u8 {
    return switch (kind) {
        .IsDefaultDownloadDialogOpenChanged => "ICoreWebView2IsDefaultDownloadDialogOpenChangedEventHandler",
        .IsDocumentPlayingAudioChanged => "ICoreWebView2IsDocumentPlayingAudioChangedEventHandler",
        .IsMutedChanged => "ICoreWebView2IsMutedChangedEventHandler",
        .NewBrowserVersionAvailable => "ICoreWebView2NewBrowserVersionAvailableEventHandler",
        .ContainsFullScreenElementChanged => "ICoreWebView2ContainsFullScreenElementChangedEventHandler",
        .ContentLoading => "ICoreWebView2ContentLoadingEventHandler",
        .DocumentTitleChanged => "ICoreWebView2DocumentTitleChangedEventHandler",
        .DOMContentLoaded => "ICoreWebView2DOMContentLoadedEventHandler",
        .HistoryChanged => "ICoreWebView2HistoryChangedEventHandler",
        .NavigationCompleted => "ICoreWebView2NavigationCompletedEventHandler",
        .NavigationStarting => "ICoreWebView2NavigationStartingEventHandler",
        .NewWindowRequested => "ICoreWebView2NewWindowRequestedEventHandler",
        .PermissionRequested => "ICoreWebView2PermissionRequestedEventHandler",
        .ProcessFailed => "ICoreWebView2ProcessFailedEventHandler",
        .ScriptDialogOpening => "ICoreWebView2ScriptDialogOpeningEventHandler",
        .SourceChanged => "ICoreWebView2SourceChangedEventHandler",
        .WebMessageReceived => "ICoreWebView2WebMessageReceivedEventHandler",
        .WebResourceRequested => "ICoreWebView2WebResourceRequestedEventHandler",
        .WebResourceResponseReceived => "ICoreWebView2WebResourceResponseReceivedEventHandler",
        .WindowCloseRequested => "ICoreWebView2WindowCloseRequestedEventHandler",
        .AcceleratorKeyPressed => "ICoreWebView2AcceleratorKeyPressedEventHandler",
        .FocusChanged => "ICoreWebView2FocusChangedEventHandler",
        .MoveFocusRequested => "ICoreWebView2MoveFocusRequestedEventHandler",
        .RasterizationScaleChanged => "ICoreWebView2RasterizationScaleChangedEventHandler",
        .ZoomFactorChanged => "ICoreWebView2ZoomFactorChangedEventHandler",
        .BytesReceivedChanged => "ICoreWebView2BytesReceivedChangedEventHandler",
        .DownloadStarting => "ICoreWebView2DownloadStartingEventHandler",
        .EstimatedEndTimeChanged => "ICoreWebView2EstimatedEndTimeChangedEventHandler",
        .StateChanged => "ICoreWebView2StateChangedEventHandler",
        .FrameCreated => "ICoreWebView2FrameCreatedEventHandler",
        .FrameDestroyed => "ICoreWebView2FrameDestroyedEventHandler",
        .FrameNameChanged => "ICoreWebView2FrameNameChangedEventHandler",
        .FrameNavigationStarting => "ICoreWebView2FrameNavigationStartingEventHandler",
        .FrameNavigationCompleted => "ICoreWebView2FrameNavigationCompletedEventHandler",
        .FrameContentLoading => "ICoreWebView2FrameContentLoadingEventHandler",
        .FrameDOMContentLoaded => "ICoreWebView2FrameDOMContentLoadedEventHandler",
        .FrameWebMessageReceived => "ICoreWebView2FrameWebMessageReceivedEventHandler",
        .FramePermissionRequested => "ICoreWebView2FramePermissionRequestedEventHandler",
        .DevToolsProtocolEventReceived => "ICoreWebView2DevToolsProtocolEventReceivedEventHandler",
        .CursorChanged => "ICoreWebView2CursorChangedEventHandler",
        .BasicAuthenticationRequested => "ICoreWebView2BasicAuthenticationRequestedEventHandler",
        .ContextMenuRequested => "ICoreWebView2ContextMenuRequestedEventHandler",
        .CustomItemSelected => "ICoreWebView2CustomItemSelectedEventHandler",
        .StatusBarTextChanged => "ICoreWebView2StatusBarTextChangedEventHandler",
        .ServerCertificateErrorDetected => "ICoreWebView2ServerCertificateErrorDetectedEventHandler",
        .FaviconChanged => "ICoreWebView2FaviconChangedEventHandler",
        .LaunchingExternalUriScheme => "ICoreWebView2LaunchingExternalUriSchemeEventHandler",
        .ClientCertificateRequested => "ICoreWebView2ClientCertificateRequestedEventHandler",
        .BrowserProcessExited => "ICoreWebView2BrowserProcessExitedEventHandler",
        .ProcessInfosChanged => "ICoreWebView2ProcessInfosChangedEventHandler",
        .NonClientRegionChanged => "ICoreWebView2NonClientRegionChangedEventHandler",
        .NotificationReceived => "ICoreWebView2NotificationReceivedEventHandler",
        .NotificationCloseRequested => "ICoreWebView2NotificationCloseRequestedEventHandler",
        .SaveAsUIShowing => "ICoreWebView2SaveAsUIShowingEventHandler",
        .ScreenCaptureStarting => "ICoreWebView2ScreenCaptureStartingEventHandler",
        .SaveFileSecurityCheckStarting => "ICoreWebView2SaveFileSecurityCheckStartingEventHandler",
        .ProfileDeleted => "ICoreWebView2ProfileDeletedEventHandler",
    };
}

pub fn completedKindName(kind: WebView2CompletedKind): []const u8 {
    return switch (kind) {
        .CreateCoreWebView2EnvironmentCompleted => "ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler",
        .CreateCoreWebView2ControllerCompleted => "ICoreWebView2CreateCoreWebView2ControllerCompletedHandler",
        .CreateCoreWebView2CompositionControllerCompleted => "ICoreWebView2CreateCoreWebView2CompositionControllerCompletedHandler",
        .AddScriptToExecuteOnDocumentCreatedCompleted => "ICoreWebView2AddScriptToExecuteOnDocumentCreatedCompletedHandler",
        .CallDevToolsProtocolMethodCompleted => "ICoreWebView2CallDevToolsProtocolMethodCompletedHandler",
        .CapturePreviewCompleted => "ICoreWebView2CapturePreviewCompletedHandler",
        .ExecuteScriptCompleted => "ICoreWebView2ExecuteScriptCompletedHandler",
        .ExecuteScriptWithResultCompleted => "ICoreWebView2ExecuteScriptWithResultCompletedHandler",
        .GetCookiesCompleted => "ICoreWebView2GetCookiesCompletedHandler",
        .TrySuspendCompleted => "ICoreWebView2TrySuspendCompletedHandler",
        .PrintToPdfCompleted => "ICoreWebView2PrintToPdfCompletedHandler",
        .PrintToPdfStreamCompleted => "ICoreWebView2PrintToPdfStreamCompletedHandler",
        .PrintCompleted => "ICoreWebView2PrintCompletedHandler",
        .ClearBrowsingDataCompleted => "ICoreWebView2ClearBrowsingDataCompletedHandler",
        .ClearServerCertificateErrorActionsCompleted => "ICoreWebView2ClearServerCertificateErrorActionsCompletedHandler",
        .GetFaviconCompleted => "ICoreWebView2GetFaviconCompletedHandler",
        .BrowserExtensionEnableCompleted => "ICoreWebView2BrowserExtensionEnableCompletedHandler",
        .BrowserExtensionRemoveCompleted => "ICoreWebView2BrowserExtensionRemoveCompletedHandler",
        .ProfileAddBrowserExtensionCompleted => "ICoreWebView2ProfileAddBrowserExtensionCompletedHandler",
        .ProfileGetBrowserExtensionsCompleted => "ICoreWebView2ProfileGetBrowserExtensionsCompletedHandler",
        .ShowSaveAsUICompleted => "ICoreWebView2ShowSaveAsUICompletedHandler",
        .GetProcessExtendedInfosCompleted => "ICoreWebView2GetProcessExtendedInfosCompletedHandler",
    };
}

pub struct WebView2EventArgs {
    pub uri: []const u8,
    pub payload: []const u8,
    pub navigation_id: u64,
    pub is_user_initiated: bool,
    pub is_redirected: bool,
    pub cancel: bool,
    pub handled: bool,
    pub http_status_code: i32,

    pub static fn navigation(uri: []const u8, nav_id: u64): WebView2EventArgs {
        return WebView2EventArgs {
            uri: uri,
            payload: "",
            navigation_id: nav_id,
            is_user_initiated: true,
            is_redirected: false,
            cancel: false,
            handled: false,
            http_status_code: 200,
        };
    }

    pub static fn webMessage(source_uri: []const u8, json_payload: []const u8): WebView2EventArgs {
        return WebView2EventArgs {
            uri: source_uri,
            payload: json_payload,
            navigation_id: 0,
            is_user_initiated: false,
            is_redirected: false,
            cancel: false,
            handled: false,
            http_status_code: 0,
        };
    }

    pub static fn empty(): WebView2EventArgs {
        return WebView2EventArgs {
            uri: "",
            payload: "",
            navigation_id: 0,
            is_user_initiated: false,
            is_redirected: false,
            cancel: false,
            handled: false,
            http_status_code: 0,
        };
    }
}

pub const EventCallbackFn = *const fn (user_data: usize, args: *WebView2EventArgs) HResult;
pub const CompletedCallbackFn = *const fn (user_data: usize, hr: HResult, result_json: []const u8) HResult;

pub struct EventHandlerEntry {
    pub token: EventRegistrationToken,
    pub kind: WebView2EventKind,
    pub callback: EventCallbackFn,
    pub user_data: usize,
    pub invoke_count: usize,
    pub active: bool,
}

pub struct CompletedHandlerEntry {
    pub id: u64,
    pub kind: WebView2CompletedKind,
    pub callback: CompletedCallbackFn,
    pub user_data: usize,
    pub completed: bool,
    pub last_hr: HResult,
}

pub struct CallbackRegistry {
    pub events: std.ArrayList(EventHandlerEntry),
    pub completions: std.ArrayList(CompletedHandlerEntry),
    pub next_token: i64,
    pub next_completion_id: u64,

    pub static fn init(): CallbackRegistry {
        return CallbackRegistry {
            events: .empty,
            completions: .empty,
            next_token: 1,
            next_completion_id: 1,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.events.deinit(allocator);
        _.completions.deinit(allocator);
    }

    pub fn addEventHandler(
        *_,
        allocator: std.mem.Allocator,
        kind: WebView2EventKind,
        callback: EventCallbackFn,
        user_data: usize,
    ): !EventRegistrationToken {
        const tok = EventRegistrationToken { value: _.next_token };
        _.next_token += 1;
        try _.events.append(allocator, EventHandlerEntry {
            token: tok,
            kind: kind,
            callback: callback,
            user_data: user_data,
            invoke_count: 0,
            active: true,
        });
        return tok;
    }

    pub fn removeEventHandler(*_, token: EventRegistrationToken): bool {
        for (*entry of _.events.items) {
            if (entry.token.value == token.value and entry.active) {
                entry.active = false;
                return true;
            }
        }
        return false;
    }

    pub fn dispatchEvent(*_, kind: WebView2EventKind, args: *WebView2EventArgs): HResult {
        let last_hr = HResult.ok();
        for (*entry of _.events.items) {
            if (entry.active and entry.kind == kind) {
                entry.invoke_count += 1;
                const hr = entry.callback(entry.user_data, args);
                if (hr.isErr()) {
                    last_hr = hr;
                }
            }
        }
        return last_hr;
    }

    pub fn activeEventCount(kind: WebView2EventKind): usize {
        let count: usize = 0;
        for (entry of _.events.items) {
            if (entry.active and entry.kind == kind) count += 1;
        }
        return count;
    }

    pub fn registerCompleted(
        *_,
        allocator: std.mem.Allocator,
        kind: WebView2CompletedKind,
        callback: CompletedCallbackFn,
        user_data: usize,
    ): !u64 {
        const id = _.next_completion_id;
        _.next_completion_id += 1;
        try _.completions.append(allocator, CompletedHandlerEntry {
            id: id,
            kind: kind,
            callback: callback,
            user_data: user_data,
            completed: false,
            last_hr: HResult.ok(),
        });
        return id;
    }

    /// Invoke a one-shot CompletedHandler (FnOnce semantics: cannot fire twice).
    pub fn invokeCompleted(*_, id: u64, hr: HResult, result_json: []const u8): !HResult {
        for (*entry of _.completions.items) {
            if (entry.id == id) {
                if (entry.completed) return WebView2Error.AlreadyCompleted;
                entry.completed = true;
                const cb_hr = entry.callback(entry.user_data, hr, result_json);
                entry.last_hr = cb_hr;
                return cb_hr;
            }
        }
        return WebView2Error.NotFound;
    }
}

pub struct CoreWebView2Settings {
    pub is_script_enabled: bool,
    pub is_web_message_enabled: bool,
    pub are_default_script_dialogs_enabled: bool,
    pub is_status_bar_enabled: bool,
    pub are_dev_tools_enabled: bool,
    pub are_default_context_menus_enabled: bool,
    pub are_host_objects_allowed: bool,
    pub is_zoom_control_enabled: bool,
    pub is_built_in_error_page_enabled: bool,
    pub are_browser_accelerator_keys_enabled: bool,
    pub is_general_autofill_enabled: bool,
    pub is_password_autosave_enabled: bool,
    pub is_pinch_zoom_enabled: bool,
    pub is_swipe_navigation_enabled: bool,
    pub user_agent: []u8,

    pub static fn init(allocator: std.mem.Allocator): !CoreWebView2Settings {
        const ua = try unsafe { allocator.dupe(u8, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) Edg/136.0.0.0") };
        return CoreWebView2Settings {
            is_script_enabled: true,
            is_web_message_enabled: true,
            are_default_script_dialogs_enabled: true,
            is_status_bar_enabled: true,
            are_dev_tools_enabled: true,
            are_default_context_menus_enabled: true,
            are_host_objects_allowed: true,
            is_zoom_control_enabled: true,
            is_built_in_error_page_enabled: true,
            are_browser_accelerator_keys_enabled: true,
            is_general_autofill_enabled: true,
            is_password_autosave_enabled: false,
            is_pinch_zoom_enabled: true,
            is_swipe_navigation_enabled: true,
            user_agent: ua,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.user_agent); }
    }

    pub fn setUserAgent(*_, allocator: std.mem.Allocator, ua: []const u8): !void {
        const dup = try unsafe { allocator.dupe(u8, ua) };
        unsafe { allocator.free(_.user_agent); }
        _.user_agent = dup;
    }
}

pub struct RectI32 {
    pub left: i32,
    pub top: i32,
    pub right: i32,
    pub bottom: i32,

    pub fn width(): i32 {
        return _.right - _.left;
    }

    pub fn height(): i32 {
        return _.bottom - _.top;
    }
}

pub struct CoreWebView2Controller {
    pub parent_hwnd: usize,
    pub bounds: RectI32,
    pub is_visible: bool,
    pub zoom_factor: f64,
    pub current_source: []u8,
    pub document_title: []u8,
    pub next_nav_id: u64,
    pub settings: CoreWebView2Settings,
    pub callbacks: CallbackRegistry,
    pub closed: bool,

    pub static fn create(
        allocator: std.mem.Allocator,
        parent_hwnd: usize,
        options: *const CoreWebView2EnvironmentOptions,
    ): !CoreWebView2Controller {
        try options.validate();
        const src = try unsafe { allocator.dupe(u8, "about:blank") };
        errdefer { unsafe { allocator.free(src); } }
        const title = try unsafe { allocator.dupe(u8, "") };
        errdefer { unsafe { allocator.free(title); } }
        const settings = try CoreWebView2Settings.init(allocator);
        return CoreWebView2Controller {
            parent_hwnd: parent_hwnd,
            bounds: RectI32 { left: 0, top: 0, right: 800, bottom: 600 },
            is_visible: true,
            zoom_factor: 1.0,
            current_source: src,
            document_title: title,
            next_nav_id: 1,
            settings: settings,
            callbacks: CallbackRegistry.init(),
            closed: false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.current_source); }
        unsafe { allocator.free(_.document_title); }
        _.settings.deinit(allocator);
        _.callbacks.deinit(allocator);
    }

    pub fn setBounds(*_, bounds: RectI32) {
        _.bounds = bounds;
    }

    pub fn setIsVisible(*_, visible: bool) {
        _.is_visible = visible;
    }

    pub fn setZoomFactor(*_, factor: f64): !void {
        if (factor <= 0.0) return WebView2Error.InvalidArgument;
        _.zoom_factor = factor;
        let args = WebView2EventArgs.empty();
        * = _.callbacks.dispatchEvent(WebView2EventKind.ZoomFactorChanged, &args);
    }

    pub fn navigate(*_, allocator: std.mem.Allocator, uri: []const u8): !bool {
        if (_.closed) return WebView2Error.InvalidState;
        const nav_id = _.next_nav_id;
        _.next_nav_id += 1;
        let start_args = WebView2EventArgs.navigation(uri, nav_id);
        * = _.callbacks.dispatchEvent(WebView2EventKind.NavigationStarting, &start_args);
        if (start_args.cancel) {
            return false;
        }
        const dup = try unsafe { allocator.dupe(u8, uri) };
        unsafe { allocator.free(_.current_source); }
        _.current_source = dup;
        let src_args = WebView2EventArgs.navigation(uri, nav_id);
        * = _.callbacks.dispatchEvent(WebView2EventKind.SourceChanged, &src_args);
        let done_args = WebView2EventArgs.navigation(uri, nav_id);
        * = _.callbacks.dispatchEvent(WebView2EventKind.NavigationCompleted, &done_args);
        return true;
    }

    pub fn postWebMessageAsJson(*_, json_msg: []const u8): !void {
        if (_.closed) return WebView2Error.InvalidState;
        if (!_.settings.is_web_message_enabled) return WebView2Error.InvalidState;
        let args = WebView2EventArgs.webMessage(_.current_source, json_msg);
        * = _.callbacks.dispatchEvent(WebView2EventKind.WebMessageReceived, &args);
    }

    pub fn executeScript(
        *_,
        allocator: std.mem.Allocator,
        script: []const u8,
        callback: CompletedCallbackFn,
        user_data: usize,
    ): !HResult {
        if (_.closed) return WebView2Error.InvalidState;
        if (!_.settings.is_script_enabled) {
            return HResult.fromCode(E_FAIL);
        }
        const cid = try _.callbacks.registerCompleted(
            allocator,
            WebView2CompletedKind.ExecuteScriptCompleted,
            callback,
            user_data,
        );
        const result_json = if (script.len == 0) "null" else "\"ok\"";
        return _.callbacks.invokeCompleted(cid, HResult.ok(), result_json);
    }

    pub fn close(*_) {
        _.closed = true;
        _.is_visible = false;
    }
}
