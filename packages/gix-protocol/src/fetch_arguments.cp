// Fetch command arguments builder and V1/V2 wire serializer.
// Ported from `crates.io/gix-protocol@0.69.0`
// (`src/fetch/arguments/mod.rs`, `src/fetch/arguments/io.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { SecondsSinceUnixEpoch } from "gix-date";
import {
    Protocol,
    WriteMode,
    MessageKind,
    CommandCapability,
    ExtendedPacketReader,
    GitConnection,
} from "gix-transport";
import { ProtocolError, ProtocolUnitResult } from "./error.cp";
import { Command, Feature, FeatureList, ArgList } from "./command.cp";

/// Prepared V1 request state returned by `Arguments.prepareV1`.
pub struct PreparedV1 {
    pub on_into_read: MessageKind = MessageKind.flush(),
    pub retained_args: ArgList? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ra := &_.retained_args) {
            if (list := ra.*) {
                let mut_list = list;
                mut_list.deinit(alloc);
            }
            _.retained_args = null;
        }
    }
}

/// Builder for Git `fetch` protocol arguments supporting both Protocol V0/V1 and Protocol V2.
/// Mirrors `gix_protocol::fetch::Arguments`.
pub struct Arguments {
    pub features: FeatureList = FeatureList.init();
    pub args: ArgList = ArgList.init();
    pub haves: ArgList = ArgList.init();

    pub filter_supported: bool = false;
    pub shallow_supported: bool = false;
    pub deepen_since_supported: bool = false;
    pub deepen_not_supported: bool = false;
    pub deepen_relative_supported: bool = false;
    pub ref_in_want_supported: bool = false;
    pub supports_include_tag: bool = false;

    pub features_for_first_want: ArgList? = null;
    pub version: Protocol = Protocol.V2;
    pub trace: bool = false;

    /// Create a new `Arguments` configured for protocol `version` and negotiated `features`.
    pub static fn init(
        alloc: std.mem.Allocator,
        version: Protocol,
        features: []const Feature,
        trace: bool,
    ): Arguments {
        let owned_feats = FeatureList.init();
        for (f of features) {
            if (cloned := f.clone(alloc)) {
                * = owned_feats.push(alloc, cloned);
            }
        }

        const filter_cap = owned_feats.contains("filter");
        const shallow_cap = owned_feats.contains("shallow");
        const ref_in_want_cap = owned_feats.contains("ref-in-want");

        let deepen_since_cap = shallow_cap;
        let deepen_not_cap = shallow_cap;
        let deepen_relative_cap = shallow_cap;
        let include_tag_cap = true;
        let initial_args = ArgList.init();
        let first_want_feats: ArgList? = null;

        switch (version) {
            .V0, .V1 => {
                deepen_since_cap = owned_feats.contains("deepen-since");
                deepen_not_cap = owned_feats.contains("deepen-not");
                deepen_relative_cap = owned_feats.contains("deepen-relative");
                include_tag_cap = owned_feats.contains("include-tag");

                let baked = ArgList.init();
                let fbuf = std.ArrayListUnmanaged(u8).empty;
                defer fbuf.deinit(alloc);

                for (f of owned_feats.items.items) {
                    if (std.mem.eql(u8, f.name, "include-tag")) continue;
                    fbuf.clearRetainingCapacity();
                    fbuf.appendSlice(alloc, f.name) catch continue;
                    if (v := f.value) {
                        fbuf.append(alloc, '=') catch continue;
                        fbuf.appendSlice(alloc, v) catch continue;
                    }
                    * = baked.push(alloc, fbuf.items);
                }
                first_want_feats = baked;
            },
            .V2 => {
                include_tag_cap = true;
                initial_args = Command.Fetch.initialV2Arguments(alloc, owned_feats.items.items);
            },
        }

        return Arguments {
            features: owned_feats,
            args: initial_args,
            haves: ArgList.init(),
            filter_supported: filter_cap,
            shallow_supported: shallow_cap,
            deepen_since_supported: deepen_since_cap,
            deepen_not_supported: deepen_not_cap,
            deepen_relative_supported: deepen_relative_cap,
            ref_in_want_supported: ref_in_want_cap,
            supports_include_tag: include_tag_cap,
            features_for_first_want: first_want_feats,
            version: version,
            trace: trace,
        };
    }

    /// Return `true` if neither `have` nor `want` lines have been added.
    pub fn isEmpty(): bool {
        if (_.haves.len() > 0) return false;
        let i = _.args.len();
        while (i > 0) {
            i -= 1;
            if (std.mem.startsWith(u8, _.args.items.items[i], "want ")) return false;
        }
        return true;
    }

    /// Capability query predicates mirroring `gix_protocol::fetch::Arguments`.
    pub fn canUseFilter(): bool { return _.filter_supported; }
    pub fn canUseShallow(): bool { return _.shallow_supported; }
    pub fn canUseDeepen(): bool { return _.shallow_supported; }
    pub fn canUseDeepenSince(): bool { return _.deepen_since_supported; }
    pub fn canUseDeepenNot(): bool { return _.deepen_not_supported; }
    pub fn canUseDeepenRelative(): bool { return _.deepen_relative_supported; }
    pub fn canUseRefInWant(): bool { return _.ref_in_want_supported; }
    pub fn canUseIncludeTag(): bool { return _.supports_include_tag; }

