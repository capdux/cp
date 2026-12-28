// Origin: Ported from _ref/blood/pkg/ui/window/caps.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Single registry of `Capabilities` / `WindowCaps` bit assignments shared across `@cap/ui` and
// native hosts (`@cap/ui-host`). Bits `0..=14` and `18` (`CapState.Active`) correspond 1:1 to
// `CAP_*` in `host/fakeShell.cp` and `UI_CAP_*` in the C ABI; bits `15..=17` (`CapState.Reserved`)
// settle those three slots up front so parallel features cannot collide on the same bit.

import std from "std";
import { OwnedBytes, RaiiColError } from "cap:col";
import {
    Capabilities, SurfaceMode,
    CAP_TRIS, CAP_ICONS, CAP_GLASS, CAP_HAPTICS, CAP_HOTKEYS, CAP_EXTERNAL_TEX,
    CAP_SHADER_RELOAD, CAP_UI_SCALE, CAP_PANEL_ORIGIN, CAP_LAYER_OVERLAY,
    CAP_SCREEN_SHARE_PRIV, CAP_DOCK_ICON, CAP_HIDE_TO_APP, CAP_A11Y, CAP_IME,
    CAP_QUAD_FROST, CAP_MAC_ALL,
} from "../host/fakeShell.cp";

export {
    Capabilities,
    CAP_TRIS, CAP_ICONS, CAP_GLASS, CAP_HAPTICS, CAP_HOTKEYS, CAP_EXTERNAL_TEX,
    CAP_SHADER_RELOAD, CAP_UI_SCALE, CAP_PANEL_ORIGIN, CAP_LAYER_OVERLAY,
    CAP_SCREEN_SHARE_PRIV, CAP_DOCK_ICON, CAP_HIDE_TO_APP, CAP_A11Y, CAP_IME,
    CAP_QUAD_FROST, CAP_MAC_ALL,
};

// ============================================================================
// Capability Lifecycle & Bit Constants
// ============================================================================

/// Lifecycle state of a registered host capability bit.
pub enum CapState: u8 {
    /// Wired in the host ABI and `ui_host_abi.h`; native hosts may advertise it.
    Active = 0,
    /// Assigned a permanent bit index to prevent collisions; not yet advertised by hosts.
    Reserved = 1,

    fn slug(): string {
        switch (_) {
            .Active => return "active",
            .Reserved => return "reserved",
        }
    }

    fn eql(other: CapState): bool { return _ == other; }
}

/// Reserved bit 15: external-pump event loop (`poll_events` / `wake` / `yield_after`).
pub const CAP_EXTERNAL_PUMP: u64 = 32768;
/// Reserved bit 16: host reduced-motion preference reporting and live change notification.
pub const CAP_REDUCE_MOTION: u64 = 65536;
/// Reserved bit 17: host OS file-drop event delivery.
pub const CAP_FILE_DROP: u64 = 131072;

/// Bitmask of all currently active host capabilities (`bits 0..=14` and `18`).
pub const CAP_ACTIVE_MASK: u64 = 0x47FFF;
/// Bitmask of reserved capability slots not yet wired into host ABI (`bits 15..=17`).
pub const CAP_RESERVED_MASK: u64 = 0x38000;
/// Bitmask of every registered capability bit (`CAP_ACTIVE_MASK | CAP_RESERVED_MASK`).
pub const CAP_ALL_REGISTERED: u64 = 0x7FFFF;
/// Total number of entries in `ALL_HOST_CAPS`.
pub const CAP_COUNT: usize = 19;
/// Number of `CapState.Active` capability bits (`0..=14` and `18`).
pub const CAP_ACTIVE_COUNT: usize = 16;
/// Lowest unassigned bit index in `Capabilities.bits` (`0..=63`). Claim new bits here.
pub const CAP_NEXT_FREE_BIT: u8 = 19;

