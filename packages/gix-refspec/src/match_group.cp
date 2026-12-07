// Refspec `MatchGroup`, `Matcher`, `Needle`, `Mapping`, and outcome validation.
// 1:1 port of `gix-refspec/src/match_group/{mod.rs,types.rs,util.rs,validate.rs}`.

import { Vec } from "cap:collections";
import {
    ByteBuf,
    Operation,
    Mode,
    appendBytes,
    cloneBytes,
    bytesEq,
    bytesStartsWith,
    bytesEndsWith,
    findByte,
    isFullObjectHash,
    isNullObjectHash,
} from "./types.cp";
import {
    RefSpec,
    RefSpecRef,
    matchesPartialName,
} from "./spec.cp";

/// An item to match against a `MatchGroup` (`gix_refspec::match_group::Item`).
pub struct Item {
    /// The full name of the reference, like `refs/heads/main`.
    pub full_ref_name: []const u8;
    /// Optional hex object ID that `full_ref_name` points to (`null` for unborn/name-only).
    pub target: ([]const u8)?;
    /// Optional hex object ID an annotated tag points to.
    pub object: ([]const u8)?;

    pub static fn create(full_ref_name: []const u8, target: ([]const u8)?, object: ([]const u8)?): Item {
        return Item {
            full_ref_name: full_ref_name,
            target: target,
            object: object,
        };
    }

    pub static fn fromName(full_ref_name: []const u8): Item {
        return Item {
            full_ref_name: full_ref_name,
            target: null,
            object: null,
        };
    }
}

/// Discriminant for `SourceRef` (`gix_refspec::match_group::SourceRef`).
pub enum SourceKind {
    /// A reference name (full or reverse-mapped spelling).
    FullName,
    /// A hexadecimal Git object ID requested directly from the remote.
    ObjectId,
}

/// The source (or left-hand) side of a mapping (`gix_refspec::match_group::SourceRef`).
pub struct SourceRef {
    pub kind: SourceKind;
    pub value: Vec<u8>;

    pub static fn fullName(name: []const u8): SourceRef {
        return SourceRef {
            kind: SourceKind.FullName,
            value: cloneBytes(name),
        };
    }

    pub static fn objectId(oidHex: []const u8): SourceRef {
        return SourceRef {
            kind: SourceKind.ObjectId,
            value: cloneBytes(oidHex),
        };
    }

    pub fn asSlice(): []const u8 {
        return _.value.asSlice();
    }

    pub fn clone(): SourceRef {
        return SourceRef {
            kind: _.kind,
            value: cloneBytes(_.value.asSlice()),
        };
    }

    pub fn eq(other: SourceRef): bool {
        return _.kind == other.kind && bytesEq(_.value.asSlice(), other.value.asSlice());
    }

    pub fn deinit(*_) {
        _.value.deinit();
    }
}

/// A mapping from a remote ref to a local ref for fetches, or local to remote for pushes
/// (`gix_refspec::match_group::Mapping`).
pub struct Mapping {
    /// Index into the initial `items` slice that matched, or `null` for direct object ID specs.
    pub item_index: usize?;
    /// Left-hand side source (remote ref / object ID for fetch, local ref for push).
    pub lhs: SourceRef;
    /// Whether an explicit right-hand destination exists.
    pub has_rhs: bool;
    /// Right-hand destination bytes (active when `has_rhs == true`).
    pub rhs: Vec<u8>;
    /// Index of the matched refspec in `MatchGroup.specs`.
    pub spec_index: usize;

    pub fn rhsSlice(): ([]const u8)? {
        if (_.has_rhs) {
            return _.rhs.asSlice();
        }
        return null;
    }

    pub fn sameEndpoints(other: Mapping): bool {
        if (!_.lhs.eq(other.lhs)) {
            return false;
        }
        if (_.has_rhs != other.has_rhs) {
            return false;
        }
        if (_.has_rhs) {
            return bytesEq(_.rhs.asSlice(), other.rhs.asSlice());
        }
        return true;
    }

    pub fn clone(): Mapping {
        return Mapping {
            item_index: _.item_index,
            lhs: _.lhs.clone(),
            has_rhs: _.has_rhs,
            rhs: cloneBytes(_.rhs.asSlice()),
            spec_index: _.spec_index,
        };
    }

    pub fn deinit(*_) {
        _.lhs.deinit();
        _.rhs.deinit();
    }
}

