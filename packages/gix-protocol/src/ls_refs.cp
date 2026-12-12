// Protocol V2 `ls-refs` command builder and `RefPrefixes` deduplicating DWIM expander.
// Ported from `crates.io/gix-protocol@0.69.0` (`src/ls_refs.rs`).

const std = @import("std");
import {
    Protocol,
    Capabilities,
    CommandCapability,
    GitConnection,
} from "gix-transport";
import { ProtocolError, ProtocolUnitResult } from "./error.cp";
import { Command, Feature, FeatureList, ArgList } from "./command.cp";
import { Ref, V2RefsResult, fromV2Refs } from "./handshake.cp";

/// Deduplicated, insertion-order-preserving set of `ref-prefix` filters sent to V2 `ls-refs`.
/// Mirrors `gix_protocol::ls_refs::RefPrefixes`.
pub struct RefPrefixes {
    pub prefixes: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty;

    /// Create an empty `RefPrefixes` set.
    pub static fn init(): RefPrefixes {
        return RefPrefixes {};
    }

    /// Add a single prefix if not already present (preserving first-seen order).
    pub fn add(*_, alloc: std.mem.Allocator, prefix: []const u8): bool {
        for (existing of _.prefixes.items) {
            if (std.mem.eql(u8, existing, prefix)) return true;
        }
        const copy = alloc.dupe(u8, prefix) catch return false;
        _.prefixes.append(alloc, copy) catch {
            alloc.free(copy);
            return false;
        };
        return true;
    }

    /// Extend this set with a slice of prefix byte slices, deduplicating in first-seen order.
    pub fn extend(*_, alloc: std.mem.Allocator, items: []const []const u8): bool {
        for (item of items) {
            if (!_.add(alloc, item)) return false;
        }
        return true;
    }

    /// Expand a single Git fetch refspec source pattern into DWIM `ref-prefix` candidates
    /// matching Git's `ls-refs` prefix expansion rules:
    /// - Wildcard `*` truncates at the first `*` (e.g. `refs/tags/prefix*` -> `refs/tags/prefix`).
    /// - Fully qualified `refs/...` or `HEAD` is kept as-is.
    /// - Short DWIM names (e.g. `main`, `dwim`) expand to `name`, `refs/name`, `refs/tags/name`,
    ///   `refs/heads/name`, `refs/remotes/name`, `refs/remotes/name/HEAD`.
    pub fn addFromRefspecStr(*_, alloc: std.mem.Allocator, raw_spec: []const u8): bool {
        let spec = raw_spec;
        // Strip leading '+' (force) or '^' (negative refspec -> skip)
        if (spec.len == 0) return true;
        if (spec[0] == '^') return true;
        if (spec[0] == '+') spec = spec[1..];

        // Extract LHS before ':'
        if (colon := std.mem.indexOfScalar(u8, spec, ':')) {
            spec = spec[0..colon];
        }
        if (spec.len == 0) return true;

        // Truncate at first glob '*'
        if (star := std.mem.indexOfScalar(u8, spec, '*')) {
            const prefix = spec[0..star];
            if (prefix.len > 0) {
                return _.add(alloc, prefix);
            }
            return true;
        }

        if (std.mem.eql(u8, spec, "HEAD") || std.mem.startsWith(u8, spec, "refs/")) {
            return _.add(alloc, spec);
        }

        // DWIM expansion for short ref names
        const dwim_prefixes: [5][]const u8 = [
            "refs/",
            "refs/tags/",
            "refs/heads/",
            "refs/remotes/",
            "refs/remotes/",
        ];
        if (!_.add(alloc, spec)) return false;

        let buf = std.ArrayListUnmanaged(u8).empty;
        defer buf.deinit(alloc);

        let idx: usize = 0;
        while (idx < dwim_prefixes.len) {
            buf.clearRetainingCapacity();
            buf.appendSlice(alloc, dwim_prefixes[idx]) catch return false;
            buf.appendSlice(alloc, spec) catch return false;
            if (idx == 4) {
                buf.appendSlice(alloc, "/HEAD") catch return false;
            }
            if (!_.add(alloc, buf.items)) return false;
            idx += 1;
        }
        return true;
    }

    /// Build `RefPrefixes` from an array of fetch refspec strings.
    pub static fn fromRefspecStrs(alloc: std.mem.Allocator, specs: []const []const u8): RefPrefixes {
        let out = RefPrefixes.init();
        for (spec of specs) {
            * = out.addFromRefspecStr(alloc, spec);
        }
        return out;
    }