// ============================================================================
// Exhaustive `HostCap` Registry
// ============================================================================

/// Exhaustive enumeration of every assigned `Capabilities` bit.
/// Add new capabilities at `CAP_NEXT_FREE_BIT`; never reuse a retired bit index.
pub enum HostCap: u8 {
    Tris = 0,
    Icons = 1,
    Glass = 2,
    Haptics = 3,
    Hotkeys = 4,
    ExternalTex = 5,
    ShaderReload = 6,
    UiScale = 7,
    PanelOrigin = 8,
    LayerOverlay = 9,
    ScreenSharePriv = 10,
    DockIcon = 11,
    HideToApp = 12,
    A11y = 13,
    Ime = 14,
    ExternalPump = 15,
    ReduceMotion = 16,
    FileDrop = 17,
    QuadFrost = 18,

    /// Permanent bit index (`0..=63`) of this capability inside `Capabilities.bits`.
    fn bit(): u8 {
        switch (_) {
            .Tris => return 0,
            .Icons => return 1,
            .Glass => return 2,
            .Haptics => return 3,
            .Hotkeys => return 4,
            .ExternalTex => return 5,
            .ShaderReload => return 6,
            .UiScale => return 7,
            .PanelOrigin => return 8,
            .LayerOverlay => return 9,
            .ScreenSharePriv => return 10,
            .DockIcon => return 11,
            .HideToApp => return 12,
            .A11y => return 13,
            .Ime => return 14,
            .ExternalPump => return 15,
            .ReduceMotion => return 16,
            .FileDrop => return 17,
            .QuadFrost => return 18,
        }
    }

    /// Single-bit `u64` mask (`1 << bit`) for this capability.
    fn mask(): u64 {
        const shift: u6 = _.bit() as u6;
        return (1 as u64) << shift;
    }

    /// Canonical lowercase slug for diagnostics, telemetry, and lookup.
    fn name(): string {
        switch (_) {
            .Tris => return "tris",
            .Icons => return "icons",
            .Glass => return "glass",
            .Haptics => return "haptics",
            .Hotkeys => return "hotkeys",
            .ExternalTex => return "external_tex",
            .ShaderReload => return "shader_reload",
            .UiScale => return "ui_scale",
            .PanelOrigin => return "panel_origin",
            .LayerOverlay => return "layer_overlay",
            .ScreenSharePriv => return "screen_share_priv",
            .DockIcon => return "dock_icon",
            .HideToApp => return "hide_to_app",
            .A11y => return "a11y",
            .Ime => return "ime",
            .ExternalPump => return "external_pump",
            .ReduceMotion => return "reduce_motion",
            .FileDrop => return "file_drop",
            .QuadFrost => return "quad_frost",
        }
    }

    /// Matching C ABI macro identifier (`UI_CAP_*`) for this capability.
    fn cMacro(): string {
        switch (_) {
            .Tris => return "UI_CAP_TRIS",
            .Icons => return "UI_CAP_ICONS",
            .Glass => return "UI_CAP_GLASS",
            .Haptics => return "UI_CAP_HAPTICS",
            .Hotkeys => return "UI_CAP_HOTKEYS",
            .ExternalTex => return "UI_CAP_EXTERNAL_TEX",
            .ShaderReload => return "UI_CAP_SHADER_RELOAD",
            .UiScale => return "UI_CAP_UI_SCALE",
            .PanelOrigin => return "UI_CAP_PANEL_ORIGIN",
            .LayerOverlay => return "UI_CAP_LAYER_OVERLAY",
            .ScreenSharePriv => return "UI_CAP_SCREEN_SHARE_PRIV",
            .DockIcon => return "UI_CAP_DOCK_ICON",
            .HideToApp => return "UI_CAP_HIDE_TO_APP",
            .A11y => return "UI_CAP_A11Y",
            .Ime => return "UI_CAP_IME",
            .ExternalPump => return "UI_CAP_EXTERNAL_PUMP",
            .ReduceMotion => return "UI_CAP_REDUCE_MOTION",
            .FileDrop => return "UI_CAP_FILE_DROP",
            .QuadFrost => return "UI_CAP_QUAD_FROST",
        }
    }