/// Discriminant for internal `Needle`.
pub enum NeedleKind {
    FullName,
    PartialName,
    Glob,
    Object,
}

/// Compiled pattern/literal matcher needle (`match_group::util::Needle`).
pub struct Needle {
    pub kind: NeedleKind;
    pub name: []const u8;
    pub asterisk_pos: usize;

    pub static fn fromSlice(v: []const u8): Needle {
        const starOpt = findByte(v, '*');
        if (pos := starOpt) {
            return Needle {
                kind: NeedleKind.Glob,
                name: v,
                asterisk_pos: pos,
            };
        }
        if (bytesStartsWith(v, "refs/")) {
            return Needle {
                kind: NeedleKind.FullName,
                name: v,
                asterisk_pos: 0,
            };
        }
        if (isFullObjectHash(v)) {
            return Needle {
                kind: NeedleKind.Object,
                name: v,
                asterisk_pos: 0,
            };
        }
        return Needle {
            kind: NeedleKind.PartialName,
            name: v,
            asterisk_pos: 0,
        };
    }

    pub static fn literalOrGlob(v: []const u8): Needle {
        const starOpt = findByte(v, '*');
        if (pos := starOpt) {
            return Needle {
                kind: NeedleKind.Glob,
                name: v,
                asterisk_pos: pos,
            };
        }
        return Needle {
            kind: NeedleKind.FullName,
            name: v,
            asterisk_pos: 0,
        };
    }

    /// Render this needle into a destination/source byte string, substituting the captured
    /// glob slice `captured` when `has_capture == true`.
    pub fn toBStringReplace(has_capture: bool, captured: []const u8): Vec<u8> {
        let out: Vec<u8> = Vec.new();
        if (_.kind == NeedleKind.FullName) {
            appendBytes(&out, _.name);
            return out;
        }
        if (_.kind == NeedleKind.PartialName) {
            appendBytes(&out, "refs/");
            if (!bytesStartsWith(_.name, "tags/") && !bytesStartsWith(_.name, "remotes/")) {
                appendBytes(&out, "heads/");
            }
            appendBytes(&out, _.name);
            return out;
        }
        if (_.kind == NeedleKind.Glob) {
            appendBytes(&out, _.name[0.._.asterisk_pos]);
            if (has_capture) {
                appendBytes(&out, captured);
            }
            appendBytes(&out, _.name[(_.asterisk_pos + 1)..]);
            return out;
        }
        // NeedleKind.Object
        appendBytes(&out, "refs/heads/");
        appendBytes(&out, _.name);
        return out;
    }

    pub fn toBString(): Vec<u8> {
        return _.toBStringReplace(false, "");
    }
}

/// Internal match outcome for a single `Needle.matches(item)` test.
struct NeedleMatch {
    pub matched: bool;
    pub has_glob: bool;
    pub glob_start: usize;
    pub glob_end: usize;
}

fn matchNeedle(n: Needle, item: Item): NeedleMatch {
    if (n.kind == NeedleKind.FullName) {
        return NeedleMatch {
            matched: bytesEq(n.name, item.full_ref_name),
            has_glob: false,
            glob_start: 0,
            glob_end: 0,
        };
    }
    if (n.kind == NeedleKind.PartialName) {
        return NeedleMatch {
            matched: matchesPartialName(n.name, item.full_ref_name),
            has_glob: false,
            glob_start: 0,
            glob_end: 0,
        };
    }
    if (n.kind == NeedleKind.Glob) {
        if (item.full_ref_name.len < n.asterisk_pos) {
            return NeedleMatch { matched: false, has_glob: false, glob_start: 0, glob_end: 0 };
        }
        if (!bytesEq(item.full_ref_name[0..n.asterisk_pos], n.name[0..n.asterisk_pos])) {
            return NeedleMatch { matched: false, has_glob: false, glob_start: 0, glob_end: 0 };
        }
        const tail = n.name[(n.asterisk_pos + 1)..];
        if (item.full_ref_name.len < n.asterisk_pos + tail.len || !bytesEndsWith(item.full_ref_name, tail)) {
            return NeedleMatch { matched: false, has_glob: false, glob_start: 0, glob_end: 0 };
        }
        const endPos = item.full_ref_name.len - tail.len;
        return NeedleMatch {
            matched: true,
            has_glob: true,
            glob_start: n.asterisk_pos,
            glob_end: endPos,
        };
    }
    // NeedleKind.Object
    if (tgt := item.target) {
        if (!isNullObjectHash(tgt) && bytesEq(n.name, tgt)) {
            return NeedleMatch { matched: true, has_glob: false, glob_start: 0, glob_end: 0 };
        }
    }
    if (obj := item.object) {
        if (!isNullObjectHash(obj) && bytesEq(n.name, obj)) {
            return NeedleMatch { matched: true, has_glob: false, glob_start: 0, glob_end: 0 };
        }
    }
    return NeedleMatch { matched: false, has_glob: false, glob_start: 0, glob_end: 0 };
}

