// Fetch response parsing for Protocol V1 & V2: Acknowledgements, ShallowUpdates, WantedRefs, and Packfile handoff.
// Ported from `crates.io/gix-protocol@0.69.0`
// (`src/fetch/response/mod.rs`, `src/fetch/response/io.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { Update as ShallowUpdate } from "gix-shallow";
import {
    Protocol,
    MessageKind,
    ExtendedPacketReader,
} from "gix-transport";
import { ProtocolError, ProtocolUnitResult } from "./error.cp";
import { Feature } from "./command.cp";

/// Discriminant for `Acknowledgement`.
pub enum AcknowledgementKind {
    /// The contained object ID is known in common with the server.
    Common,
    /// The server is ready to send a packfile.
    Ready,
    /// No common objects acknowledged in this round.
    Nak,
}

/// Result of parsing an `Acknowledgement` line.
pub struct AckParseResult {
    pub ok: bool = false;
    pub ack: Acknowledgement = Acknowledgement {},
    pub err: ProtocolError = ProtocolError {};
}

/// An `'ACK'` / `'ready'` / `'NAK'` line received from a Git server during fetch negotiation.
pub struct Acknowledgement {
    pub kind: AcknowledgementKind = AcknowledgementKind.Nak;
    pub object_id: ObjectId? = null;

    /// Construct `Acknowledgement.Common(oid)`.
    pub static fn common(oid: ObjectId): Acknowledgement {
        return Acknowledgement { kind: AcknowledgementKind.Common, object_id: oid };
    }

    /// Construct `Acknowledgement.Ready`.
    pub static fn ready(): Acknowledgement {
        return Acknowledgement { kind: AcknowledgementKind.Ready, object_id: null };
    }

    /// Construct `Acknowledgement.Nak`.
    pub static fn nak(): Acknowledgement {
        return Acknowledgement { kind: AcknowledgementKind.Nak, object_id: null };
    }

    /// Parse an `Acknowledgement` from a server response line (`ready`, `NAK`, `ACK <oid> [common|ready]`).
    /// Mirrors `Acknowledgement::from_line`.
    pub static fn fromLine(line: []const u8): AckParseResult {
        const trimmed = std.mem.trimRight(u8, line, " \t\r\n");
        let it = std.mem.splitScalar(u8, trimmed, ' ');
        const first = it.next() ?? {
            return AckParseResult { ok: false, err: ProtocolError.unknownLine(line) };
        };

        if (std.mem.eql(u8, first, "ready")) {
            return AckParseResult { ok: true, ack: Acknowledgement.ready(), err: ProtocolError.ok() };
        }
        if (std.mem.eql(u8, first, "NAK")) {
            return AckParseResult { ok: true, ack: Acknowledgement.nak(), err: ProtocolError.ok() };
        }
        if (std.mem.eql(u8, first, "ACK")) {
            const id_tok = it.next() ?? {
                return AckParseResult { ok: false, err: ProtocolError.unknownLine(line) };
            };
            const decoded = ObjectId.fromHex(id_tok);
            if (!decoded.ok) {
                return AckParseResult { ok: false, err: ProtocolError.unknownLine(line) };
            }
            if (desc := it.next()) {
                if (std.mem.eql(u8, desc, "ready")) {
                    return AckParseResult { ok: true, ack: Acknowledgement.ready(), err: ProtocolError.ok() };
                }
                if (!std.mem.eql(u8, desc, "common")) {
                    return AckParseResult { ok: false, err: ProtocolError.unknownLine(line) };
                }
            }
            return AckParseResult { ok: true, ack: Acknowledgement.common(decoded.value), err: ProtocolError.ok() };
        }

        return AckParseResult { ok: false, err: ProtocolError.unknownLine(line) };
    }

    /// Return the acknowledged common `ObjectId`, or `null` for `Ready`/`Nak`.
    pub fn id(): ObjectId? {
        if (_.kind == .Common) return _.object_id;
        return null;
    }

    /// Check equality with another `Acknowledgement`.
    pub fn eql(other: Acknowledgement): bool {
        if (_.kind != other.kind) return false;
        if (a := _.object_id) {
            if (b := other.object_id) return a.eql(b);
            return false;
        }
        return other.object_id == null;
    }
}

