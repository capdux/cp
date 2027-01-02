// packages/chromium-bidi/src/emulation_cdp_bridge.cp
// Extended `EmulationProcessor.js` + `webdriver-bidi-ua-client-hints`:
// User-Agent Client Hints metadata, Network Conditions presets, Screen Area overrides, and override diff sync.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { appendJsonQuoted } from "./bidi_event_serializers.cp";

/// Brand-version pair for `Sec-CH-UA` (`userAgentClientHints.BrandVersion`).
pub struct BrandVersion {
    pub brand: string = "Chromium";
    pub version: string = "161";
}

/// `emulation.UserAgentClientHintsMetadata` (`webdriver-bidi-ua-client-hints`).
pub struct ClientHintsMetadata {
    pub brands: ManagedVec<BrandVersion> = ManagedVec<BrandVersion>.init(std.heap.page_allocator),
    pub platform: string = "Linux";
    pub platformVersion: string = "6.8.0";
    pub architecture: string = "x86";
    pub model: string = "";
    pub mobile: bool = false;
    pub bitness: string = "64";
    pub wow64: bool = false;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.brands.deinit();
    }

    pub fn addBrand(*_, alloc: std.mem.Allocator, brand: string, version: string): void! {
        if (_.brands.capacity() == 0) _.brands.alloc = alloc;
        try _.brands.push(BrandVersion{ brand: brand, version: version });
    }

    /// Format as CDP `Emulation.UserAgentMetadata` JSON object.
    pub fn formatCdpJson(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        try out.appendSlice("{\"brands\":[");
        let i: usize = 0;
        while (i < _.brands.items.len) {
            if (i > 0) try out.appendByte(',');
            try out.appendSlice("{\"brand\":");
            try appendJsonQuoted(alloc, &out, _.brands.items[i].brand);
            try out.appendSlice(",\"version\":");
            try appendJsonQuoted(alloc, &out, _.brands.items[i].version);
            try out.appendByte('}');
            i += 1;
        }
        try out.appendSlice("],\"platform\":");
        try appendJsonQuoted(alloc, &out, _.platform);
        try out.appendSlice(",\"platformVersion\":");
        try appendJsonQuoted(alloc, &out, _.platformVersion);
        try out.appendSlice(",\"architecture\":");
        try appendJsonQuoted(alloc, &out, _.architecture);
        try out.appendSlice(",\"model\":");
        try appendJsonQuoted(alloc, &out, _.model);
        try out.appendSlice(if (_.mobile) ",\"mobile\":true" else ",\"mobile\":false");
        try out.appendSlice(",\"bitness\":");
        try appendJsonQuoted(alloc, &out, _.bitness);
        try out.appendSlice(if (_.wow64) ",\"wow64\":true}" else ",\"wow64\":false}");
        return out.toOwnedSlice();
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
