// Git protocol V1/V2 handshake, reference advertisement parsing (V1 & V2), and Handshake outcome.
// Ported from `crates.io/gix-protocol@0.69.0`
// (`src/handshake/mod.rs`, `src/handshake/function.rs`,
//  `src/handshake/refs/mod.rs`, `src/handshake/refs/shared.rs`,
//  `src/handshake/refs/blocking_io.rs`, `src/handshake/refs/async_io.rs`).

const std = @import("std");
import { ObjectId } from "gix-hash";
import { Update as ShallowUpdate } from "gix-shallow";
import {
    Protocol,
    Service,
    ExtraParam,
    Capabilities,
    ExtendedPacketReader,
    GitConnection,
    isProtocolVersionSupported,
} from "gix-transport";
import { ProtocolError, ProtocolUnitResult } from "./error.cp";

/// Discriminant for a remote Git reference advertised during handshake or `ls-refs`.
pub enum RefKind {
    /// Annotated tag pointing to `tag` and peeled `object`.
    Peeled,
    /// Direct ref pointing to `object`.
    Direct,
    /// Symbolic ref pointing to `target` ref name and ultimately `object` (plus optional `tag`).
    Symbolic,
    /// Unborn symbolic ref (e.g. `HEAD` -> `refs/heads/main` in an empty repo).
    Unborn,
}

/// Unpacked `(full_ref_name, target_id, peeled_id)` tuple for refspec matching.
pub struct UnpackedRef {
    pub full_ref_name: []const u8;
    pub target: ObjectId?;
    pub peeled: ObjectId?;
}

/// A Git reference as returned by a Git server before sending a pack (`handshake::Ref`).
pub struct Ref {
    pub kind: RefKind = RefKind.Direct;
    pub full_ref_name: []u8 = &.{};
    pub target: ([]u8)? = null;
    pub tag: ObjectId? = null;
    pub object: ObjectId? = null;

    /// Construct a `Peeled` reference.
    pub static fn peeled(alloc: std.mem.Allocator, full_ref_name: []const u8, tag: ObjectId, object: ObjectId): Ref? {
        const name_copy = alloc.dupe(u8, full_ref_name) catch return null;
        return Ref {
            kind: RefKind.Peeled,
            full_ref_name: name_copy,
            target: null,
            tag: tag,
            object: object,
        };
    }

    /// Construct a `Direct` reference.
    pub static fn direct(alloc: std.mem.Allocator, full_ref_name: []const u8, object: ObjectId): Ref? {
        const name_copy = alloc.dupe(u8, full_ref_name) catch return null;
        return Ref {
            kind: RefKind.Direct,
            full_ref_name: name_copy,
            target: null,
            tag: null,
            object: object,
        };
    }

    /// Construct a `Symbolic` reference.
    pub static fn symbolic(
        alloc: std.mem.Allocator,
        full_ref_name: []const u8,
        target: []const u8,
        tag: ObjectId?,
        object: ObjectId,
    ): Ref? {
        const name_copy = alloc.dupe(u8, full_ref_name) catch return null;
        const target_copy = alloc.dupe(u8, target) catch {
            alloc.free(name_copy);
            return null;
        };
        return Ref {
            kind: RefKind.Symbolic,
            full_ref_name: name_copy,
            target: target_copy,
            tag: tag,
            object: object,
        };
    }

    /// Construct an `Unborn` reference.
    pub static fn unborn(alloc: std.mem.Allocator, full_ref_name: []const u8, target: []const u8): Ref? {
        const name_copy = alloc.dupe(u8, full_ref_name) catch return null;
        const target_copy = alloc.dupe(u8, target) catch {
            alloc.free(name_copy);
            return null;
        };
        return Ref {
            kind: RefKind.Unborn,
            full_ref_name: name_copy,
            target: target_copy,
            tag: null,
            object: null,
        };
    }