/// Result of parsing a `shallow <oid>` or `unshallow <oid>` line.
pub struct ShallowUpdateParseResult {
    pub ok: bool = false;
    pub update: ShallowUpdate = ShallowUpdate {},
    pub err: ProtocolError = ProtocolError {};
}

/// Parse a `ShallowUpdate` (`shallow <oid>` or `unshallow <oid>`) from a server response line.
/// Mirrors `fetch::response::shallow_update_from_line`.
pub fn shallowUpdateFromLine(line: []const u8): ShallowUpdateParseResult {
    const trimmed = std.mem.trimRight(u8, line, " \t\r\n");
    const sp_opt = std.mem.indexOfScalar(u8, trimmed, ' ');
    if (sp_opt == null) {
        return ShallowUpdateParseResult { ok: false, err: ProtocolError.unknownLine(line) };
    }
    const sp = sp_opt.?;
    const prefix = trimmed[0..sp];
    const id_str = trimmed[sp + 1 ..];
    const decoded = ObjectId.fromHex(id_str);
    if (!decoded.ok) {
        return ShallowUpdateParseResult { ok: false, err: ProtocolError.unknownLine(line) };
    }
    if (std.mem.eql(u8, prefix, "shallow")) {
        return ShallowUpdateParseResult { ok: true, update: ShallowUpdate.shallow(decoded.value), err: ProtocolError.ok() };
    }
    if (std.mem.eql(u8, prefix, "unshallow")) {
        return ShallowUpdateParseResult { ok: true, update: ShallowUpdate.unshallow(decoded.value), err: ProtocolError.ok() };
    }
    return ShallowUpdateParseResult { ok: false, err: ProtocolError.unknownLine(line) };
}

/// Result of parsing a `wanted-refs` line (`<oid> <ref-path>`).
pub struct WantedRefParseResult {
    pub ok: bool = false;
    pub wanted_ref: WantedRef = WantedRef {},
    pub err: ProtocolError = ProtocolError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.wanted_ref.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// A `wanted-ref` line received from the server in V2 `wanted-refs` sections.
pub struct WantedRef {
    pub id: ObjectId = ObjectId {},
    pub path: []u8 = &.{};

    /// Construct an owned `WantedRef`.
    pub static fn init(alloc: std.mem.Allocator, id: ObjectId, path: []const u8): WantedRef? {
        const copy = alloc.dupe(u8, path) catch return null;
        return WantedRef { id: id, path: copy };
    }

    /// Parse `<hex-oid> <ref-path>` into a `WantedRef`.
    /// Mirrors `WantedRef::from_line`.
    pub static fn fromLine(alloc: std.mem.Allocator, line: []const u8): WantedRefParseResult {
        const trimmed = std.mem.trimRight(u8, line, " \t\r\n");
        const sp_opt = std.mem.indexOfScalar(u8, trimmed, ' ');
        if (sp_opt == null) {
            return WantedRefParseResult { ok: false, err: ProtocolError.unknownLine(line) };
        }
        const sp = sp_opt.?;
        const id_str = trimmed[0..sp];
        const path_str = trimmed[sp + 1 ..];
        const decoded = ObjectId.fromHex(id_str);
        if (!decoded.ok) {
            return WantedRefParseResult { ok: false, err: ProtocolError.unknownLine(line) };
        }
        const wr_opt = WantedRef.init(alloc, decoded.value, path_str);
        if (wr_opt == null) {
            return WantedRefParseResult { ok: false, err: ProtocolError.outOfMemory() };
        }
        return WantedRefParseResult { ok: true, wanted_ref: wr_opt.?, err: ProtocolError.ok() };
    }

    /// Check equality with another `WantedRef`.
    pub fn eql(other: WantedRef): bool {
        return _.id.eql(other.id) && std.mem.eql(u8, _.path, other.path);
    }

    /// Free owned path memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) {
            alloc.free(_.path);
            _.path = &.{};
        }
    }
}

/// Result of parsing a complete V1/V2 fetch `Response` from a line reader.
pub struct ResponseParseResult {
    pub ok: bool = false;
    pub response: Response = Response {},
    pub err: ProtocolError = ProtocolError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.response.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// A parsed Git fetch response containing acknowledgements, shallow updates, wanted refs,
/// and whether a packfile follows on the stream (`gix_protocol::fetch::Response`).
pub struct Response {
    pub acks: std.ArrayListUnmanaged(Acknowledgement) = std.ArrayListUnmanaged(Acknowledgement).empty;
    pub shallows: std.ArrayListUnmanaged(ShallowUpdate) = std.ArrayListUnmanaged(ShallowUpdate).empty;
    pub wanted_refs: std.ArrayListUnmanaged(WantedRef) = std.ArrayListUnmanaged(WantedRef).empty;
    pub has_pack: bool = false;

