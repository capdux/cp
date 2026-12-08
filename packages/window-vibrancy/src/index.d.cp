// Type definitions for CP

import {  } from "./macos.cp";
import {  } from "./windows.cp";
import {  } from "./liquid_glass.cp";
export enum WindowHandleKind {
    Win32,
    AppKit,
    Xlib,
    Wayland,
    Other
}

export class RawWindowHandle {
    kind: WindowHandleKind,
    handle: usize,
    fn win32(hwnd: usize): RawWindowHandle;
    fn appKit(ns_view: usize): RawWindowHandle;
    fn xlib(window_id: usize): RawWindowHandle;
    fn wayland(surface: usize): RawWindowHandle;
    fn isValid(): bool;
}

export fn errorMessage(err_code: VibrancyError): &[]u8;
export enum ActiveEffect {
    None,
    WindowsBlur,
    WindowsAcrylic,
    WindowsMica,
    WindowsTabbed,
    MacOsVibrancy,
    MacOsLiquidGlass
}

export class VibrancyWindow {
    handle: RawWindowHandle,
    active_effect: ActiveEffect,
    tint_color: Color?,
    dark_mode: bool?,
    mac_view: NSVisualEffectViewTagged?,
    mac_glass: NSGlassEffectViewTagged?,
    fn init(handle: RawWindowHandle): VibrancyWindow;
    fn hasActiveEffect(): bool;
    fn applyBlur(_: auto, ver: WindowsVersion, color: Color?): !WindowsBackdropPlan;
    fn clearBlur(_: auto, ver: WindowsVersion): !WindowsBackdropPlan;
    fn applyAcrylic(_: auto, ver: WindowsVersion, color: Color?): !WindowsBackdropPlan;
    fn clearAcrylic(_: auto, ver: WindowsVersion): !WindowsBackdropPlan;
    fn applyMica(_: auto, ver: WindowsVersion, dark: bool?): !WindowsBackdropPlan;
    fn clearMica(_: auto, ver: WindowsVersion): !WindowsBackdropPlan;
    fn applyTabbed(_: auto, ver: WindowsVersion, dark: bool?): !WindowsBackdropPlan;
    fn clearTabbed(_: auto, ver: WindowsVersion): !WindowsBackdropPlan;
    fn applyVibrancy(_: auto, ver: MacOsVersion, material: NSVisualEffectMaterial, state: NSVisualEffectState?, radius: f64?): !NSVisualEffectViewTagged;
    fn clearVibrancy(_: auto): !void;
    fn applyLiquidGlass(_: auto, ver: MacOsVersion, opts: LiquidGlassOptions): !NSGlassEffectViewTagged;
    fn clearLiquidGlass(_: auto): !void;
}

export fn applyBlur(handle: RawWindowHandle, color: Color?): !void;
export fn clearBlur(handle: RawWindowHandle): !void;
export fn applyAcrylic(handle: RawWindowHandle, color: Color?): !void;
export fn clearAcrylic(handle: RawWindowHandle): !void;
export fn applyMica(handle: RawWindowHandle, dark: bool?): !void;
export fn clearMica(handle: RawWindowHandle): !void;
export fn applyTabbed(handle: RawWindowHandle, dark: bool?): !void;
export fn clearTabbed(handle: RawWindowHandle): !void;
export fn applyVibrancy(handle: RawWindowHandle, material: NSVisualEffectMaterial, state: NSVisualEffectState?, radius: f64?): !void;
export fn clearVibrancy(handle: RawWindowHandle): !void;
export fn applyLiquidGlass(handle: RawWindowHandle, opts: LiquidGlassOptions): !void;
export fn clearLiquidGlass(handle: RawWindowHandle): !void;