    /// Unpack into `(full_ref_name, direct_or_tag_id, peeled_object_id)` matching `Ref::unpack()`.
    pub fn unpack(): UnpackedRef {
        return switch (_.kind) {
            .Direct => UnpackedRef {
                full_ref_name: _.full_ref_name,
                target: _.object,
                peeled: null,
            },
            .Peeled => UnpackedRef {
                full_ref_name: _.full_ref_name,
                target: _.tag,
                peeled: _.object,
            },
            .Symbolic => if (_.tag != null)
                UnpackedRef {
                    full_ref_name: _.full_ref_name,
                    target: _.tag,
                    peeled: _.object,
                }
            else
                UnpackedRef {
                    full_ref_name: _.full_ref_name,
                    target: _.object,
                    peeled: null,
                },
            .Unborn => UnpackedRef {
                full_ref_name: _.full_ref_name,
                target: null,
                peeled: null,
            },
        };
    }

    /// Return the direct target object ID (or tag ID if peeled), or `null` for `Unborn`.
    pub fn targetId(): ObjectId? {
        return _.unpack().target;
    }

    /// Return the peeled object ID if present, otherwise the direct object ID.
    pub fn peeledId(): ObjectId? {
        const u = _.unpack();
        return u.peeled ?? u.target;
    }

    /// Return the symbolic target ref name if this is `Symbolic` or `Unborn`.
    pub fn symbolicTarget(): ([]const u8)? {
        if (t := _.target) return t;
        return null;
    }

    /// Deep-clone this `Ref`.
    pub fn clone(alloc: std.mem.Allocator): Ref? {
        const name_copy = alloc.dupe(u8, _.full_ref_name) catch return null;
        let target_copy: ([]u8)? = null;
        if (t := _.target) {
            target_copy = alloc.dupe(u8, t) catch {
                alloc.free(name_copy);
                return null;
            };
        }
        return Ref {
            kind: _.kind,
            full_ref_name: name_copy,
            target: target_copy,
            tag: _.tag,
            object: _.object,
        };
    }

    /// Check structural equality with another `Ref`.
    pub fn eql(other: Ref): bool {
        if (_.kind != other.kind) return false;
        if (!std.mem.eql(u8, _.full_ref_name, other.full_ref_name)) return false;
        if (ta := _.target) {
            if (tb := other.target) {
                if (!std.mem.eql(u8, ta, tb)) return false;
            } else return false;
        } else if (other.target != null) return false;

        if (ga := _.tag) {
            if (gb := other.tag) {
                if (!ga.eql(gb)) return false;
            } else return false;
        } else if (other.tag != null) return false;

        if (oa := _.object) {
            if (ob := other.object) {
                if (!oa.eql(ob)) return false;
            } else return false;
        } else if (other.object != null) return false;

        return true;
    }

    /// Free owned strings.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.full_ref_name.len > 0) {
            alloc.free(_.full_ref_name);
            _.full_ref_name = &.{};
        }
        if (t := _.target) {
            alloc.free(t);
            _.target = null;
        }
    }
}

/// Internal ref representation used while resolving V1 `symref=` capabilities against ref lines.
pub enum InternalRefKind {
    Peeled,
    Direct,
    Symbolic,
    SymbolicForLookup,
}

/// Intermediate ref entry during V1 ref advertisement parsing.
pub struct InternalRef {
    pub kind: InternalRefKind = InternalRefKind.Direct;
    pub path: []u8 = &.{};
    pub target: ([]u8)? = null;
    pub tag: ObjectId? = null;
    pub object: ObjectId? = null;