/// Result of `Matcher.matchesLhs` or `Matcher.matchesRhs`.
pub struct MatchStep {
    pub matched: bool;
    pub has_mapped: bool;
    pub mapped: Vec<u8>;

    pub fn deinit(*_) {
        _.mapped.deinit();
    }
}

/// Compiled refspec matcher (`gix_refspec::match_group::util::Matcher`).
pub struct Matcher {
    pub has_lhs: bool;
    pub lhs: Needle;
    pub has_rhs: bool;
    pub rhs: Needle;
    pub active: bool;

    /// Construct a forward matcher from a `RefSpecRef`.
    pub static fn fromSpec(v: RefSpecRef): Matcher {
        let hasLhs = false;
        let lhsNeedle = Needle.fromSlice("");
        if (s := v.src) {
            hasLhs = true;
            if (v.mode == Mode.Negative && findByte(s, '*') == null) {
                lhsNeedle = Needle {
                    kind: NeedleKind.FullName,
                    name: s,
                    asterisk_pos: 0,
                };
            } else {
                lhsNeedle = Needle.fromSlice(s);
            }
        }
        let hasRhs = false;
        let rhsNeedle = Needle.fromSlice("");
        if (d := v.dst) {
            hasRhs = true;
            rhsNeedle = Needle.fromSlice(d);
        }
        return Matcher {
            has_lhs: hasLhs,
            lhs: lhsNeedle,
            has_rhs: hasRhs,
            rhs: rhsNeedle,
            active: true,
        };
    }

    /// Construct a reverse matcher (literal or glob only) from a `RefSpecRef`.
    pub static fn forReverseMapping(v: RefSpecRef): Matcher {
        let hasLhs = false;
        let lhsNeedle = Needle.literalOrGlob("");
        if (s := v.src) {
            hasLhs = true;
            lhsNeedle = Needle.literalOrGlob(s);
        }
        let hasRhs = false;
        let rhsNeedle = Needle.literalOrGlob("");
        if (d := v.dst) {
            hasRhs = true;
            rhsNeedle = Needle.literalOrGlob(d);
        }
        return Matcher {
            has_lhs: hasLhs,
            lhs: lhsNeedle,
            has_rhs: hasRhs,
            rhs: rhsNeedle,
            active: true,
        };
    }

    /// Match `item` against the left-hand side and compute the mapped right-hand side if present.
    pub fn matchesLhs(item: Item): MatchStep {
        if (!_.has_lhs) {
            return MatchStep { matched: false, has_mapped: false, mapped: Vec.new() };
        }
        const m = matchNeedle(_.lhs, item);
        if (!m.matched) {
            return MatchStep { matched: false, has_mapped: false, mapped: Vec.new() };
        }
        if (!_.has_rhs) {
            return MatchStep { matched: true, has_mapped: false, mapped: Vec.new() };
        }
        const captured = if (m.has_glob) item.full_ref_name[m.glob_start..m.glob_end] else "";
        const mapped = _.rhs.toBStringReplace(m.has_glob, captured);
        return MatchStep { matched: true, has_mapped: true, mapped: mapped };
    }

    /// Match `item` against the right-hand side and compute the reverse-mapped left-hand side.
    pub fn matchesRhs(item: Item): MatchStep {
        if (!_.has_rhs) {
            return MatchStep { matched: false, has_mapped: false, mapped: Vec.new() };
        }
        const m = matchNeedle(_.rhs, item);
        if (!m.matched) {
            return MatchStep { matched: false, has_mapped: false, mapped: Vec.new() };
        }
        if (!_.has_lhs) {
            return MatchStep { matched: true, has_mapped: false, mapped: Vec.new() };
        }
        const captured = if (m.has_glob) item.full_ref_name[m.glob_start..m.glob_end] else "";
        const mapped = _.lhs.toBStringReplace(m.has_glob, captured);
        return MatchStep { matched: true, has_mapped: true, mapped: mapped };
    }
}

