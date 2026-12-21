// Protocol V2 command registry, feature selection, argument validation, and interaction utilities.
// Ported from `crates.io/gix-protocol@0.69.0` (`src/command.rs`, `src/util.rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Protocol,
    WriteMode,
    MessageKind,
    Capabilities,
    CommandCapability,
    GitConnection,
} from "gix-transport";
import { ProtocolError, ProtocolUnitResult } from "./error.cp";

/// Allowed V2 `ls-refs` argument prefixes.
pub const LS_REFS_ARGUMENT_PREFIXES: [4][]const u8 = [
    "symrefs",
    "peel",
    "ref-prefix ",
    "unborn",
];

/// Allowed V2 `fetch` argument prefixes.
pub const FETCH_ARGUMENT_PREFIXES: [17][]const u8 = [
    "want ",
    "have ",
    "done",
    "thin-pack",
    "no-progress",
    "include-tag",
    "ofs-delta",
    "shallow ",
    "deepen ",
    "deepen-relative",
    "deepen-since ",
    "deepen-not ",
    "filter ",
    "want-ref ",
    "sideband-all",
    "packfile-uris ",
    "wait-for-done",
];

/// Known V0/V1 `fetch` features.
pub const FETCH_V1_FEATURES: [16][]const u8 = [
    "multi_ack",
    "thin-pack",
    "side-band",
    "side-band-64k",
    "ofs-delta",
    "shallow",
    "deepen-since",
    "deepen-not",
    "deepen-relative",
    "no-progress",
    "include-tag",
    "multi_ack_detailed",
    "allow-tip-sha1-in-want",
    "allow-reachable-sha1-in-want",
    "no-done",
    "filter",
];

/// Known V2 `fetch` features.
pub const FETCH_V2_FEATURES: [6][]const u8 = [
    "shallow",
    "filter",
    "ref-in-want",
    "sideband-all",
    "packfile-uris",
    "wait-for-done",
];

/// A feature name and its optional owned value (`gix_protocol::command::Feature`).
pub struct Feature {
    pub name: []const u8 = "";
    pub value: ([]u8)? = null;
    pub owned_value: bool = false;

    /// Construct a feature toggle with no value.
    pub static fn flag(name: []const u8): Feature {
        return Feature { name: name, value: null, owned_value: false };
    }

    /// Construct a `name=value` feature cloning `value` with `alloc`.
    pub static fn withValue(alloc: std.mem.Allocator, name: []const u8, value: []const u8): Feature? {
        const copy = unsafe { alloc.dupe(u8, value) } catch return null;
        return Feature { name: name, value: copy, owned_value: true };
    }

    /// Construct a `name=value` feature borrowing `value`.
    pub static fn withBorrowedValue(name: []const u8, value: []const u8): Feature {
        return Feature {
            name: name,
            value: unsafe { @constCast(value) },
            owned_value: false,
        };
    }

    /// Convert to a `gix-transport` `CommandCapability`.
    pub fn toCommandCapability(): CommandCapability {
        if (v := _.value) {
            return CommandCapability.withValue(_.name, v);
        }
        return CommandCapability.flag(_.name);
    }

    /// Clone this feature using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): Feature? {
        if (v := _.value) {
            return Feature.withValue(alloc, _.name, v);
        }
        return Feature.flag(_.name);
    }

    /// Free owned value memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned_value) {
            if (v := _.value) {
                unsafe { alloc.free(v); }
            }
        }
        _.value = null;
        _.owned_value = false;
    }
}

/// Owned list of `Feature` entries.
pub struct FeatureList {
    pub items: std.ArrayListUnmanaged(Feature) = std.ArrayListUnmanaged(Feature).empty;

    /// Construct an empty `FeatureList`.
    pub static fn init(): FeatureList {
        return FeatureList {};
    }

    /// Append a `Feature`.
    pub fn push(*_, alloc: std.mem.Allocator, feat: Feature): bool {
        _.items.append(alloc, feat) catch return false;
        return true;
    }

    /// Return `true` if a feature with `name` is present.
    pub fn contains(name: []const u8): bool {
        for (f of _.items.items) {
            if (std.mem.eql(u8, f.name, name)) return true;
        }
        return false;
    }

    /// Return the value of the feature matching `name`, or `null`.
    pub fn valueOf(name: []const u8): ([]const u8)? {
        for (f of _.items.items) {
            if (std.mem.eql(u8, f.name, name)) {
                if (v := f.value) return v;
                return null;
            }
        }
        return null;
    }

    /// Return the number of features.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Free all features and backing memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (item of _.items.items) {
            let mut_item = item;
            mut_item.deinit(alloc);
        }
        _.items.deinit(alloc);
    }
}

/// Owned list of byte-string command arguments.
pub struct ArgList {
    pub items: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;

    /// Construct an empty `ArgList`.
    pub static fn init(): ArgList {
        return ArgList {};
    }