    /// Convert a resolved `InternalRef` into a public `Ref` (transfers ownership of slices).
    pub fn intoRef(*_): Ref {
        const path = _.path;
        const target = _.target;
        _.path = &.{};
        _.target = null;

        return switch (_.kind) {
            .Peeled => Ref {
                kind: RefKind.Peeled,
                full_ref_name: path,
                target: null,
                tag: _.tag,
                object: _.object,
            },
            .Direct => Ref {
                kind: RefKind.Direct,
                full_ref_name: path,
                target: null,
                tag: null,
                object: _.object,
            },
            .Symbolic => if (t := target)
                Ref {
                    kind: RefKind.Symbolic,
                    full_ref_name: path,
                    target: t,
                    tag: _.tag,
                    object: _.object,
                }
            else if (g := _.tag)
                Ref {
                    kind: RefKind.Peeled,
                    full_ref_name: path,
                    target: null,
                    tag: g,
                    object: _.object,
                }
            else
                Ref {
                    kind: RefKind.Direct,
                    full_ref_name: path,
                    target: null,
                    tag: null,
                    object: _.object,
                },
            .SymbolicForLookup => Ref {
                kind: RefKind.Unborn,
                full_ref_name: path,
                target: target,
                tag: null,
                object: null,
            },
        };
    }

    /// Free owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.path.len > 0) {
            alloc.free(_.path);
            _.path = &.{};
        }
        if (t := _.target) {
            alloc.free(t);
            _.target = null;
        }
    }
}