/// Validation issue: multiple distinct sources try to write the same destination ref
/// (`gix_refspec::match_group::validate::Issue::Conflict`).
pub struct ConflictIssue {
    /// The destination full ref name targeted by conflicting sources.
    pub destination_full_ref_name: Vec<u8>;
    /// The list of conflicting sources mapping to this destination.
    pub sources: Vec<SourceRef>;
    /// The serialized refspecs corresponding 1:1 with `sources`.
    pub specs: Vec<ByteBuf>;

    pub fn deinit(*_) {
        _.destination_full_ref_name.deinit();
        let srcSlice = _.sources.asSlice();
        let i: usize = 0;
        while (i < srcSlice.len) {
            let s = srcSlice[i];
            s.deinit();
            i += 1;
        }
        _.sources.deinit();
        let spSlice = _.specs.asSlice();
        let j: usize = 0;
        while (j < spSlice.len) {
            let sp = spSlice[j];
            sp.deinit();
            j += 1;
        }
        _.specs.deinit();
    }
}

/// Fix applied during validation: a mapping with a partial destination was removed
/// (`gix_refspec::match_group::validate::Fix::MappingWithPartialDestinationRemoved`).
pub struct ValidationFix {
    /// The partial destination ref name that was removed.
    pub name: Vec<u8>;
    /// The owned refspec that produced the removed mapping.
    pub spec: RefSpec;

    pub fn deinit(*_) {
        _.name.deinit();
        _.spec.deinit();
    }
}

/// Error returned when `MatchOutcome.validated()` discovers conflicts
/// (`gix_refspec::match_group::validate::Error`).
pub struct ValidationError {
    pub issues: Vec<ConflictIssue>;

    pub fn deinit(*_) {
        let sl = _.issues.asSlice();
        let i: usize = 0;
        while (i < sl.len) {
            let item = sl[i];
            item.deinit();
            i += 1;
        }
        _.issues.deinit();
    }
}

/// Result of `MatchOutcome.validated()`.
pub struct ValidationResult {
    pub ok: bool;
    pub mappings: Vec<Mapping>;
    pub fixes: Vec<ValidationFix>;
    pub err: ValidationError;

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }

    pub fn deinit(*_) {
        let mSl = _.mappings.asSlice();
        let i: usize = 0;
        while (i < mSl.len) {
            let m = mSl[i];
            m.deinit();
            i += 1;
        }
        _.mappings.deinit();

        let fSl = _.fixes.asSlice();
        let j: usize = 0;
        while (j < fSl.len) {
            let fx = fSl[j];
            fx.deinit();
            j += 1;
        }
        _.fixes.deinit();
        _.err.deinit();
    }
}

/// Outcome of `MatchGroup.matchLhs` or `MatchGroup.matchRhs`.
pub struct MatchOutcome {
    pub specs: Vec<RefSpecRef>;
    pub mappings: Vec<Mapping>;

