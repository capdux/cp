// packages/chromium-bidi/src/emulation_cdp_bridge.cp
// Extended `EmulationProcessor.js` + `webdriver-bidi-ua-client-hints`:
// User-Agent Client Hints metadata, Network Conditions presets, Screen Area overrides, and override diff sync.

const std = @import("std");
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Brand-version pair for `Sec-CH-UA` (`userAgentClientHints.BrandVersion`).
pub struct BrandVersion {
    pub brand: string = "Chromium";
    pub version: string = "161";
}

/// `emulation.UserAgentClientHintsMetadata` (`webdriver-bidi-ua-client-hints`).
pub struct ClientHintsMetadata {
    pub brands: std.ArrayListUnmanaged(BrandVersion) = .empty,
    pub platform: string = "Linux";
    pub platformVersion: string = "6.8.0";
    pub architecture: string = "x86";
    pub model: string = "";
    pub mobile: bool = false;
    pub bitness: string = "64";
    pub wow64: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.brands.deinit(alloc);
    }

    pub fn addBrand(*_, alloc: std.mem.Allocator, brand: string, version: string): void! {
        try _.brands.append(alloc, BrandVersion{ brand: brand, version: version });
    }

    /// Format as CDP `Emulation.UserAgentMetadata` JSON object.
    pub fn formatCdpJson(alloc: std.mem.Allocator): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, "{\"brands\":[");
        let i: usize = 0;
        while (i < _.brands.items.len) {
            if (i > 0) try out.append(alloc, ',');
            try out.appendSlice(alloc, "{\"brand\":");
            try appendJsonQuoted(alloc, &out, _.brands.items[i].brand);
            try out.appendSlice(alloc, ",\"version\":");
            try appendJsonQuoted(alloc, &out, _.brands.items[i].version);
            try out.append(alloc, '}');
            i += 1;
        }
        try out.appendSlice(alloc, "],\"platform\":");
        try appendJsonQuoted(alloc, &out, _.platform);
        try out.appendSlice(alloc, ",\"platformVersion\":");
        try appendJsonQuoted(alloc, &out, _.platformVersion);
        try out.appendSlice(alloc, ",\"architecture\":");
        try appendJsonQuoted(alloc, &out, _.architecture);
        try out.appendSlice(alloc, ",\"model\":");
        try appendJsonQuoted(alloc, &out, _.model);
        try out.appendSlice(alloc, if (_.mobile) ",\"mobile\":true" else ",\"mobile\":false");
        try out.appendSlice(alloc, ",\"bitness\":");
        try appendJsonQuoted(alloc, &out, _.bitness);
        try out.appendSlice(alloc, if (_.wow64) ",\"wow64\":true}" else ",\"wow64\":false}");
        return out.toOwnedSlice(alloc);
    }
}

/// Network throttling / offline emulation profile (`Network.emulateNetworkConditions`).
pub struct NetworkConditionsProfile {
    pub offline: bool = false;
    pub latencyMs: f64 = 0.0;
    pub downloadBytesPerSec: f64 = -1.0;
    pub uploadBytesPerSec: f64 = -1.0;

    pub static fn offlinePreset(): NetworkConditionsProfile {
        return NetworkConditionsProfile{ offline: true, latencyMs: 0.0, downloadBytesPerSec: 0.0, uploadBytesPerSec: 0.0 };
    }

    pub static fn slow3GPreset(): NetworkConditionsProfile {
        return NetworkConditionsProfile{ offline: false, latencyMs: 400.0, downloadBytesPerSec: 50000.0, uploadBytesPerSec: 50000.0 };
    }

    pub static fn fast3GPreset(): NetworkConditionsProfile {
        return NetworkConditionsProfile{ offline: false, latencyMs: 150.0, downloadBytesPerSec: 180000.0, uploadBytesPerSec: 84375.0 };
    }

    pub fn formatCdpJson(alloc: std.mem.Allocator): []u8! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"offline\":{s},\"latency\":{d},\"downloadThroughput\":{d},\"uploadThroughput\":{d}}}",
            .{ if (_.offline) "true" else "false", _.latencyMs, _.downloadBytesPerSec, _.uploadBytesPerSec },
        );
    }
}

/// Screen area dimensions override (`emulation.setScreenSettingsOverride`).
pub struct ScreenAreaOverride {
    pub width: u32 = 1920;
    pub height: u32 = 1080;
}