/// Result of extracting `symref=<NAME>:<target>` entries from V1 capabilities.
pub struct SymrefLookupResult {
    pub ok: bool = false;
    pub refs: std.ArrayListUnmanaged(InternalRef) = std.ArrayListUnmanaged(InternalRef).empty;
    pub err: ProtocolError = ProtocolError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (item of _.refs.items) {
            let mut_item = item;
            mut_item.deinit(alloc);
        }
        _.refs.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Extract `SymbolicForLookup` entries from V1 `symref=<NAME>:<target>` capabilities.
/// Treats target `"(null)"` as unreachable (`target = null`).
/// Mirrors `handshake::refs::shared::from_capabilities`.
pub fn symrefsFromCapabilities(alloc: std.mem.Allocator, capabilities: Capabilities): SymrefLookupResult {
    let out = std.ArrayListUnmanaged(InternalRef).empty;
    let it = capabilities.iter();
    while (cap := it.next()) {
        if (!std.mem.eql(u8, cap.name(), "symref")) continue;
        const symref = cap.value() ?? continue;
        const colon_opt = std.mem.indexOfScalar(u8, symref, ':');
        if (colon_opt == null) {
            for (item of out.items) {
                let mut_item = item;
                mut_item.deinit(alloc);
            }
            out.deinit(alloc);
            return SymrefLookupResult {
                ok: false,
                err: ProtocolError.corruption("A symref capability must look like <NAME>:<target>", symref),
            };
        }
        const colon = colon_opt.?;
        const left = symref[0..colon];
        const right = symref[colon + 1 ..];
        if (left.len == 0 || right.len == 0) {
            for (item of out.items) {
                let mut_item = item;
                mut_item.deinit(alloc);
            }
            out.deinit(alloc);
            return SymrefLookupResult {
                ok: false,
                err: ProtocolError.corruption("A symref capability must have non-empty name and target", symref),
            };
        }

        const path_copy = alloc.dupe(u8, left) catch {
            out.deinit(alloc);
            return SymrefLookupResult { ok: false, err: ProtocolError.outOfMemory() };
        };
        let target_copy: ([]u8)? = null;
        if (!std.mem.eql(u8, right, "(null)")) {
            target_copy = alloc.dupe(u8, right) catch {
                alloc.free(path_copy);
                out.deinit(alloc);
                return SymrefLookupResult { ok: false, err: ProtocolError.outOfMemory() };
            };
        }

        out.append(alloc, InternalRef {
            kind: InternalRefKind.SymbolicForLookup,
            path: path_copy,
            target: target_copy,
            tag: null,
            object: null,
        }) catch {
            alloc.free(path_copy);
            if (tc := target_copy) alloc.free(tc);
            out.deinit(alloc);
            return SymrefLookupResult { ok: false, err: ProtocolError.outOfMemory() };
        };
    }

    return SymrefLookupResult {
        ok: true,
        refs: out,
        err: ProtocolError.ok(),
    };
}

/// Return `true` if every byte in `bytes` is `'0'`.
fn isAllZeroHex(bytes: []const u8): bool {
    if (bytes.len == 0) return false;
    for (b of bytes) {
        if (b != '0') return false;
    }
    return true;
}

/// Parse a single V1 ref advertisement line (`<hex-hash> <path>` or `shallow <hex-hash>`),
/// updating `out_refs` and `out_shallow`.
/// Mirrors `handshake::refs::shared::parse_v1`.
pub fn parseV1RefLine(
    alloc: std.mem.Allocator,
    num_initial_out_refs: usize,
    out_refs: *std.ArrayListUnmanaged(InternalRef),
    out_shallow: *std.ArrayListUnmanaged(ShallowUpdate),
    line: []const u8,
): ProtocolUnitResult {
    const trimmed = std.mem.trimRight(u8, line, " \t\r\n");
    const sp_opt = std.mem.indexOfScalar(u8, trimmed, ' ');
    if (sp_opt == null) {
        return ProtocolUnitResult.fail(ProtocolError.corruption(
            "A V1 ref line should be '<hex-hash> <path>'",
            trimmed,
        ));
    }
    const sp = sp_opt.?;
    const hex_hash = trimmed[0..sp];
    const path = trimmed[sp + 1 ..];
    if (path.len == 0) {
        return ProtocolUnitResult.fail(ProtocolError.corruption(
            "A V1 ref line should have a non-empty path",
            trimmed,
        ));
    }

    // Check for peeled tag suffix `^{}`
    if (std.mem.endsWith(u8, path, "^{}")) {
        const stripped = path[0 .. path.len - 3];
        if (isAllZeroHex(hex_hash) && std.mem.eql(u8, stripped, "capabilities")) {
            // Special dummy ref used by empty repositories to advertise V1 capabilities.
            return ProtocolUnitResult.success();
        }
        if (out_refs.items.len == 0) {
            return ProtocolUnitResult.fail(ProtocolError.corruption(
                "Expecting peeled refs to be preceded by direct refs",
                trimmed,
            ));
        }
        let prev = out_refs.pop().?;
        if (prev.kind != .Direct || !std.mem.eql(u8, prev.path, stripped)) {
            prev.deinit(alloc);
            return ProtocolUnitResult.fail(ProtocolError.corruption(
                "Expecting peeled refs to have the same base path as the previous, unpeeled one",
                trimmed,
            ));
        }
        const peeled_dec = ObjectId.fromHex(hex_hash);
        if (!peeled_dec.ok) {
            prev.deinit(alloc);
            return ProtocolUnitResult.fail(ProtocolError.invalidObjectId("Could not decode peeled object ID"));
        }
        const prev_path = prev.path;
        const prev_tag = prev.object;
        out_refs.append(alloc, InternalRef {
            kind: InternalRefKind.Peeled,
            path: prev_path,
            target: null,
            tag: prev_tag,
            object: peeled_dec.value,
        }) catch {
            alloc.free(prev_path);
            return ProtocolUnitResult.fail(ProtocolError.outOfMemory());
        };
        return ProtocolUnitResult.success();
    }

    // Check for `shallow <oid>` or normal `<oid> <path>`
    const id_dec = ObjectId.fromHex(hex_hash);
    if (!id_dec.ok) {
        if (std.mem.eql(u8, hex_hash, "shallow")) {
            const sh_dec = ObjectId.fromHex(path);
            if (!sh_dec.ok) {
                return ProtocolUnitResult.fail(ProtocolError.invalidObjectId("Could not decode shallow object ID"));
            }
            out_shallow.append(alloc, ShallowUpdate.shallow(sh_dec.value)) catch {
                return ProtocolUnitResult.fail(ProtocolError.outOfMemory());
            };
            return ProtocolUnitResult.success();
        }
        return ProtocolUnitResult.fail(ProtocolError.invalidObjectId("Could not decode object ID"));
    }

    const limit = if (num_initial_out_refs < out_refs.items.len) num_initial_out_refs else out_refs.items.len;
    let found_idx: usize? = null;
    let i: usize = 0;
    while (i < limit) {
        if (out_refs.items[i].kind == .SymbolicForLookup && std.mem.eql(u8, out_refs.items[i].path, path)) {
            found_idx = i;
            break;
        }
        i += 1;
    }

    if (idx := found_idx) {
        let lookup = out_refs.swapRemove(idx);
        const path_copy = lookup.path;
        const target_copy = lookup.target;
        out_refs.append(alloc, InternalRef {
            kind: InternalRefKind.Symbolic,
            path: path_copy,
            target: target_copy,
            tag: null,
            object: id_dec.value,
        }) catch {
            alloc.free(path_copy);
            if (tc := target_copy) alloc.free(tc);
            return ProtocolUnitResult.fail(ProtocolError.outOfMemory());
        };
        return ProtocolUnitResult.success();
    }

    const path_copy = alloc.dupe(u8, path) catch {
        return ProtocolUnitResult.fail(ProtocolError.outOfMemory());
    };
    out_refs.append(alloc, InternalRef {
        kind: InternalRefKind.Direct,
        path: path_copy,
        target: null,
        tag: null,
        object: id_dec.value,
    }) catch {
        alloc.free(path_copy);
        return ProtocolUnitResult.fail(ProtocolError.outOfMemory());
    };
    return ProtocolUnitResult.success();
}

/// Result of parsing a single V2 `ls-refs` response line.
pub struct ParseV2RefResult {
    pub ok: bool = false;
    pub ref_item: Ref = Ref {},
    pub err: ProtocolError = ProtocolError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.ref_item.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Parse a single V2 `ls-refs` line: `<hex-hash|unborn> <path>[ (peeled|symref-target):<value>]*`.
/// Mirrors `handshake::refs::shared::parse_v2`.
pub fn parseV2RefLine(alloc: std.mem.Allocator, line: []const u8): ParseV2RefResult {
    const trimmed = std.mem.trimRight(u8, line, " \t\r\n");
    let it = std.mem.splitScalar(u8, trimmed, ' ');

    const hex_hash = it.next() ?? {
        return ParseV2RefResult {
            ok: false,
            err: ProtocolError.corruption("A V2 ref line should be '<hex-hash> <path> [attrs]'", trimmed),
        };
    };
    const path = it.next() ?? {
        return ParseV2RefResult {
            ok: false,
            err: ProtocolError.corruption("A V2 ref line should be '<hex-hash> <path> [attrs]'", trimmed),
        };
    };
    if (path.len == 0) {
        return ParseV2RefResult {
            ok: false,
            err: ProtocolError.corruption("A V2 ref line has an empty path", trimmed),
        };
    }

    let id: ObjectId? = null;
    if (!std.mem.eql(u8, hex_hash, "unborn")) {
        const decoded = ObjectId.fromHex(hex_hash);
        if (!decoded.ok) {
            return ParseV2RefResult {
                ok: false,
                err: ProtocolError.invalidObjectId("Could not decode object ID"),
            };
        }
        id = decoded.value;
    }

    let symref_target: ([]const u8)? = null;
    let peeled: ObjectId? = null;
    let attr_count: usize = 0;

    while (attr := it.next()) {
        attr_count += 1;
        if (attr_count > 2) {
            return ParseV2RefResult {
                ok: false,
                err: ProtocolError.corruption("Too many attributes in V2 ref line", trimmed),
            };
        }
        const colon_opt = std.mem.indexOfScalar(u8, attr, ':');
        if (colon_opt == null) {
            return ParseV2RefResult {
                ok: false,
                err: ProtocolError.corruption("V2 ref attribute must have '<key>:<value>' format", attr),
            };
        }
        const colon = colon_opt.?;
        const attr_name = attr[0..colon];
        const attr_val = attr[colon + 1 ..];
        if (attr_val.len == 0) {
            return ParseV2RefResult {
                ok: false,
                err: ProtocolError.corruption("V2 ref attribute value must not be empty", attr),
            };
        }
        if (std.mem.eql(u8, attr_name, "peeled")) {
            const pdec = ObjectId.fromHex(attr_val);
            if (!pdec.ok) {
                return ParseV2RefResult {
                    ok: false,
                    err: ProtocolError.invalidObjectId("Could not decode peeled object ID"),
                };
            }
            peeled = pdec.value;
        } else if (std.mem.eql(u8, attr_name, "symref-target")) {
            symref_target = attr_val;
        } else {
            return ParseV2RefResult {
                ok: false,
                err: ProtocolError.corruption("Unknown ref attribute in V2 ref line", attr_name),
            };
        }
    }

    if (target_name := symref_target) {
        if (std.mem.eql(u8, target_name, "(null)")) {
            const oid = id ?? {
                return ParseV2RefResult {
                    ok: false,
                    err: ProtocolError.corruption("got 'unborn' while (null) was a symref target", trimmed),
                };
            };
            if (p := peeled) {
                const r = Ref.peeled(alloc, path, oid, p) ?? {
                    return ParseV2RefResult { ok: false, err: ProtocolError.outOfMemory() };
                };
                return ParseV2RefResult { ok: true, ref_item: r, err: ProtocolError.ok() };
            }
            const r = Ref.direct(alloc, path, oid) ?? {
                return ParseV2RefResult { ok: false, err: ProtocolError.outOfMemory() };
            };
            return ParseV2RefResult { ok: true, ref_item: r, err: ProtocolError.ok() };
        }
        if (oid := id) {
            const tag_opt: ObjectId? = if (peeled != null) oid else null;
            const obj_id = peeled ?? oid;
            const r = Ref.symbolic(alloc, path, target_name, tag_opt, obj_id) ?? {
                return ParseV2RefResult { ok: false, err: ProtocolError.outOfMemory() };
            };
            return ParseV2RefResult { ok: true, ref_item: r, err: ProtocolError.ok() };
        }
        const r = Ref.unborn(alloc, path, target_name) ?? {
            return ParseV2RefResult { ok: false, err: ProtocolError.outOfMemory() };
        };
        return ParseV2RefResult { ok: true, ref_item: r, err: ProtocolError.ok() };
    }

    if (p := peeled) {
        const oid = id ?? {
            return ParseV2RefResult {
                ok: false,
                err: ProtocolError.corruption("got 'unborn' as tag target", trimmed),
            };
        };
        const r = Ref.peeled(alloc, path, oid, p) ?? {
            return ParseV2RefResult { ok: false, err: ProtocolError.outOfMemory() };
        };
        return ParseV2RefResult { ok: true, ref_item: r, err: ProtocolError.ok() };
    }

    const oid = id ?? {
        return ParseV2RefResult {
            ok: false,
            err: ProtocolError.corruption("got 'unborn' as object name of direct reference", trimmed),
        };
    };
    const r = Ref.direct(alloc, path, oid) ?? {
        return ParseV2RefResult { ok: false, err: ProtocolError.outOfMemory() };
    };
    return ParseV2RefResult { ok: true, ref_item: r, err: ProtocolError.ok() };
}

/// Result of reading all V1 refs + shallow updates from a packet-line stream.
pub struct V1RefsResult {
    pub ok: bool = false;
    pub refs: std.ArrayListUnmanaged(Ref) = std.ArrayListUnmanaged(Ref).empty;
    pub shallow_updates: std.ArrayListUnmanaged(ShallowUpdate) = std.ArrayListUnmanaged(ShallowUpdate).empty;
    pub err: ProtocolError = ProtocolError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (item of _.refs.items) {
            let mut_item = item;
            mut_item.deinit(alloc);
        }
        _.refs.deinit(alloc);
        _.shallow_updates.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Read all Protocol V1 advertised references and shallow boundaries from `reader`.
/// Mirrors `handshake::refs::blocking_io::from_v1_refs_received_as_part_of_handshake_and_capabilities`.
pub fn fromV1Refs(
    comptime R: type,
    alloc: std.mem.Allocator,
    reader: *ExtendedPacketReader(R),
    capabilities: Capabilities,
): V1RefsResult {
    let sym_res = symrefsFromCapabilities(alloc, capabilities);
    if (!sym_res.ok) {
        return V1RefsResult { ok: false, err: sym_res.err };
    }
    let internal = sym_res.refs;
    const num_initial = internal.items.len;
    let shallows = std.ArrayListUnmanaged(ShallowUpdate).empty;

    let line_buf = std.ArrayListUnmanaged(u8).empty;
    defer line_buf.deinit(alloc);

    while (true) {
        line_buf.clearRetainingCapacity();
        const n = reader.readlineStr(alloc, &line_buf) catch |e| {
            for (item of internal.items) {
                let mut_item = item;
                mut_item.deinit(alloc);
            }
            internal.deinit(alloc);
            shallows.deinit(alloc);
            return V1RefsResult {
                ok: false,
                err: ProtocolError.corruption("Failed to read V1 ref line", @errorName(e)),
            };
        };
        if (n == 0) break;
        const parsed = parseV1RefLine(alloc, num_initial, &internal, &shallows, line_buf.items);
        if (!parsed.ok) {
            for (item of internal.items) {
                let mut_item = item;
                mut_item.deinit(alloc);
            }
            internal.deinit(alloc);
            shallows.deinit(alloc);
            return V1RefsResult { ok: false, err: parsed.err };
        }
    }

    let out_refs = std.ArrayListUnmanaged(Ref).empty;
    for (item of internal.items) {
        let mut_item = item;
        if (mut_item.kind == .SymbolicForLookup) {
            mut_item.deinit(alloc);
            continue;
        }
        const converted = mut_item.intoRef();
        out_refs.append(alloc, converted) catch {
            let mut_c = converted;
            mut_c.deinit(alloc);
        };
    }
    internal.deinit(alloc);

    return V1RefsResult {
        ok: true,
        refs: out_refs,
        shallow_updates: shallows,
        err: ProtocolError.ok(),
    };
}

/// Result of reading all V2 `ls-refs` references from a packet-line stream.
pub struct V2RefsResult {
    pub ok: bool = false;
    pub refs: std.ArrayListUnmanaged(Ref) = std.ArrayListUnmanaged(Ref).empty;
    pub err: ProtocolError = ProtocolError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (item of _.refs.items) {
            let mut_item = item;
            mut_item.deinit(alloc);
        }
        _.refs.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Read all Protocol V2 `ls-refs` references from `reader`.
/// Mirrors `handshake::refs::blocking_io::from_v2_refs`.
pub fn fromV2Refs(
    comptime R: type,
    alloc: std.mem.Allocator,
    reader: *ExtendedPacketReader(R),
): V2RefsResult {
    let out_refs = std.ArrayListUnmanaged(Ref).empty;
    let line_buf = std.ArrayListUnmanaged(u8).empty;
    defer line_buf.deinit(alloc);

    while (true) {
        line_buf.clearRetainingCapacity();
        const n = reader.readlineStr(alloc, &line_buf) catch |e| {
            for (item of out_refs.items) {
                let mut_item = item;
                mut_item.deinit(alloc);
            }
            out_refs.deinit(alloc);
            return V2RefsResult {
                ok: false,
                err: ProtocolError.corruption("Failed to read V2 ref line", @errorName(e)),
            };
        };
        if (n == 0) break;
        const parsed = parseV2RefLine(alloc, line_buf.items);
        if (!parsed.ok) {
            for (item of out_refs.items) {
                let mut_item = item;
                mut_item.deinit(alloc);
            }
            out_refs.deinit(alloc);
            return V2RefsResult { ok: false, err: parsed.err };
        }
        out_refs.append(alloc, parsed.ref_item) catch {
            let mut_r = parsed.ref_item;
            mut_r.deinit(alloc);
            for (item of out_refs.items) {
                let mut_item = item;
                mut_item.deinit(alloc);
            }
            out_refs.deinit(alloc);
            return V2RefsResult { ok: false, err: ProtocolError.outOfMemory() };
        };
    }

    return V2RefsResult {
        ok: true,
        refs: out_refs,
        err: ProtocolError.ok(),
    };
}

/// The result of a Git protocol handshake (`gix_protocol::Handshake`).
pub struct Handshake {
    /// The protocol version actually negotiated with the server.
    pub server_protocol_version: Protocol = Protocol.V2;
    /// References reported during Protocol V0/V1 handshake, or `null` for V2.
    pub refs: std.ArrayListUnmanaged(Ref)? = null;
    /// Shallow updates reported during Protocol V1 handshake, if any.
    pub v1_shallow_updates: std.ArrayListUnmanaged(ShallowUpdate)? = null;
    /// Capabilities advertised by the server.
    pub capabilities: Capabilities = Capabilities {};

