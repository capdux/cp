const std = @import("std");
import * as wv from "../../packages/window-vibrancy/src/index.cp";

pub fn main(): !void {
    // 1. Color packing & normalization
    const col = wv.Color.init(18, 18, 18, 125);
    const abgr = col.toAbgrU32();
    if ((abgr >> 24) != 125 or (abgr & 0xFF) != 18) return error.BadAbgr;

    // 2. Windows 11 22621 Mica / Tabbed / Acrylic / Blur planning
    const win11 = wv.WindowsVersion.init(10, 0, 22621);
    let win_ctrl = wv.VibrancyWindow.init(wv.RawWindowHandle.win32(0x1234));
    const mica_plan = try win_ctrl.applyMica(win11, true);
    if (mica_plan.dwm_attr != wv.DWMWA_SYSTEMBACKDROP_TYPE or mica_plan.dwm_value != 2) return error.BadMica;
    if (!win_ctrl.hasActiveEffect()) return error.ExpectedActive;

    const clr_mica = try win_ctrl.clearMica(win11);
    if (!clr_mica.isCleared() or win_ctrl.hasActiveEffect()) return error.BadClearMica;

    const acr_plan = try win_ctrl.applyAcrylic(win11, col);
    if (acr_plan.accent.accent_state != wv.AccentState.EnableAcrylicBlurBehind.rawValue()) return error.BadAcrylic;

    const tab_plan = try win_ctrl.applyTabbed(win11, false);
    if (tab_plan.dwm_value != wv.DwmSystemBackdropType.TabbedWindow.rawValue()) return error.BadTabbed;

    // 3. macOS Vibrancy & Liquid Glass validation
    const mac15 = wv.MacOsVersion.init(15, 0, 0);
    const mac26 = wv.MacOsVersion.init(26, 0, 0);
    let mac_ctrl = wv.VibrancyWindow.init(wv.RawWindowHandle.appKit(0xABCD));
    const view = try mac_ctrl.applyVibrancy(mac15, wv.NSVisualEffectMaterial.HudWindow, wv.NSVisualEffectState.Active, 12.0);
    if (!view.attached or view.material != wv.NSVisualEffectMaterial.HudWindow) return error.BadMacView;
    try mac_ctrl.clearVibrancy();
    if (mac_ctrl.hasActiveEffect()) return error.BadClearMac;

    const glass_opts = wv.LiquidGlassOptions.default().withCornerRadius(16.0).withTintColor(col);
    const glass = try mac_ctrl.applyLiquidGlass(mac26, glass_opts);
    if (!glass.attached or !glass.options.style.isOfficiallySupported()) return error.BadGlass;

    // 4. Linux Xlib handle rejected for Windows blur
    let x_ctrl = wv.VibrancyWindow.init(wv.RawWindowHandle.xlib(42));
    let rejected = false;
    * = x_ctrl.applyBlur(win11, null) catch blk: {
        rejected = true;
        break :blk wv.WindowsBackdropPlan{
            .hwnd = 0,
            .op = wv.WindowsBackdropOp.SetCompositionAccent,
            .accent = wv.AccentPolicy.disabled(),
            .dwm_attr = 0,
            .dwm_value = 0,
            .dark_mode = null,
        };
    };
    if (!rejected) return error.ExpectedReject;
}