    /// Return `true` if fetch operates statelessly (either transport is stateless or protocol is V2).
    pub fn isStateless(transport_is_stateless: bool): bool {
        return transport_is_stateless || _.version == .V2;
    }

    /// Add `want <hex-oid>` (attaching V1 feature list to the very first `want` line).
    pub fn want(*_, alloc: std.mem.Allocator, id: ObjectId): bool {
        let hex_buf: [64]u8 = undefined;
        const hex = id.hexToBuf(&hex_buf);

        let line = std.ArrayListUnmanaged(u8).empty;
        defer line.deinit(alloc);
        line.appendSlice(alloc, "want ") catch return false;
        line.appendSlice(alloc, hex) catch return false;

        if (fw := &_.features_for_first_want) {
            if (feat_list := fw.*) {
                let mut_list = feat_list;
                if (mut_list.len() > 0) {
                    for (feat of mut_list.items.items) {
                        line.append(alloc, ' ') catch {
                            mut_list.deinit(alloc);
                            _.features_for_first_want = null;
                            return false;
                        };
                        line.appendSlice(alloc, feat) catch {
                            mut_list.deinit(alloc);
                            _.features_for_first_want = null;
                            return false;
                        };
                    }
                }
                mut_list.deinit(alloc);
                _.features_for_first_want = null;
            }
        }

        return _.args.push(alloc, line.items);
    }

    /// Add `want-ref <ref_path>`.
    pub fn wantRef(*_, alloc: std.mem.Allocator, ref_path: []const u8): bool {
        let line = std.ArrayListUnmanaged(u8).empty;
        defer line.deinit(alloc);
        line.appendSlice(alloc, "want-ref ") catch return false;
        line.appendSlice(alloc, ref_path) catch return false;
        return _.args.push(alloc, line.items);
    }

    /// Add `have <hex-oid>`.
    pub fn have(*_, alloc: std.mem.Allocator, id: ObjectId): bool {
        let hex_buf: [64]u8 = undefined;
        const hex = id.hexToBuf(&hex_buf);

        let line = std.ArrayListUnmanaged(u8).empty;
        defer line.deinit(alloc);
        line.appendSlice(alloc, "have ") catch return false;
        line.appendSlice(alloc, hex) catch return false;
        return _.haves.push(alloc, line.items);
    }

    /// Add `shallow <hex-oid>` if shallow is supported.
    pub fn shallow(*_, alloc: std.mem.Allocator, id: ObjectId): bool {
        if (!_.shallow_supported) return false;
        let hex_buf: [64]u8 = undefined;
        const hex = id.hexToBuf(&hex_buf);

        let line = std.ArrayListUnmanaged(u8).empty;
        defer line.deinit(alloc);
        line.appendSlice(alloc, "shallow ") catch return false;
        line.appendSlice(alloc, hex) catch return false;
        return _.args.push(alloc, line.items);
    }