    /// Validate all mappings: detect conflicting destinations (multiple distinct sources
    /// writing the same destination) and strip mappings with partial destinations into `fixes`.
    pub fn validated(): ValidationResult {
        const mapSlice = _.mappings.asSlice();
        const specSlice = _.specs.asSlice();

        // Group distinct (spec_index, lhs) entries by destination ref name
        let uniqueDsts: Vec<[]const u8> = Vec.new();
        defer uniqueDsts.deinit();

        let i: usize = 0;
        while (i < mapSlice.len) {
            if (mapSlice[i].has_rhs) {
                const dst = mapSlice[i].rhs.asSlice();
                let seenDst = false;
                const dSl = uniqueDsts.asSlice();
                let k: usize = 0;
                while (k < dSl.len) {
                    if (bytesEq(dSl[k], dst)) {
                        seenDst = true;
                        break;
                    }
                    k += 1;
                }
                if (!seenDst) {
                    uniqueDsts.push(dst);
                }
            }
            i += 1;
        }

        let issues: Vec<ConflictIssue> = Vec.new();
        const dstList = uniqueDsts.asSlice();
        let dIdx: usize = 0;
        while (dIdx < dstList.len) {
            const dst = dstList[dIdx];
            let sources: Vec<SourceRef> = Vec.new();
            let specStrs: Vec<ByteBuf> = Vec.new();

            let mIdx: usize = 0;
            while (mIdx < mapSlice.len) {
                if (mapSlice[mIdx].has_rhs && bytesEq(mapSlice[mIdx].rhs.asSlice(), dst)) {
                    let dupSrc = false;
                    const sSl = sources.asSlice();
                    let sIdx: usize = 0;
                    while (sIdx < sSl.len) {
                        if (sSl[sIdx].eq(mapSlice[mIdx].lhs)) {
                            dupSrc = true;
                            break;
                        }
                        sIdx += 1;
                    }
                    if (!dupSrc) {
                        sources.push(mapSlice[mIdx].lhs.clone());
                        specStrs.push(specSlice[mapSlice[mIdx].spec_index].toBString());
                    }
                }
                mIdx += 1;
            }

            if (sources.asSlice().len > 1) {
                issues.push(ConflictIssue {
                    destination_full_ref_name: cloneBytes(dst),
                    sources: sources,
                    specs: specStrs,
                });
            } else {
                const sSl = sources.asSlice();
                let sIdx: usize = 0;
                while (sIdx < sSl.len) {
                    let s = sSl[sIdx];
                    s.deinit();
                    sIdx += 1;
                }
                sources.deinit();
                const spSl = specStrs.asSlice();
                let spIdx: usize = 0;
                while (spIdx < spSl.len) {
                    let sp = spSl[spIdx];
                    sp.deinit();
                    spIdx += 1;
                }
                specStrs.deinit();
            }
            dIdx += 1;
        }

        if (issues.asSlice().len > 0) {
            return ValidationResult {
                ok: false,
                mappings: Vec.new(),
                fixes: Vec.new(),
                err: ValidationError { issues: issues },
            };
        }

        // No conflicts: retain mappings with full destinations (`refs/...` or `HEAD`) or no destination;
        // record removed partial destinations as `ValidationFix`.
        let kept: Vec<Mapping> = Vec.new();
        let fixes: Vec<ValidationFix> = Vec.new();

        let j: usize = 0;
        while (j < mapSlice.len) {
            if (mapSlice[j].has_rhs) {
                const dst = mapSlice[j].rhs.asSlice();
                if (bytesStartsWith(dst, "refs/") || bytesEq(dst, "HEAD")) {
                    kept.push(mapSlice[j].clone());
                } else {
                    fixes.push(ValidationFix {
                        name: cloneBytes(dst),
                        spec: specSlice[mapSlice[j].spec_index].toOwned(),
                    });
                }
            } else {
                kept.push(mapSlice[j].clone());
            }
            j += 1;
        }

        return ValidationResult {
            ok: true,
            mappings: kept,
            fixes: fixes,
            err: ValidationError { issues: issues },
        };
    }

    pub fn deinit(*_) {
        _.specs.deinit();
        let mSl = _.mappings.asSlice();
        let i: usize = 0;
        while (i < mSl.len) {
            let m = mSl[i];
            m.deinit();
            i += 1;
        }
        _.mappings.deinit();
    }
}

/// Push `candidate` into `out` only if no existing mapping has the same `(lhs, rhs)` endpoints.
fn pushUniqueMapping(out: *Vec<Mapping>, candidate: Mapping) {
    const sl = out.asSlice();
    let i: usize = 0;
    while (i < sl.len) {
        if (sl[i].sameEndpoints(candidate)) {
            let mut_cand = Mapping {
                item_index: candidate.item_index,
                lhs: candidate.lhs,
                has_rhs: candidate.has_rhs,
                rhs: candidate.rhs,
                spec_index: candidate.spec_index,
            };
            mut_cand.deinit();
            return;
        }
        i += 1;
    }
    out.push(candidate);
}

/// Match a list of refspecs in order while handling negation, conflicts, and one-to-many mappings
/// (`gix_refspec::MatchGroup`).
pub struct MatchGroup {
    /// The specs that take part in item matching.
    pub specs: Vec<RefSpecRef>;

    /// Create an empty `MatchGroup`.
    pub static fn empty(): MatchGroup {
        return MatchGroup { specs: Vec.new() };
    }

    /// Create a match group from all fetch refspecs in `inputSpecs`, ignoring push refspecs.
    pub static fn fromFetchSpecs(inputSpecs: []const RefSpecRef): MatchGroup {
        let specs: Vec<RefSpecRef> = Vec.new();
        let i: usize = 0;
        while (i < inputSpecs.len) {
            if (inputSpecs[i].op == Operation.Fetch) {
                specs.push(inputSpecs[i]);
            }
            i += 1;
        }
        return MatchGroup { specs: specs };
    }