    /// Append a cloned byte slice argument.
    pub fn push(*_, alloc: std.mem.Allocator, arg: []const u8): bool {
        const copy = unsafe { alloc.dupe(u8, arg) } catch return false;
        _.items.append(alloc, copy) catch {
            unsafe { alloc.free(copy); }
            return false;
        };
        return true;
    }

    /// Return `true` if any argument equals `target`.
    pub fn contains(target: []const u8): bool {
        for (a of _.items.items) {
            if (std.mem.eql(u8, a, target)) return true;
        }
        return false;
    }

    /// Return the number of arguments.
    pub fn len(): usize {
        return _.items.items.len;
    }

    /// Return the `i`-th argument slice, or `null`.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.items.len) return null;
        return _.items.items[idx];
    }

    /// Free all owned argument slices.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (a of _.items.items) unsafe { alloc.free(a); }
        _.items.deinit(alloc);
    }
}

/// A selector for V2 commands to invoke on the server for pre-invocation validation.
pub enum Command {
    /// List references (`ls-refs`).
    LsRefs,
    /// Fetch a pack (`fetch`).
    Fetch,

    /// Produce the wire name of the command (`"ls-refs"` or `"fetch"`).
    pub fn asStr(): []const u8 {
        return switch (_) {
            .LsRefs => "ls-refs",
            .Fetch => "fetch",
        };
    }

    /// Parse a `Command` from its wire name.
    pub static fn fromStr(raw: []const u8): Command? {
        if (std.mem.eql(u8, raw, "ls-refs")) return Command.LsRefs;
        if (std.mem.eql(u8, raw, "fetch")) return Command.Fetch;
        return null;
    }

    /// Return all known V2 argument prefixes for this command.
    pub fn allArgumentPrefixes(): []const []const u8 {
        return switch (_) {
            .LsRefs => &LS_REFS_ARGUMENT_PREFIXES,
            .Fetch => &FETCH_ARGUMENT_PREFIXES,
        };
    }

    /// Return all known features for this command under protocol `version`.
    pub fn allFeatures(version: Protocol): []const []const u8 {
        return switch (_) {
            .LsRefs => &.{},
            .Fetch => switch (version) {
                .V0, .V1 => &FETCH_V1_FEATURES,
                .V2 => &FETCH_V2_FEATURES,
            },
        };
    }

    /// Produce initial V2 arguments based on `features` (`Command::initial_v2_arguments`).
    pub fn initialV2Arguments(alloc: std.mem.Allocator, features: []const Feature): ArgList {
        let out = ArgList.init();
        switch (_) {
            .Fetch => {
                * = out.push(alloc, "thin-pack");
                * = out.push(alloc, "ofs-delta");
                for (f of features) {
                    if (std.mem.eql(u8, f.name, "sideband-all")) {
                        * = out.push(alloc, "sideband-all");
                        break;
                    }
                }
            },
            .LsRefs => {
                * = out.push(alloc, "symrefs");
                * = out.push(alloc, "peel");
            },
        }
        return out;
    }

    /// Select default modern features supported by `server_capabilities` for `version`.
    /// Echoes `object-format=<fmt>` in Protocol V2 when advertised by the server.
    /// Mirrors `Command::default_features`.
    pub fn defaultFeatures(
        alloc: std.mem.Allocator,
        version: Protocol,
        server_capabilities: Capabilities,
    ): FeatureList {
        let out = FeatureList.init();

        switch (_) {
            .Fetch => {
                switch (version) {
                    .V0, .V1 => {
                        const has_multi_ack_detailed = server_capabilities.contains("multi_ack_detailed");
                        const has_sideband_64k = server_capabilities.contains("side-band-64k");
                        for (feat of _.allFeatures(version)) {
                            if (std.mem.eql(u8, feat, "side-band") && has_sideband_64k) continue;
                            if (std.mem.eql(u8, feat, "multi_ack") && has_multi_ack_detailed) continue;
                            if (std.mem.eql(u8, feat, "no-progress")) continue;
                            if (server_capabilities.contains(feat)) {
                                * = out.push(alloc, Feature.flag(feat));
                            }
                        }
                    },
                    .V2 => {
                        if (fetch_cap := server_capabilities.capability("fetch")) {
                            for (feat of _.allFeatures(version)) {
                                if (fetch_cap.supports(feat) ?? false) {
                                    * = out.push(alloc, Feature.flag(feat));
                                }
                            }
                        }
                    },
                }
            },
            .LsRefs => {},
        }

        // Echo server's object-format in V2 so stateless transports (HTTP) don't fall back to SHA1.
        if (version == .V2) {
            if (of_cap := server_capabilities.capability("object-format")) {
                if (val := of_cap.value()) {
                    if (feat := Feature.withValue(alloc, "object-format", val)) {
                        * = out.push(alloc, feat);
                    }
                }
            }
        }

        return out;
    }