    /// Append `"ref-prefix <p>"` arguments for every stored prefix into `out_args`.
    pub fn appendAsArgs(alloc: std.mem.Allocator, out_args: *ArgList): bool {
        let buf = std.ArrayListUnmanaged(u8).empty;
        defer buf.deinit(alloc);
        for (prefix of _.prefixes.items) {
            buf.clearRetainingCapacity();
            buf.appendSlice(alloc, "ref-prefix ") catch return false;
            buf.appendSlice(alloc, prefix) catch return false;
            if (!out_args.push(alloc, buf.items)) return false;
        }
        return true;
    }

    /// Return the number of stored prefixes.
    pub fn len(): usize {
        return _.prefixes.items.len;
    }

    /// Return the `i`-th prefix, or `null`.
    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.prefixes.items.len) return null;
        return _.prefixes.items[idx];
    }

    /// Free all owned prefix strings.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (p of _.prefixes.items) alloc.free(p);
        _.prefixes.deinit(alloc);
    }
}

/// A Protocol V2 `ls-refs` command ready for validation and invocation on a transport.
/// Mirrors `gix_protocol::LsRefsCommand`.
pub struct LsRefsCommand {
    pub capabilities: Capabilities;
    pub features: FeatureList;
    pub arguments: ArgList;

    /// Construct a `LsRefsCommand` from server `capabilities`, optional `ref_prefixes`, and client `agent_feat`.
    pub static fn init(
        alloc: std.mem.Allocator,
        ref_prefixes: (*const RefPrefixes)?,
        capabilities: Capabilities,
        agent_feat: Feature,
    ): LsRefsCommand {
        let features = Command.LsRefs.defaultFeatures(alloc, Protocol.V2, capabilities);
        if (cloned_agent := agent_feat.clone(alloc)) {
            * = features.push(alloc, cloned_agent);
        }

        let arguments = Command.LsRefs.initialV2Arguments(alloc, features.items.items);
        if (ls_cap := capabilities.capability("ls-refs")) {
            if (ls_cap.supports("unborn") ?? false) {
                * = arguments.push(alloc, "unborn");
            }
        }

        if (rp := ref_prefixes) {
            * = rp.appendAsArgs(alloc, &arguments);
        }

        return LsRefsCommand {
            capabilities: capabilities,
            features: features,
            arguments: arguments,
        };
    }

    /// Validate this command's arguments and features against the server's capabilities.
    pub fn validate(alloc: std.mem.Allocator): ProtocolUnitResult {
        let arg_slices = std.ArrayListUnmanaged([]const u8).empty;
        defer arg_slices.deinit(alloc);
        for (a of _.arguments.items.items) {
            arg_slices.append(alloc, a) catch {
                return ProtocolUnitResult.fail(ProtocolError.outOfMemory());
            };
        }
        return Command.LsRefs.validateArgumentPrefixes(
            Protocol.V2,
            _.capabilities,
            arg_slices.items,
            _.features.items.items,
        );
    }

    /// Invoke this `ls-refs` command on a `GitConnection(R, W)` and parse the V2 ref list.
    pub fn invoke(
        comptime R: type,
        comptime W: type,
        alloc: std.mem.Allocator,
        conn: *GitConnection(R, W),
        trace: bool,
    ): V2RefsResult {
        const val_res = _.validate(alloc);
        if (!val_res.ok) {
            return V2RefsResult { ok: false, err: val_res.err };
        }

        let caps = std.ArrayListUnmanaged(CommandCapability).empty;
        defer caps.deinit(alloc);
        for (f of _.features.items.items) {
            caps.append(alloc, f.toCommandCapability()) catch {
                return V2RefsResult { ok: false, err: ProtocolError.outOfMemory() };
            };
        }

        let arg_slices = std.ArrayListUnmanaged([]const u8).empty;
        defer arg_slices.deinit(alloc);
        for (a of _.arguments.items.items) {
            arg_slices.append(alloc, a) catch {
                return V2RefsResult { ok: false, err: ProtocolError.outOfMemory() };
            };
        }

        const opt_args: ([]const []const u8)? = if (arg_slices.items.len > 0) arg_slices.items else null;
        let reader = conn.invoke(Command.LsRefs.asStr(), caps.items, opt_args, trace) catch |e| {
            return V2RefsResult {
                ok: false,
                err: ProtocolError.corruption("Could not invoke ls-refs", @errorName(e)),
            };
        };
        defer reader.deinit();

        return fromV2Refs(R, alloc, &reader);
    }

    /// Free owned feature and argument lists.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.features.deinit(alloc);
        _.arguments.deinit(alloc);
    }
}
