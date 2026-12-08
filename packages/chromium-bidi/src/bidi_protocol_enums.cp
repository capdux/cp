// packages/chromium-bidi/src/bidi_protocol_enums.cp
// Complete W3C WebDriver BiDi protocol enum tables & parsers (`protocol/generated/*.js`).

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";

/// `network.BytesValue` encoding type (`string` | `base64`).
pub enum BytesValueType {
    String = 0,
    Base64 = 1,
}

pub fn bytesValueTypeStr(t: BytesValueType): string {
    return switch (t) {
        BytesValueType.String => "string",
        BytesValueType.Base64 => "base64",
    };
}

pub fn parseBytesValueType(raw: string): BytesValueType? {
    if (eqIgnoreCase(raw, "string")) return BytesValueType.String;
    if (eqIgnoreCase(raw, "base64")) return BytesValueType.Base64;
    return null;
}

/// `browsingContext.UserPromptType` parser.
pub fn parseUserPromptTypeStr(raw: string): u8? {
    if (eqIgnoreCase(raw, "alert")) return 0;
    if (eqIgnoreCase(raw, "beforeunload")) return 1;
    if (eqIgnoreCase(raw, "confirm")) return 2;
    if (eqIgnoreCase(raw, "prompt")) return 3;
    return null;
}

/// `emulation.ScreenOrientationNatural` (`portrait` | `landscape`).
pub enum OrientationNatural {
    Portrait = 0,
    Landscape = 1,
}

pub fn orientationNaturalStr(n: OrientationNatural): string {
    return switch (n) {
        OrientationNatural.Portrait => "portrait",
        OrientationNatural.Landscape => "landscape",
    };
}

/// `network.CollectorType` (`blob`).
pub enum CollectorType {
    Blob = 0,
}

/// `permissions.PermissionDescriptor` well-known W3C permission names.
pub const STANDARD_PERMISSION_NAMES: [14]string = [
    "geolocation",
    "notifications",
    "push",
    "midi",
    "camera",
    "microphone",
    "background-fetch",
    "background-sync",
    "persistent-storage",
    "ambient-light-sensor",
    "accelerometer",
    "gyroscope",
    "magnetometer",
    "clipboard-read",
];

pub fn isStandardPermissionName(name: string): bool {
    let i: usize = 0;
    while (i < STANDARD_PERMISSION_NAMES.len) {
        if (eqIgnoreCase(STANDARD_PERMISSION_NAMES[i], name)) return true;
        i += 1;
    }
    return false;
}

/// `bluetooth.CharacteristicEventType` (`read` | `write` | `subscribe-to-notifications` | `unsubscribe-from-notifications`).
pub enum GattCharEventType {
    Read = 0,
    Write = 1,
    Subscribe = 2,
    Unsubscribe = 3,
}

pub fn gattCharEventTypeStr(t: GattCharEventType): string {
    return switch (t) {
        GattCharEventType.Read => "read",
        GattCharEventType.Write => "write",
        GattCharEventType.Subscribe => "subscribe-to-notifications",
        GattCharEventType.Unsubscribe => "unsubscribe-from-notifications",
    };
}

/// `bluetooth.DescriptorEventType` (`read` | `write`).
pub enum GattDescEventType {
    Read = 0,
    Write = 1,
}

pub fn gattDescEventTypeStr(t: GattDescEventType): string {
    return switch (t) {
        GattDescEventType.Read => "read",
        GattDescEventType.Write => "write",
    };
}

/// `input.PointerType` parser (`mouse` | `pen` | `touch`).
pub fn isValidPointerType(raw: string): bool {
    return eqIgnoreCase(raw, "mouse") || eqIgnoreCase(raw, "pen") || eqIgnoreCase(raw, "touch");
}

/// `script.ResultOwnership` parser (`root` | `none`).
pub fn isValidResultOwnership(raw: string): bool {
    return eqIgnoreCase(raw, "root") || eqIgnoreCase(raw, "none");
}

/// `browsingContext.CreateType` parser (`tab` | `window`).
pub fn isValidCreateType(raw: string): bool {
    return eqIgnoreCase(raw, "tab") || eqIgnoreCase(raw, "window");
}

/// `network.CacheBehavior` parser (`default` | `bypass`).
pub fn isValidCacheBehavior(raw: string): bool {
    return eqIgnoreCase(raw, "default") || eqIgnoreCase(raw, "bypass");
}

/// `emulation.ForcedColorsModeTheme` parser (`light` | `dark` | `none`).
pub fn isValidForcedColorsTheme(raw: string): bool {
    return eqIgnoreCase(raw, "light") || eqIgnoreCase(raw, "dark") || eqIgnoreCase(raw, "none");
}

/// `storage.SameSite` parser (`strict` | `lax` | `none` | `default`).
pub fn isValidSameSite(raw: string): bool {
    return eqIgnoreCase(raw, "strict") || eqIgnoreCase(raw, "lax") || eqIgnoreCase(raw, "none") || eqIgnoreCase(raw, "default");
}