    /// Validate that every argument matches a known prefix and every feature is advertised by `server`.
    /// Unknown arguments yield `Validation`; unadvertised capabilities yield `Unsupported`.
    /// Mirrors `Command::validate_argument_prefixes`.
    pub fn validateArgumentPrefixes(
        version: Protocol,
        server: Capabilities,
        arguments: []const []const u8,
        features: []const Feature,
    ): ProtocolUnitResult {
        const allowed_args = _.allArgumentPrefixes();
        for (arg of arguments) {
            let matched = false;
            for (prefix of allowed_args) {
                if (std.mem.startsWith(u8, arg, prefix)) {
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                return ProtocolUnitResult.fail(ProtocolError.validation(
                    "Command argument is not known or allowed",
                    arg,
                ));
            }
        }

        switch (version) {
            .V0, .V1 => {
                for (feat of features) {
                    let supported = false;
                    let it = server.iter();
                    while (cap := it.next()) {
                        if (cap.name().len > 0 && std.mem.startsWith(u8, feat.name, cap.name())) {
                            supported = true;
                            break;
                        }
                    }
                    if (!supported) {
                        return ProtocolUnitResult.fail(ProtocolError.unsupported(
                            "Command capability is not supported by server",
                            feat.name,
                        ));
                    }
                }
            },
            .V2 => {
                const cmd_cap = server.capability(_.asStr());
                for (feat of features) {
                    if (std.mem.eql(u8, feat.name, "agent") || std.mem.eql(u8, feat.name, "object-format")) {
                        continue;
                    }
                    let supported = false;
                    if (cap := cmd_cap) {
                        if (cap.supports(feat.name) ?? false) {
                            supported = true;
                        }
                    }
                    if (!supported) {
                        return ProtocolUnitResult.fail(ProtocolError.unsupported(
                            "Command capability is not supported by server",
                            feat.name,
                        ));
                    }
                }
            },
        }

        return ProtocolUnitResult.success();
    }
}

/// Format a client agent string for presentation to a Git server, prepending `"git/"` if absent.
/// Mirrors `gix_protocol::agent`.
pub fn agent(alloc: std.mem.Allocator, raw_name: []const u8): ([]u8)? {
    if (std.mem.startsWith(u8, raw_name, "git/")) {
        return unsafe { alloc.dupe(u8, raw_name) } catch null;
    }
    let out = OwnedBytes.init(alloc);
    out.appendSlice("git/") catch return null;
    out.appendSlice(raw_name) catch return null;
    return out.toOwnedSlice() catch null;
}

/// Internal helper to send a flush packet on a persistent `GitConnection`.
fn sendEndOfInteractionFlush(
    comptime R: type,
    comptime W: type,
    conn: *GitConnection(R, W),
    trace: bool,
): ProtocolUnitResult {
    if (conn.connectionPersistsAcrossMultipleRequests()) {
        let req = conn.request(WriteMode.Binary, MessageKind.flush(), trace);
        * = req.intoRead() catch |e| {
            return ProtocolUnitResult.fail(ProtocolError.corruption("Failed to send end-of-interaction flush", @errorName(e)));
        };
    }
    return ProtocolUnitResult.success();
}

/// Send a flush packet to gracefully terminate a stateful `GitConnection`.
/// Mirrors `gix_protocol::indicate_end_of_interaction`.
pub fn indicateEndOfInteraction(
    comptime R: type,
    comptime W: type,
    conn: *GitConnection(R, W),
    trace: bool,
): ProtocolUnitResult {
    return sendEndOfInteractionFlush(R, W, conn, trace);
}

/// Guard struct ensuring a graceful end-of-interaction flush packet is sent at most once.
/// Mirrors `gix_protocol::SendFlushOnDrop`.
pub fn SendFlushOnDrop(comptime R: type, comptime W: type): type {
    return struct {
        const Self = @This();

        pub inner: *GitConnection(R, W);
        pub trace_packetlines: bool;
        pub flush_packet_sent: bool;

        /// Construct a new `SendFlushOnDrop` guard.
        pub static fn init(conn: *GitConnection(R, W), trace_packetlines: bool): Self {
            return Self {
                inner: conn,
                trace_packetlines: trace_packetlines,
                flush_packet_sent: false,
            };
        }

        /// Send the flush packet once; subsequent calls are no-ops.
        pub fn indicateEndOfInteraction(*_): ProtocolUnitResult {
            if (_.flush_packet_sent) return ProtocolUnitResult.success();
            _.flush_packet_sent = true;
            return sendEndOfInteractionFlush(R, W, _.inner, _.trace_packetlines);
        }

        /// Teardown helper sending the flush packet if not already sent.
        pub fn deinit(*_) {
            * = _.indicateEndOfInteraction();
        }
    };
}
