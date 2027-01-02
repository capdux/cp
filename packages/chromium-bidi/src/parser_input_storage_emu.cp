// packages/chromium-bidi/src/parser_input_storage_emu.cp
// Pure-CP port of `src/protocol-parser/` for `input.*`, `storage.*`, `emulation.*`,
// `permissions.*`, `bluetooth.*`, and `webExtension.*` commands.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { BidiException } from "./protocol_errors.cp";
import { BidiCookie, CookieFilter } from "./storage_cookies.cp";
import { GeolocationOverride, ScreenOrientationOverride, ForcedColorsTheme } from "./log_emulation.cp";
import { PermissionState, BluetoothAdapterState, ExtensionInstallKind } from "./extensions_domains.cp";

/// Validated `input.setFiles` parameters.
pub struct SetFilesParams {
    pub context: string = "";
    pub elementSharedId: string = "";
    pub files: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.files.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        if (_.elementSharedId.len == 0) return BidiException.invalidArgument("element sharedId is required");
        return null;
    }
}

/// Validated `input.releaseActions` parameters.
pub struct ReleaseActionsParams {
    pub context: string = "";

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return null;
    }
}

/// Validated `storage.getCookies` / `storage.deleteCookies` parameters.
pub struct StorageCookieQueryParams {
    pub filter: CookieFilter = CookieFilter{},
    pub contextId: string = "";
    pub userContextId: string = "";
    pub sourceOrigin: string = "";

    pub fn validate(): BidiException? {
        if (_.contextId.len > 0 && _.userContextId.len > 0) {
            return BidiException.invalidArgument("Partition cannot specify both context and userContext");
        }
        return null;
    }
}

/// Validated `storage.setCookie` parameters.
pub struct StorageSetCookieParams {
    pub cookie: BidiCookie = BidiCookie{},
    pub contextId: string = "";
    pub userContextId: string = "";
    pub sourceOrigin: string = "";

    pub fn validate(): BidiException? {
        if (_.cookie.name.len == 0) return BidiException.invalidArgument("cookie.name is required");
        if (_.cookie.domain.len == 0) return BidiException.invalidArgument("cookie.domain is required");
        return null;
    }
}

/// Validated `emulation.setGeolocationOverride` parameters.
pub struct SetGeolocationParams {
    pub coordinates: GeolocationOverride? = null;
    pub simulatePositionUnavailable: bool = false;
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.contexts.items.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("Cannot specify both contexts and userContexts");
        }
        if (_.coordinates != null && _.simulatePositionUnavailable) {
            return BidiException.invalidArgument("Cannot specify both coordinates and error");
        }
        if (c := _.coordinates) {
            return c.validate();
        }
        return null;
    }
}

/// Validated `emulation.setTouchOverride` parameters.
pub struct SetTouchOverrideParams {
    pub maxTouchPoints: u32? = null;
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (mtp := _.maxTouchPoints) {
            if (mtp == 0) return BidiException.invalidArgument("maxTouchPoints must be >= 1 when set");
        }
        if (_.contexts.items.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("Cannot specify both contexts and userContexts");
        }
        return null;
    }
}

/// Validated `emulation.setForcedColorsModeThemeOverride` parameters.
pub struct SetForcedColorsParams {
    pub theme: ForcedColorsTheme = ForcedColorsTheme.None;
    pub contexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    pub userContexts: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.contexts.deinit();
        _.userContexts.deinit();
    }

    pub fn validate(): BidiException? {
        if (_.contexts.items.len > 0 && _.userContexts.items.len > 0) {
            return BidiException.invalidArgument("Cannot specify both contexts and userContexts");
        }
        return null;
    }
}

/// Validated `permissions.setPermission` parameters.
pub struct SetPermissionParams {
    pub permissionName: string = "";
    pub state: PermissionState = PermissionState.Prompt;
    pub origin: string = "";
    pub userContext: string = "default";

    pub fn validate(): BidiException? {
        if (_.permissionName.len == 0) return BidiException.invalidArgument("permission name is required");
        if (_.origin.len == 0) return BidiException.invalidArgument("origin is required");
        return null;
    }
}

/// Validated `bluetooth.simulateAdapter` parameters.
pub struct SimulateAdapterParams {
    pub context: string = "";
    pub state: BluetoothAdapterState = BluetoothAdapterState.PoweredOn;

    pub fn validate(): BidiException? {
        if (_.context.len == 0) return BidiException.invalidArgument("context is required");
        return null;
    }
}

/// Validated `webExtension.install` parameters.
pub struct InstallExtensionParams {
    pub kind: ExtensionInstallKind = ExtensionInstallKind.Path;
    pub source: string = "";

    pub fn validate(): BidiException? {
        if (_.source.len == 0) return BidiException.invalidArgument("extension source is required");
        return null;
    }
}

/// Validated `webExtension.uninstall` parameters.
pub struct UninstallExtensionParams {
    pub extensionId: string = "";

    pub fn validate(): BidiException? {
        if (_.extensionId.len == 0) return BidiException.invalidArgument("extension ID is required");
        return null;
    }
}
