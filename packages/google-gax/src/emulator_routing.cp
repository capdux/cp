// packages/google-gax/src/emulator_routing.cp
// Google Cloud local emulator host discovery, host:port parsing, and insecure-channel routing.

const std = @import("std");
import { trim } from "cap:ascii";

/// Well-known Google Cloud local emulators.
pub enum EmulatorKind {
    PubSub = 0,
    Firestore = 1,
    Spanner = 2,
    Bigtable = 3,
    Datastore = 4,
    Storage = 5,
}

/// Return the standard environment variable name for a given GCP emulator.
pub fn emulatorEnvVarName(kind: EmulatorKind): string {
    return switch (kind) {
        EmulatorKind.PubSub => "PUBSUB_EMULATOR_HOST",
        EmulatorKind.Firestore => "FIRESTORE_EMULATOR_HOST",
        EmulatorKind.Spanner => "SPANNER_EMULATOR_HOST",
        EmulatorKind.Bigtable => "BIGTABLE_EMULATOR_HOST",
        EmulatorKind.Datastore => "DATASTORE_EMULATOR_HOST",
        EmulatorKind.Storage => "STORAGE_EMULATOR_HOST",
    };
}

/// Parsed endpoint target (`host`, `port`, `useTls`).
pub struct ResolvedTarget {
    pub host: string = "localhost";
    pub port: u16 = 443;
    pub useTls: bool = true;
    pub isEmulator: bool = false;

    pub fn formatAuthority(alloc: std.mem.Allocator): []u8! {
        if (std.mem.indexOfScalar(u8, _.host, ':') != null) {
            return std.fmt.allocPrint(alloc, "[{s}]:{d}", .{ _.host, _.port });
        }
        return std.fmt.allocPrint(alloc, "{s}:{d}", .{ _.host, _.port });
    }
}

/// Parse an emulator or API endpoint string (`"localhost:8085"`, `"[::1]:8080"`, `"http://127.0.0.1:9010"`).
pub fn parseEndpointHostPort(raw: string, defaultPort: u16, isEmulator: bool): ResolvedTarget {
    let s = trim(raw);
    let useTls = !isEmulator;
    if (std.mem.startsWith(u8, s, "https://")) {
        s = s["https://".len..];
        useTls = true;
    } else if (std.mem.startsWith(u8, s, "http://")) {
        s = s["http://".len..];
        useTls = false;
    }
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        s = s[0..slash];
    }

    let host = s;
    let port = defaultPort;
    if (s.len > 0 && s[0] == '[') {
        if (rb := std.mem.indexOfScalar(u8, s, ']')) {
            host = s[1..rb];
            if (rb + 2 <= s.len && s[rb + 1] == ':') {
                port = std.fmt.parseInt(u16, s[rb + 2 ..], 10) catch defaultPort;
            }
        }
    } else if (colon := std.mem.lastIndexOfScalar(u8, s, ':')) {
        host = s[0..colon];
        port = std.fmt.parseInt(u16, s[colon + 1 ..], 10) catch defaultPort;
    }
    return ResolvedTarget{
        host: host,
        port: port,
        useTls: useTls,
        isEmulator: isEmulator,
    };
}

/// Resolve emulator target if `emulatorEnvValue` is non-empty, otherwise fall back to production endpoint.
pub fn resolveEmulatorOrProd(emulatorEnvValue: string, prodHost: string, prodPort: u16): ResolvedTarget {
    const emu = trim(emulatorEnvValue);
    if (emu.len > 0) {
        return parseEndpointHostPort(emu, 8080, true);
    }
    return ResolvedTarget{
        host: prodHost,
        port: if (prodPort > 0) prodPort else 443,
        useTls: true,
        isEmulator: false,
    };
}
