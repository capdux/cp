// packages/referencing/src/anchor.cp
// JSON Schema anchors (`$anchor`, `$dynamicAnchor`, and legacy `#anchor` in `id`/`$id`).

const std = @import("std");
import { JsonValue } from "cap:json";
import { Draft } from "./draft.cp";
import { RefError } from "./error.cp";

/// Whether an anchor is a plain anchor (`$anchor` / legacy `#name`) or a dynamic anchor (`$dynamicAnchor`).
pub enum AnchorKind {
    Default,
    Dynamic,
}

/// An anchor within a JSON Schema resource.
pub struct Anchor {
    kind: AnchorKind = .Default,
    name: []const u8 = "",
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,

    pub static fn initDefault(name: []const u8, contents: JsonValue, draft: Draft): Anchor {
        return Anchor{
            kind: .Default,
            name: name,
            contents: contents,
            draft: draft,
        };
    }

    pub static fn initDynamic(name: []const u8, contents: JsonValue, draft: Draft): Anchor {
        return Anchor{
            kind: .Dynamic,
            name: name,
            contents: contents,
            draft: draft,
        };
    }

    pub fn isDefault(): bool {
        return _.kind == .Default;
    }

    pub fn isDynamic(): bool {
        return _.kind == .Dynamic;
    }

    pub fn getName(): []const u8 {
        return _.name;
    }

    pub fn getContents(): JsonValue {
        return _.contents;
    }

    pub fn getDraft(): Draft {
        return _.draft;
    }

    pub fn equals(other: Anchor): bool {
        return _.kind == other.kind &&
            _.draft == other.draft &&
            std.mem.eql(u8, _.name, other.name) &&
            _.contents.equals(other.contents);
    }
}

/// Explicit alias for a dynamic anchor wrapper.
pub struct DynamicAnchor {
    name: []const u8 = "",
    contents: JsonValue = .{},
    draft: Draft = .Draft202012,

    pub static fn init(name: []const u8, contents: JsonValue, draft: Draft): DynamicAnchor {
        return DynamicAnchor{
            name: name,
            contents: contents,
            draft: draft,
        };
    }

    pub fn toAnchor(): Anchor {
        return Anchor.initDynamic(_.name, _.contents, _.draft);
    }
}

/// Composite lookup key `(uri, anchor_name)` for an anchor in a registry.
pub struct AnchorKey {
    uri: []const u8 = "",
    name: []const u8 = "",

    pub static fn init(uri: []const u8, name: []const u8): AnchorKey {
        return AnchorKey{
            uri: uri,
            name: name,
        };
    }

    pub fn equals(other: AnchorKey): bool {
        return std.mem.eql(u8, _.uri, other.uri) && std.mem.eql(u8, _.name, other.name);
    }
}

/// Result of looking up an anchor in a registry.
pub struct AnchorResult {
    ok: bool = true,
    value: Anchor = .{},
    err: RefError = .{},

    pub static fn success(a: Anchor): AnchorResult {
        return AnchorResult{ ok: true, value: a, err: RefError.none() };
    }