    /// Add `deepen <depth>` if shallow is supported.
    pub fn deepen(*_, alloc: std.mem.Allocator, depth: usize): bool {
        if (!_.shallow_supported) return false;
        let buf: [48]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "deepen {d}", .{depth}) catch return false;
        return _.args.push(alloc, s);
    }

    /// Add `deepen-since <seconds>` if `deepen-since` is supported.
    pub fn deepenSince(*_, alloc: std.mem.Allocator, seconds: SecondsSinceUnixEpoch): bool {
        if (!_.deepen_since_supported) return false;
        let buf: [48]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "deepen-since {d}", .{seconds}) catch return false;
        return _.args.push(alloc, s);
    }

    /// Add `deepen-relative` if `deepen-relative` is supported.
    pub fn deepenRelative(*_, alloc: std.mem.Allocator): bool {
        if (!_.deepen_relative_supported) return false;
        return _.args.push(alloc, "deepen-relative");
    }

    /// Add `deepen-not <ref_path>` if `deepen-not` is supported.
    pub fn deepenNot(*_, alloc: std.mem.Allocator, ref_path: []const u8): bool {
        if (!_.deepen_not_supported) return false;
        let line = std.ArrayListUnmanaged(u8).empty;
        defer line.deinit(alloc);
        line.appendSlice(alloc, "deepen-not ") catch return false;
        line.appendSlice(alloc, ref_path) catch return false;
        return _.args.push(alloc, line.items);
    }

    /// Add `filter <spec>` if `filter` is supported.
    pub fn filter(*_, alloc: std.mem.Allocator, spec: []const u8): bool {
        if (!_.filter_supported) return false;
        let line = std.ArrayListUnmanaged(u8).empty;
        defer line.deinit(alloc);
        line.appendSlice(alloc, "filter ") catch return false;
        line.appendSlice(alloc, spec) catch return false;
        return _.args.push(alloc, line.items);
    }

    /// Enable `include-tag` if supported by the server.
    pub fn useIncludeTag(*_, alloc: std.mem.Allocator): bool {
        if (!_.supports_include_tag) return false;
        return _.addFeature(alloc, "include-tag");
    }

    /// Unconditionally add a feature (into V1 first-want feature list or V2 argument list).
    pub fn addFeature(*_, alloc: std.mem.Allocator, feature: []const u8): bool {
        switch (_.version) {
            .V0, .V1 => {
                if (fw := &_.features_for_first_want) {
                    if (list := fw.*) {
                        let mut_list = list;
                        const ok = mut_list.push(alloc, feature);
                        _.features_for_first_want = mut_list;
                        return ok;
                    }
                }
                return false;
            },
            .V2 => {
                return _.args.push(alloc, feature);
            },
        }
    }

    /// Prepare V1 wire ordering: moves the first `want ` line to index 0, determines closing
    /// message (`Text("done")` vs `Flush`), and optionally clones `args` for stateless transports.
    /// Mirrors `Arguments::prepare_v1`.
    pub fn prepareV1(
        *_,
        alloc: std.mem.Allocator,
        transport_is_stateful: bool,
        add_done_argument: bool,
    ): PreparedV1 {
        const on_into_read = if (add_done_argument)
            MessageKind.text("done")
        else
            MessageKind.flush();

        let retained: ArgList? = null;
        if (!transport_is_stateful) {
            let clone_list = ArgList.init();
            for (a of _.args.items.items) {
                * = clone_list.push(alloc, a);
            }
            retained = clone_list;
        }

        // Ensure a `want ` line is at index 0 so V1 capabilities appear on the first line.
        let i: usize = 0;
        while (i < _.args.items.items.len) {
            if (std.mem.startsWith(u8, _.args.items.items[i], "want ")) {
                if (i != 0) {
                    const tmp = _.args.items.items[0];
                    _.args.items.items[0] = _.args.items.items[i];
                    _.args.items.items[i] = tmp;
                }
                break;
            }
            i += 1;
        }

        return PreparedV1 {
            on_into_read: on_into_read,
            retained_args: retained,
        };
    }

    /// Send all accumulated `args` and `haves` over `conn` according to Protocol V1 or V2,
    /// returning the `ExtendedPacketReader(R)` for reading the server's fetch response.
    /// Mirrors `Arguments::send`.
    pub fn send(
        *_,
        comptime R: type,
        comptime W: type,
        alloc: std.mem.Allocator,
        conn: *GitConnection(R, W),
        add_done_argument: bool,
    ): ExtendedPacketReader(R)? {
        if (_.haves.len() == 0 && !add_done_argument) return null;

        switch (_.version) {
            .V0, .V1 => {
                let prep = _.prepareV1(alloc, conn.connectionPersistsAcrossMultipleRequests(), add_done_argument);
                let req = conn.request(WriteMode.OneLfTerminatedLinePerWriteCall, prep.on_into_read, _.trace);

                let has_args = _.args.len() > 0;
                for (arg of _.args.items.items) {
                    req.writeAll(arg) catch {
                        prep.deinit(alloc);
                        return null;
                    };
                }
                if (has_args) {
                    req.writeMessage(MessageKind.flush()) catch {
                        prep.deinit(alloc);
                        return null;
                    };
                }
                for (have_line of _.haves.items.items) {
                    req.writeAll(have_line) catch {
                        prep.deinit(alloc);
                        return null;
                    };
                }

                // Clear sent args/haves; restore retained args if stateless.
                _.args.deinit(alloc);
                _.args = prep.retained_args ?? ArgList.init();
                prep.retained_args = null;
                _.haves.deinit(alloc);
                _.haves = ArgList.init();

                return req.intoRead() catch null;
            },
            .V2 => {
                let caps = std.ArrayListUnmanaged(CommandCapability).empty;
                defer caps.deinit(alloc);
                for (f of _.features.items.items) {
                    caps.append(alloc, f.toCommandCapability()) catch return null;
                }

                let all_args = std.ArrayListUnmanaged([]const u8).empty;
                defer all_args.deinit(alloc);
                for (a of _.args.items.items) {
                    all_args.append(alloc, a) catch return null;
                }
                for (h of _.haves.items.items) {
                    all_args.append(alloc, h) catch return null;
                }
                if (add_done_argument) {
                    all_args.append(alloc, "done") catch return null;
                }

                const reader = conn.invoke(Command.Fetch.asStr(), caps.items, all_args.items, _.trace) catch return null;

                // In V2 stateless mode, args are preserved across rounds while haves are cleared.
                _.haves.deinit(alloc);
                _.haves = ArgList.init();
                return reader;
            },
        }
    }

    /// Free all owned resources.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.features.deinit(alloc);
        _.args.deinit(alloc);
        _.haves.deinit(alloc);
        if (fw := &_.features_for_first_want) {
            if (list := fw.*) {
                let mut_list = list;
                mut_list.deinit(alloc);
            }
            _.features_for_first_want = null;
        }
    }
}