    /// Whether this capability is wired into the host ABI (`Active`) or reserved (`Reserved`).
    fn state(): CapState {
        return if (_.isActive()) CapState.Active else CapState.Reserved;
    }

    /// Convenience check returning `true` iff `state() == CapState.Active`.
    fn isActive(): bool {
        return (_.mask() & CAP_ACTIVE_MASK) != 0;
    }

    /// Looks up a registered `HostCap` by bit index (`0..CAP_COUNT`), or `null` if unassigned.
    static fn fromBit(bit_idx: u8): HostCap? {
        const i: usize = bit_idx as usize;
        return if (i < CAP_COUNT) ALL_HOST_CAPS[i] else null;
    }

    /// Looks up a registered `HostCap` by exact single-bit mask; returns `null` for `0`,
    /// multi-bit masks, or unassigned bits.
    static fn fromMask(m: u64): HostCap? {
        if (m == 0 || (m & (m - 1)) != 0) return null;
        const bit_idx: usize = @ctz(m) as usize;
        return if (bit_idx < CAP_COUNT) ALL_HOST_CAPS[bit_idx] else null;
    }

    /// Looks up a registered `HostCap` by canonical slug (`HostCap.name`), or `null` if unknown.
    static fn fromName(slug: []const u8): HostCap? {
        let i: usize = 0;
        while (i < CAP_COUNT) : (i += 1) {
            const cap = ALL_HOST_CAPS[i];
            if (std.mem.eql(u8, cap.name(), slug)) return cap;
        }
        return null;
    }

    /// Looks up a registered `HostCap` by C ABI macro identifier (`UI_CAP_*`), or `null`.
    static fn fromCMacro(macro_name: []const u8): HostCap? {
        let i: usize = 0;
        while (i < CAP_COUNT) : (i += 1) {
            const cap = ALL_HOST_CAPS[i];
            if (std.mem.eql(u8, cap.cMacro(), macro_name)) return cap;
        }
        return null;
    }
}

/// Ordered table of all registered `HostCap` entries, matching their bit indices `0..CAP_COUNT`.
pub const ALL_HOST_CAPS: [19]HostCap = [
    HostCap.Tris,
    HostCap.Icons,
    HostCap.Glass,
    HostCap.Haptics,
    HostCap.Hotkeys,
    HostCap.ExternalTex,
    HostCap.ShaderReload,
    HostCap.UiScale,
    HostCap.PanelOrigin,
    HostCap.LayerOverlay,
    HostCap.ScreenSharePriv,
    HostCap.DockIcon,
    HostCap.HideToApp,
    HostCap.A11y,
    HostCap.Ime,
    HostCap.ExternalPump,
    HostCap.ReduceMotion,
    HostCap.FileDrop,
    HostCap.QuadFrost,
];

/// Returns `1 << bit` when `bit < 64`, or `null` when out of range for `u64`.
pub fn capBitMask(bit_idx: u8): u64? {
    if (bit_idx >= 64) return null;
    const shift: u6 = bit_idx as u6;
    return (1 as u64) << shift;
}

/// Checks that every mask in `masks` is a non-zero single bit and pairwise disjoint.
/// Returns the first offending slice index (zero, multi-bit, or overlapping an earlier mask),
/// or `null` when the slice is collision-free.
pub fn capFindCollision(masks: []const u64): usize? {
    let seen: u64 = 0;
    let i: usize = 0;
    while (i < masks.len) : (i += 1) {
        const m = masks[i];
        if (m == 0 || (m & (m - 1)) != 0 || (seen & m) != 0) return i;
        seen |= m;
    }
    return null;
}