    pub static fn failure(e: RefError): AnchorResult {
        return AnchorResult{ ok: false, value: .{}, err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Zero-heap inline list of anchors for a single schema object (at most 2: `$anchor` and `$dynamicAnchor`).
/// Mirrors upstream `AnchorIter`.
pub struct AnchorList {
    items: [2]Anchor = [ .{}, .{} ],
    count: usize = 0,
    pos: usize = 0,

    pub static fn empty(): AnchorList {
        return AnchorList{ count: 0, pos: 0 };
    }

    pub static fn one(a: Anchor): AnchorList {
        let list = AnchorList{ count: 1, pos: 0 };
        list.items[0] = a;
        return list;
    }

    pub static fn two(a: Anchor, b: Anchor): AnchorList {
        let list = AnchorList{ count: 2, pos: 0 };
        list.items[0] = a;
        list.items[1] = b;
        return list;
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(idx: usize): Anchor? {
        if (idx >= _.count) return null;
        return _.items[idx];
    }

    pub fn asSlice(): []const Anchor {
        return _.items[0.._.count];
    }

    pub fn next(*_): Anchor? {
        if (_.pos >= _.count) return null;
        const item = _.items[_.pos];
        _.pos += 1;
        return item;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Validate a JSON Schema plain-name anchor identifier.
/// Draft 2020-12: `^[A-Za-z_][A-Za-z0-9\-_.]*$`
/// Draft 2019-09: `^[A-Za-z][A-Za-z0-9\-_:.]*$`
/// General check accepts ASCII letter or `_` followed by alphanumeric, `-`, `_`, `.`, `:`,
/// and rejects empty strings or any `/` (which would be a JSON Pointer).
pub fn isValidAnchorName(name: []const u8): bool {
    if (name.len == 0) return false;
    const first = name[0];
    const first_ok = (first >= 'a' && first <= 'z') || (first >= 'A' && first <= 'Z') || first == '_';
    if (!first_ok) return false;
    for (i of 1..name.len) {
        const c = name[i];
        const ok = (c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == ':';
        if (!ok) return false;
    }
    return true;
}

/// Extract `$anchor` and `$dynamicAnchor` from a Draft 2020-12 schema object.
pub fn anchor(draft: Draft, contents: JsonValue): AnchorList {
    if (!contents.isObject()) return AnchorList.empty();

    let default_anchor: Anchor? = null;
    if (val := contents.get("$anchor")) {
        if (name := val.asString()) {
            default_anchor = Anchor.initDefault(name, contents, draft);
        }
    }

    let dynamic_anchor: Anchor? = null;
    if (val := contents.get("$dynamicAnchor")) {
        if (name := val.asString()) {
            dynamic_anchor = Anchor.initDynamic(name, contents, draft);
        }
    }

    if (da := default_anchor) {
        if (dyna := dynamic_anchor) {
            return AnchorList.two(da, dyna);
        }
        return AnchorList.one(da);
    }
    if (dyna := dynamic_anchor) {
        return AnchorList.one(dyna);
    }
    return AnchorList.empty();
}

/// Extract `$anchor` from a Draft 2019-09 schema object.
pub fn anchor2019(draft: Draft, contents: JsonValue): AnchorList {
    if (!contents.isObject()) return AnchorList.empty();
    const val = contents.get("$anchor") ?? return AnchorList.empty();
    const name = val.asString() ?? return AnchorList.empty();
    return AnchorList.one(Anchor.initDefault(name, contents, draft));
}

/// Extract legacy `#anchor` from `$id` in Draft 6 / Draft 7 schema objects.
pub fn legacyAnchorInDollarId(draft: Draft, contents: JsonValue): AnchorList {
    if (!contents.isObject()) return AnchorList.empty();
    const val = contents.get("$id") ?? return AnchorList.empty();
    const id_str = val.asString() ?? return AnchorList.empty();
    if (id_str.len == 0 || id_str[0] != '#') return AnchorList.empty();
    return AnchorList.one(Anchor.initDefault(id_str[1..], contents, draft));
}

/// Extract legacy `#anchor` from `id` in Draft 4 schema objects.
pub fn legacyAnchorInId(draft: Draft, contents: JsonValue): AnchorList {
    if (!contents.isObject()) return AnchorList.empty();
    const val = contents.get("id") ?? return AnchorList.empty();
    const id_str = val.asString() ?? return AnchorList.empty();
    if (id_str.len == 0 || id_str[0] != '#') return AnchorList.empty();
    return AnchorList.one(Anchor.initDefault(id_str[1..], contents, draft));
}

/// Dispatch anchor extraction according to `draft`.
pub fn anchorsIn(draft: Draft, contents: JsonValue): AnchorList {
    return switch (draft) {
        .Draft4 => legacyAnchorInId(draft, contents),
        .Draft6, .Draft7 => legacyAnchorInDollarId(draft, contents),
        .Draft201909 => anchor2019(draft, contents),
        .Draft202012, .Unknown => anchor(draft, contents),
    };
}