    /// Snake-case alias matching Rust `MatchGroup::from_fetch_specs`.
    pub static fn from_fetch_specs(inputSpecs: []const RefSpecRef): MatchGroup {
        return MatchGroup.fromFetchSpecs(inputSpecs);
    }

    /// Create a match group from all push refspecs in `inputSpecs`, ignoring fetch refspecs.
    pub static fn fromPushSpecs(inputSpecs: []const RefSpecRef): MatchGroup {
        let specs: Vec<RefSpecRef> = Vec.new();
        let i: usize = 0;
        while (i < inputSpecs.len) {
            if (inputSpecs[i].op == Operation.Push) {
                specs.push(inputSpecs[i]);
            }
            i += 1;
        }
        return MatchGroup { specs: specs };
    }

    /// Snake-case alias matching Rust `MatchGroup::from_push_specs`.
    pub static fn from_push_specs(inputSpecs: []const RefSpecRef): MatchGroup {
        return MatchGroup.fromPushSpecs(inputSpecs);
    }

    /// Match all `items` against the left-hand side of all positive specs, emitting direct
    /// object ID specs and filtering out any matches excluded by negative specs.
    pub fn matchLhs(items: []const Item): MatchOutcome {
        const specSlice = _.specs.asSlice();
        let out: Vec<Mapping> = Vec.new();
        let matchers: Vec<Matcher> = Vec.new();
        defer matchers.deinit();

        let idx: usize = 0;
        while (idx < specSlice.len) {
            let m = Matcher.fromSpec(specSlice[idx]);
            if (m.has_lhs && m.lhs.kind == NeedleKind.Object) {
                let hasRhs = false;
                let rhsVec: Vec<u8> = Vec.new();
                if (m.has_rhs) {
                    hasRhs = true;
                    rhsVec = m.rhs.toBString();
                }
                pushUniqueMapping(&out, Mapping {
                    item_index: null,
                    lhs: SourceRef.objectId(m.lhs.name),
                    has_rhs: hasRhs,
                    rhs: rhsVec,
                    spec_index: idx,
                });
                m.active = false;
            }
            matchers.push(m);
            idx += 1;
        }

        const matcherSlice = matchers.asSlice();
        let hasNegation = false;
        let sIdx: usize = 0;
        while (sIdx < specSlice.len) {
            if (specSlice[sIdx].mode == Mode.Negative) {
                hasNegation = true;
                sIdx += 1;
                continue;
            }
            if (!matcherSlice[sIdx].active) {
                sIdx += 1;
                continue;
            }
            let itemIdx: usize = 0;
            while (itemIdx < items.len) {
                let step = matcherSlice[sIdx].matchesLhs(items[itemIdx]);
                if (step.matched) {
                    pushUniqueMapping(&out, Mapping {
                        item_index: itemIdx,
                        lhs: SourceRef.fullName(items[itemIdx].full_ref_name),
                        has_rhs: step.has_mapped,
                        rhs: step.mapped,
                        spec_index: sIdx,
                    });
                } else {
                    step.deinit();
                }
                itemIdx += 1;
            }
            sIdx += 1;
        }

        // Apply negative refspecs to filter out excluded mappings
        let finalMappings: Vec<Mapping> = Vec.new();
        if (hasNegation) {
            const curSlice = out.asSlice();
            let mIdx: usize = 0;
            while (mIdx < curSlice.len) {
                let excluded = false;
                if (curSlice[mIdx].lhs.kind == SourceKind.FullName) {
                    const checkItem = Item.fromName(curSlice[mIdx].lhs.asSlice());
                    let nIdx: usize = 0;
                    while (nIdx < specSlice.len) {
                        if (specSlice[nIdx].mode == Mode.Negative && matcherSlice[nIdx].active) {
                            let step = matcherSlice[nIdx].matchesLhs(checkItem);
                            const hit = step.matched;
                            step.deinit();
                            if (hit) {
                                excluded = true;
                                break;
                            }
                        }
                        nIdx += 1;
                    }
                }
                if (!excluded) {
                    finalMappings.push(curSlice[mIdx].clone());
                }
                let mut_m = Mapping {
                    item_index: curSlice[mIdx].item_index,
                    lhs: curSlice[mIdx].lhs,
                    has_rhs: curSlice[mIdx].has_rhs,
                    rhs: curSlice[mIdx].rhs,
                    spec_index: curSlice[mIdx].spec_index,
                };
                mut_m.deinit();
                mIdx += 1;
            }
            out.deinit();
        } else {
            finalMappings = out;
        }

        let specsCopy: Vec<RefSpecRef> = Vec.new();
        let cIdx: usize = 0;
        while (cIdx < specSlice.len) {
            specsCopy.push(specSlice[cIdx]);
            cIdx += 1;
        }
        return MatchOutcome {
            specs: specsCopy,
            mappings: finalMappings,
        };
    }