/// Returns `true` iff every mask in `masks` is a non-zero, pairwise-disjoint single bit.
pub fn capMasksDisjoint(masks: []const u64): bool {
    return capFindCollision(masks) == null;
}

/// Returns the ordered table of all registered single-bit capability masks.
pub fn allHostCapMasks(): [19]u64 {
    let out: [19]u64 = [0; 19];
    let i: usize = 0;
    while (i < CAP_COUNT) : (i += 1) {
        out[i] = ALL_HOST_CAPS[i].mask();
    }
    return out;
}

// ============================================================================
// `WindowCaps`: Rich Capability Set Operations & Host Profile Queries
// ============================================================================

/// Validation report for a raw capability bitmask advertised by a native host.
pub struct CapAudit {
    active_count: u64 = 0,
    reserved_bits: u64 = 0,
    unknown_bits: u64 = 0,

    fn isClean(): bool { return _.reserved_bits == 0 && _.unknown_bits == 0; }
    fn eql(other: CapAudit): bool {
        return _.active_count == other.active_count
            && _.reserved_bits == other.reserved_bits
            && _.unknown_bits == other.unknown_bits;
    }
}

/// Zero-overhead capability bitset extending `host.Capabilities` with Blood's complete
/// `caps.blood` algebra (`hasCap`, `withCap`, `withoutCap`, `union`, `intersect`, `unknownBits`,
/// `reservedBits`, `activeOnly`, `count`) plus surface-mode and feature diagnostics.
pub struct WindowCaps {
    bits: u64 = 0,

    static fn none(): WindowCaps { return WindowCaps{ bits: 0 }; }
    static fn fromBits(raw_bits: u64): WindowCaps { return WindowCaps{ bits: raw_bits }; }
    static fn fromHostCaps(c: Capabilities): WindowCaps { return WindowCaps{ bits: c.bits }; }
    static fn activeAll(): WindowCaps { return WindowCaps{ bits: CAP_ACTIVE_MASK }; }
    static fn allRegistered(): WindowCaps { return WindowCaps{ bits: CAP_ALL_REGISTERED }; }

    /// Standard Linux Wayland/X11 capability baseline (without macOS-only Dock/Haptics).
    static fn linuxBaseline(): WindowCaps {
        return WindowCaps{
            bits: CAP_TRIS | CAP_ICONS | CAP_EXTERNAL_TEX | CAP_UI_SCALE | CAP_PANEL_ORIGIN
                | CAP_LAYER_OVERLAY | CAP_A11Y | CAP_IME | CAP_QUAD_FROST,
        };
    }

    /// Standard Windows D3D12/DirectComposition capability baseline.
    static fn windowsBaseline(): WindowCaps {
        return WindowCaps{
            bits: CAP_TRIS | CAP_ICONS | CAP_GLASS | CAP_HOTKEYS | CAP_EXTERNAL_TEX
                | CAP_UI_SCALE | CAP_PANEL_ORIGIN | CAP_LAYER_OVERLAY | CAP_SCREEN_SHARE_PRIV
                | CAP_A11Y | CAP_IME | CAP_QUAD_FROST,
        };
    }

    /// Converts back to the 8-byte C ABI `Capabilities` descriptor.
    fn toHostCaps(): Capabilities { return Capabilities.fromBits(_.bits); }

    /// Returns `true` iff `bit` is non-zero and every bit in `bit` is set.
    fn has(bit: u64): bool { return bit != 0 && (_.bits & bit) == bit; }

    /// Returns `true` iff this capability set advertises `cap`.
    fn hasCap(cap: HostCap): bool { return _.has(cap.mask()); }

    /// Returns a copy with `cap`'s bit set.
    fn withCap(cap: HostCap): WindowCaps { return WindowCaps{ bits: _.bits | cap.mask() }; }

    /// Returns a copy with `cap`'s bit cleared.
    fn withoutCap(cap: HostCap): WindowCaps { return WindowCaps{ bits: _.bits & (~cap.mask()) }; }