    /// Construct an empty `Response`.
    pub static fn init(): Response {
        return Response {};
    }

    /// Return `true` if a packfile follows this response on the reader.
    pub fn hasPack(): bool {
        return _.has_pack;
    }

    /// Return all parsed `Acknowledgement` entries.
    pub fn acknowledgements(): []const Acknowledgement {
        return _.acks.items;
    }

    /// Return all parsed `ShallowUpdate` entries.
    pub fn shallowUpdates(): []const ShallowUpdate {
        return _.shallows.items;
    }

    /// Return all parsed `WantedRef` entries.
    pub fn wantedRefs(): []const WantedRef {
        return _.wanted_refs.items;
    }

    /// Append V1 shallow updates obtained during the initial handshake.
    pub fn appendV1ShallowUpdates(*_, alloc: std.mem.Allocator, updates: []const ShallowUpdate): bool {
        for (u of updates) {
            _.shallows.append(alloc, u) catch return false;
        }
        return true;
    }

    /// Verify that `features` contains the minimum required capabilities for `version`.
    /// For V0/V1, requires `multi_ack_detailed` and either `side-band` or `side-band-64k`.
    /// Mirrors `Response::check_required_features`.
    pub static fn checkRequiredFeatures(version: Protocol, features: []const Feature): ProtocolUnitResult {
        switch (version) {
            .V0, .V1 => {
                let has_multi_ack_detailed = false;
                let has_sideband = false;
                for (f of features) {
                    if (std.mem.eql(u8, f.name, "multi_ack_detailed")) has_multi_ack_detailed = true;
                    if (std.mem.eql(u8, f.name, "side-band") || std.mem.eql(u8, f.name, "side-band-64k")) {
                        has_sideband = true;
                    }
                }
                if (!has_multi_ack_detailed) {
                    return ProtocolUnitResult.fail(ProtocolError.unsupported(
                        "Currently we require feature \"multi_ack_detailed\", which is not supported by the server",
                        "multi_ack_detailed",
                    ));
                }
                if (!has_sideband) {
                    return ProtocolUnitResult.fail(ProtocolError.unsupported(
                        "Currently we require feature \"side-band OR side-band-64k\", which is not supported by the server",
                        "side-band",
                    ));
                }
            },
            .V2 => {},
        }
        return ProtocolUnitResult.success();
    }

    /// Parse a V1 peeked line as an `Acknowledgement` or `ShallowUpdate`; return `true` if neither
    /// matches (indicating the start of the packfile stream).
    /// Mirrors `Response::parse_v1_ack_or_shallow_or_assume_pack`.
    pub static fn parseV1AckOrShallowOrAssumePack(
        alloc: std.mem.Allocator,
        acks: *std.ArrayListUnmanaged(Acknowledgement),
        shallows: *std.ArrayListUnmanaged(ShallowUpdate),
        peeked_line: []const u8,
    ): bool {
        const ack_res = Acknowledgement.fromLine(peeked_line);
        if (ack_res.ok) {
            if (ack_id := ack_res.ack.id()) {
                let exists = false;
                for (existing of acks.items) {
                    if (eid := existing.id()) {
                        if (eid.eql(ack_id)) {
                            exists = true;
                            break;
                        }
                    }
                }
                if (!exists) {
                    acks.append(alloc, ack_res.ack) catch {};
                }
            } else {
                acks.append(alloc, ack_res.ack) catch {};
            }
            return false;
        }

        const sh_res = shallowUpdateFromLine(peeked_line);
        if (sh_res.ok) {
            shallows.append(alloc, sh_res.update) catch {};
            return false;
        }

        return true;
    }