    /// Snake-case alias matching Rust `MatchGroup::match_lhs`.
    pub fn match_lhs(items: []const Item): MatchOutcome {
        return _.matchLhs(items);
    }

    /// Reverse-match `items` against the right-hand side of positive specs to obtain their
    /// corresponding left-hand sources, then apply negative specs against the resulting `lhs`.
    pub fn matchRhs(items: []const Item): MatchOutcome {
        const specSlice = _.specs.asSlice();
        let out: Vec<Mapping> = Vec.new();
        let matchers: Vec<Matcher> = Vec.new();
        defer matchers.deinit();

        let idx: usize = 0;
        while (idx < specSlice.len) {
            matchers.push(Matcher.forReverseMapping(specSlice[idx]));
            idx += 1;
        }

        const matcherSlice = matchers.asSlice();
        let hasNegation = false;
        let sIdx: usize = 0;
        while (sIdx < specSlice.len) {
            if (specSlice[sIdx].mode == Mode.Negative) {
                hasNegation = true;
                sIdx += 1;
                continue;
            }
            let itemIdx: usize = 0;
            while (itemIdx < items.len) {
                let step = matcherSlice[sIdx].matchesRhs(items[itemIdx]);
                if (step.matched && step.has_mapped) {
                    pushUniqueMapping(&out, Mapping {
                        item_index: itemIdx,
                        lhs: SourceRef {
                            kind: SourceKind.FullName,
                            value: step.mapped,
                        },
                        has_rhs: true,
                        rhs: cloneBytes(items[itemIdx].full_ref_name),
                        spec_index: sIdx,
                    });
                } else {
                    step.deinit();
                }
                itemIdx += 1;
            }
            sIdx += 1;
        }

        let finalMappings: Vec<Mapping> = Vec.new();
        if (hasNegation) {
            const curSlice = out.asSlice();
            let mIdx: usize = 0;
            while (mIdx < curSlice.len) {
                let excluded = false;
                if (curSlice[mIdx].lhs.kind == SourceKind.FullName) {
                    const checkItem = Item.fromName(curSlice[mIdx].lhs.asSlice());
                    let nIdx: usize = 0;
                    while (nIdx < specSlice.len) {
                        if (specSlice[nIdx].mode == Mode.Negative) {
                            let step = matcherSlice[nIdx].matchesLhs(checkItem);
                            const hit = step.matched;
                            step.deinit();
                            if (hit) {
                                excluded = true;
                                break;
                            }
                        }
                        nIdx += 1;
                    }
                }
                if (!excluded) {
                    finalMappings.push(curSlice[mIdx].clone());
                }
                let mut_m = Mapping {
                    item_index: curSlice[mIdx].item_index,
                    lhs: curSlice[mIdx].lhs,
                    has_rhs: curSlice[mIdx].has_rhs,
                    rhs: curSlice[mIdx].rhs,
                    spec_index: curSlice[mIdx].spec_index,
                };
                mut_m.deinit();
                mIdx += 1;
            }
            out.deinit();
        } else {
            finalMappings = out;
        }

        let specsCopy: Vec<RefSpecRef> = Vec.new();
        let cIdx: usize = 0;
        while (cIdx < specSlice.len) {
            specsCopy.push(specSlice[cIdx]);
            cIdx += 1;
        }
        return MatchOutcome {
            specs: specsCopy,
            mappings: finalMappings,
        };
    }

    /// Snake-case alias matching Rust `MatchGroup::match_rhs`.
    pub fn match_rhs(items: []const Item): MatchOutcome {
        return _.matchRhs(items);
    }

    pub fn deinit(*_) {
        _.specs.deinit();
    }
}