    /// Bitwise union of two capability sets.
    fn unionCaps(other: WindowCaps): WindowCaps { return WindowCaps{ bits: _.bits | other.bits }; }

    /// Bitwise intersection of two capability sets.
    fn intersectCaps(other: WindowCaps): WindowCaps { return WindowCaps{ bits: _.bits & other.bits }; }

    /// Bitwise difference (`self \ other`).
    fn diffCaps(other: WindowCaps): WindowCaps { return WindowCaps{ bits: _.bits & (~other.bits) }; }

    /// Bits set in this capability set that fall outside `CAP_ALL_REGISTERED`.
    fn unknownBits(): u64 { return _.bits & (~CAP_ALL_REGISTERED); }

    /// Bits set in this capability set that are currently `CapState.Reserved`.
    fn reservedBits(): u64 { return _.bits & CAP_RESERVED_MASK; }

    /// Drops reserved and unknown bits, retaining only `CAP_ACTIVE_MASK`.
    fn activeOnly(): WindowCaps { return WindowCaps{ bits: _.bits & CAP_ACTIVE_MASK }; }

    /// Number of capability bits set (`popcount`).
    fn count(): u64 { return @popCount(_.bits) as u64; }

    fn isEmpty(): bool { return _.bits == 0; }
    fn eql(other: WindowCaps): bool { return _.bits == other.bits; }

    /// Audits the advertised bitmask against the active/reserved registry contract.
    fn audit(): CapAudit {
        const active = _.activeOnly();
        return CapAudit{
            active_count: active.count(),
            reserved_bits: _.reservedBits(),
            unknown_bits: _.unknownBits(),
        };
    }

    /// True if this host supports all capabilities required to position/interact with `mode`.
    fn supportsSurfaceMode(mode: SurfaceMode): bool {
        switch (mode) {
            .Standard => return true,
            .Headless => return true,
            .FloatingPanel => return _.hasCap(HostCap.PanelOrigin),
            .OverlayHud => return _.hasCap(HostCap.LayerOverlay),
        }
    }

    /// Appends comma-separated canonical names of all registered bits set in this capability set.
    fn appendNames(out: *OwnedBytes): void ! RaiiColError {
        let first = true;
        let i: usize = 0;
        while (i < CAP_COUNT) : (i += 1) {
            const cap = ALL_HOST_CAPS[i];
            if (!_.hasCap(cap)) continue;
            if (!first) out.appendSlice(",")?;
            out.appendSlice(cap.name())?;
            first = false;
        }
    }
}

/// Extension helpers operating directly on `host.Capabilities` for 1:1 parity with `caps.blood`.
pub fn capsHasCap(c: Capabilities, cap: HostCap): bool { return c.has(cap.mask()); }
pub fn capsWithCap(c: Capabilities, cap: HostCap): Capabilities { return Capabilities.fromBits(c.bits | cap.mask()); }
pub fn capsWithoutCap(c: Capabilities, cap: HostCap): Capabilities { return Capabilities.fromBits(c.bits & (~cap.mask())); }
pub fn capsUnion(a: Capabilities, b: Capabilities): Capabilities { return Capabilities.fromBits(a.bits | b.bits); }
pub fn capsIntersect(a: Capabilities, b: Capabilities): Capabilities { return Capabilities.fromBits(a.bits & b.bits); }
pub fn capsUnknownBits(c: Capabilities): u64 { return c.bits & (~CAP_ALL_REGISTERED); }
pub fn capsReservedBits(c: Capabilities): u64 { return c.bits & CAP_RESERVED_MASK; }
pub fn capsActiveOnly(c: Capabilities): Capabilities { return Capabilities.fromBits(c.bits & CAP_ACTIVE_MASK); }
pub fn capsCount(c: Capabilities): u64 { return @popCount(c.bits) as u64; }