    /// Free all owned memory.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (r_list := &_.refs) {
            if (list := r_list.*) {
                let mut_list = list;
                for (item of mut_list.items) {
                    let mut_item = item;
                    mut_item.deinit(alloc);
                }
                mut_list.deinit(alloc);
            }
            _.refs = null;
        }
        if (s_list := &_.v1_shallow_updates) {
            if (list := s_list.*) {
                let mut_list = list;
                mut_list.deinit(alloc);
            }
            _.v1_shallow_updates = null;
        }
        _.capabilities.deinit(alloc);
    }
}

/// Result of `performHandshake`.
pub struct HandshakeResult {
    pub ok: bool = false;
    pub handshake: Handshake = Handshake {},
    pub err: ProtocolError = ProtocolError {};

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.handshake.deinit(alloc);
        _.err.deinit(alloc);
    }
}

/// Perform a Git protocol handshake on a `GitConnection(R, W)`, validating protocol version
/// compatibility and reading V1 refs if Protocol V0/V1 was negotiated.
/// Mirrors `gix_protocol::handshake()`.
pub fn performHandshake(
    comptime R: type,
    comptime W: type,
    alloc: std.mem.Allocator,
    conn: *GitConnection(R, W),
    service: Service,
    extra_parameters: []const ExtraParam,
    supported_versions: []const Protocol,
): HandshakeResult {
    let hs = conn.handshake(service, extra_parameters);
    if (!hs.ok) {
        const perr = ProtocolError.fromTransport(hs.err);
        hs.err.deinit(alloc);
        return HandshakeResult { ok: false, err: perr };
    }

    if (!isProtocolVersionSupported(supported_versions, hs.response.actual_protocol)) {
        hs.response.deinit(alloc);
        return HandshakeResult {
            ok: false,
            err: ProtocolError.unsupported("Server protocol version is not in supported_protocol_versions", hs.response.actual_protocol.asStr()),
        };
    }

    let refs_opt: std.ArrayListUnmanaged(Ref)? = null;
    let shallow_opt: std.ArrayListUnmanaged(ShallowUpdate)? = null;

    if (ref_reader := &hs.response.refs) {
        if (reader_val := ref_reader.*) {
            let mut_reader = reader_val;
            const v1_res = fromV1Refs(R, alloc, &mut_reader, hs.response.capabilities);
            if (!v1_res.ok) {
                hs.response.deinit(alloc);
                return HandshakeResult { ok: false, err: v1_res.err };
            }
            refs_opt = v1_res.refs;
            if (v1_res.shallow_updates.items.len > 0) {
                shallow_opt = v1_res.shallow_updates;
            } else {
                let mut_sh = v1_res.shallow_updates;
                mut_sh.deinit(alloc);
            }
        }
    }

    return HandshakeResult {
        ok: true,
        handshake: Handshake {
            server_protocol_version: hs.response.actual_protocol,
            refs: refs_opt,
            v1_shallow_updates: shallow_opt,
            capabilities: hs.response.capabilities,
        },
        err: ProtocolError.ok(),
    };
}