    /// Parse a Protocol V0/V1 or V2 fetch response from `reader`.
    /// Mirrors `Response::from_line_reader`.
    pub static fn fromLineReader(
        comptime R: type,
        alloc: std.mem.Allocator,
        version: Protocol,
        reader: *ExtendedPacketReader(R),
        client_expects_pack: bool,
        wants_to_negotiate: bool,
    ): ResponseParseResult {
        switch (version) {
            .V0, .V1 => {
                let acks = std.ArrayListUnmanaged(Acknowledgement).empty;
                let shallows = std.ArrayListUnmanaged(ShallowUpdate).empty;
                let line_buf = std.ArrayListUnmanaged(u8).empty;
                defer line_buf.deinit(alloc);

                let saw_ready = false;
                let has_pack = false;

                while (true) {
                    line_buf.clearRetainingCapacity();
                    let peek = reader.peekDataLine();
                    if (!peek.ok) {
                        acks.deinit(alloc);
                        shallows.deinit(alloc);
                        return ResponseParseResult {
                            ok: false,
                            err: ProtocolError.fromTransport(peek.err),
                        };
                    }

                    let peeked_slice: []const u8 = "";
                    if (peek.has_line) {
                        peeked_slice = peek.data;
                    } else {
                        // Maybe we hit a shallow flush packet — consume/reset and retry once.
                        * = reader.readlineStr(alloc, &line_buf) catch {
                            acks.deinit(alloc);
                            shallows.deinit(alloc);
                            return ResponseParseResult {
                                ok: false,
                                err: ProtocolError.unexpectedEof("Failed reading after flush"),
                            };
                        };
                        reader.reset(Protocol.V1);
                        const peek2 = reader.peekDataLine();
                        if (!peek2.ok) {
                            acks.deinit(alloc);
                            shallows.deinit(alloc);
                            return ResponseParseResult {
                                ok: false,
                                err: ProtocolError.fromTransport(peek2.err),
                            };
                        }
                        if (!peek2.has_line) {
                            has_pack = false;
                            break;
                        }
                        peeked_slice = peek2.data;
                    }

                    if (Response.parseV1AckOrShallowOrAssumePack(alloc, &acks, &shallows, peeked_slice)) {
                        has_pack = true;
                        break;
                    }

                    line_buf.clearRetainingCapacity();
                    * = reader.readlineStr(alloc, &line_buf) catch {
                        acks.deinit(alloc);
                        shallows.deinit(alloc);
                        return ResponseParseResult {
                            ok: false,
                            err: ProtocolError.unexpectedEof("Failed consuming peeked V1 line"),
                        };
                    };

                    if (acks.items.len > 0) {
                        const last = acks.items[acks.items.len - 1];
                        if (last.kind == .Ready) saw_ready = true;
                        if (last.kind == .Nak && (!client_expects_pack || !saw_ready)) {
                            if (!wants_to_negotiate) continue;
                            has_pack = false;
                            break;
                        }
                    }
                }

                return ResponseParseResult {
                    ok: true,
                    response: Response {
                        acks: acks,
                        shallows: shallows,
                        wanted_refs: std.ArrayListUnmanaged(WantedRef).empty,
                        has_pack: has_pack,
                    },
                    err: ProtocolError.ok(),
                };
            },
            .V2 => {
                reader.reset(Protocol.V2);
                let acks = std.ArrayListUnmanaged(Acknowledgement).empty;
                let shallows = std.ArrayListUnmanaged(ShallowUpdate).empty;
                let wanted_refs = std.ArrayListUnmanaged(WantedRef).empty;
                let line_buf = std.ArrayListUnmanaged(u8).empty;
                defer line_buf.deinit(alloc);

                let has_pack = false;

                while (true) {
                    line_buf.clearRetainingCapacity();
                    const n = reader.readlineStr(alloc, &line_buf) catch |e| {
                        acks.deinit(alloc);
                        shallows.deinit(alloc);
                        for (w of wanted_refs.items) {
                            let mw = w;
                            mw.deinit(alloc);
                        }
                        wanted_refs.deinit(alloc);
                        return ResponseParseResult {
                            ok: false,
                            err: ProtocolError.corruption("Failed to read V2 section header", @errorName(e)),
                        };
                    };
                    if (n == 0) {
                        acks.deinit(alloc);
                        shallows.deinit(alloc);
                        for (w of wanted_refs.items) {
                            let mw = w;
                            mw.deinit(alloc);
                        }
                        wanted_refs.deinit(alloc);
                        return ResponseParseResult {
                            ok: false,
                            err: ProtocolError.unexpectedEof("Could not read message headline"),
                        };
                    }

                    const header = std.mem.trimRight(u8, line_buf.items, " \t\r\n");
                    if (std.mem.eql(u8, header, "acknowledgments")) {
                        while (true) {
                            line_buf.clearRetainingCapacity();
                            const ln = reader.readlineStr(alloc, &line_buf) catch {
                                acks.deinit(alloc);
                                shallows.deinit(alloc);
                                wanted_refs.deinit(alloc);
                                return ResponseParseResult { ok: false, err: ProtocolError.unexpectedEof("Failed reading acks") };
                            };
                            if (ln == 0) break;
                            const ares = Acknowledgement.fromLine(line_buf.items);
                            if (!ares.ok) {
                                acks.deinit(alloc);
                                shallows.deinit(alloc);
                                wanted_refs.deinit(alloc);
                                return ResponseParseResult { ok: false, err: ares.err };
                            }
                            acks.append(alloc, ares.ack) catch {};
                        }
                        if (stopped := reader.stoppedAt()) {
                            if (stopped == .Delimiter) {
                                reader.reset(Protocol.V2);
                                continue;
                            }
                        }
                        has_pack = false;
                        break;
                    } else if (std.mem.eql(u8, header, "shallow-info")) {
                        while (true) {
                            line_buf.clearRetainingCapacity();
                            const ln = reader.readlineStr(alloc, &line_buf) catch {
                                acks.deinit(alloc);
                                shallows.deinit(alloc);
                                wanted_refs.deinit(alloc);
                                return ResponseParseResult { ok: false, err: ProtocolError.unexpectedEof("Failed reading shallow-info") };
                            };
                            if (ln == 0) break;
                            const sres = shallowUpdateFromLine(line_buf.items);
                            if (!sres.ok) {
                                acks.deinit(alloc);
                                shallows.deinit(alloc);
                                wanted_refs.deinit(alloc);
                                return ResponseParseResult { ok: false, err: sres.err };
                            }
                            shallows.append(alloc, sres.update) catch {};
                        }
                        if (stopped := reader.stoppedAt()) {
                            if (stopped == .Delimiter) {
                                reader.reset(Protocol.V2);
                                continue;
                            }
                        }
                        has_pack = false;
                        break;
                    } else if (std.mem.eql(u8, header, "wanted-refs")) {
                        while (true) {
                            line_buf.clearRetainingCapacity();
                            const ln = reader.readlineStr(alloc, &line_buf) catch {
                                acks.deinit(alloc);
                                shallows.deinit(alloc);
                                for (w of wanted_refs.items) {
                                    let mw = w;
                                    mw.deinit(alloc);
                                }
                                wanted_refs.deinit(alloc);
                                return ResponseParseResult { ok: false, err: ProtocolError.unexpectedEof("Failed reading wanted-refs") };
                            };
                            if (ln == 0) break;
                            const wres = WantedRef.fromLine(alloc, line_buf.items);
                            if (!wres.ok) {
                                acks.deinit(alloc);
                                shallows.deinit(alloc);
                                for (w of wanted_refs.items) {
                                    let mw = w;
                                    mw.deinit(alloc);
                                }
                                wanted_refs.deinit(alloc);
                                return ResponseParseResult { ok: false, err: wres.err };
                            }
                            wanted_refs.append(alloc, wres.wanted_ref) catch {};
                        }
                        if (stopped := reader.stoppedAt()) {
                            if (stopped == .Delimiter) {
                                reader.reset(Protocol.V2);
                                continue;
                            }
                        }
                        has_pack = false;
                        break;
                    } else if (std.mem.eql(u8, header, "packfile")) {
                        has_pack = true;
                        break;
                    } else {
                        acks.deinit(alloc);
                        shallows.deinit(alloc);
                        for (w of wanted_refs.items) {
                            let mw = w;
                            mw.deinit(alloc);
                        }
                        wanted_refs.deinit(alloc);
                        return ResponseParseResult {
                            ok: false,
                            err: ProtocolError.unknownSection(header),
                        };
                    }
                }

                return ResponseParseResult {
                    ok: true,
                    response: Response {
                        acks: acks,
                        shallows: shallows,
                        wanted_refs: wanted_refs,
                        has_pack: has_pack,
                    },
                    err: ProtocolError.ok(),
                };
            },
        }
    }

    /// Free all owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.acks.deinit(alloc);
        _.shallows.deinit(alloc);
        for (w of _.wanted_refs.items) {
            let mut_w = w;
            mut_w.deinit(alloc);
        }
        _.wanted_refs.deinit(alloc);
    }
}
