// Source: crates.io/maybe-async@0.2.11 (https://github.com/fMeow/maybe-async-rs, MIT) | Upstream LOC: 965 -> CP LOC: 800 (82.9%)
// Unified sync/async attribute expansion: `maybeAsync`, `mustBeSync`, `mustBeAsync`, `syncImpl`, `asyncImpl`, and `expandTest`.

const std = @import("std");
import * as visit from "./visit.cp";
import * as parse_mod from "./parse.cp";

pub const ParsedTestArgs = parse_mod.ParsedTestArgs;
pub const AttributeHeader = parse_mod.AttributeHeader;
pub const parseTestAttrArgs = parse_mod.parseTestAttrArgs;
pub const splitTopLevelCommas = parse_mod.splitTopLevelCommas;
pub const parseLeadingAttribute = parse_mod.parseLeadingAttribute;
pub const isMaybeAsyncAttrName = parse_mod.isMaybeAsyncAttrName;
pub const lastPathSegment = parse_mod.lastPathSegment;
pub const stripLeadingMaybeAsyncAttr = parse_mod.stripLeadingMaybeAsyncAttr;
pub const hasBalancedBraces = parse_mod.hasBalancedBraces;

pub const AsyncTraitMode = visit.AsyncTraitMode;
pub const RewriteStats = visit.RewriteStats;
pub const RewriteOutput = visit.RewriteOutput;
pub const AfitUnwrap = visit.AfitUnwrap;

pub const convertToSync = visit.convertToSync;
pub const convertToSyncWithStats = visit.convertToSyncWithStats;
pub const tryUnwrapAfitFuture = visit.tryUnwrapAfitFuture;
pub const containsAsyncConstructs = visit.containsAsyncConstructs;
pub const stripAsyncTraitAttr = visit.stripAsyncTraitAttr;

/// Build mode flag corresponding to the `is_sync` Cargo feature gate.
pub struct BuildMode {
    pub is_sync: bool,

    pub static fn asyncMode(): BuildMode {
        return BuildMode{ .is_sync = false };
    }

    pub static fn syncMode(): BuildMode {
        return BuildMode{ .is_sync = true };
    }
}

/// Kind of Rust/CP item annotated with `#[maybe_async]` / `#[must_be_async]` / `#[must_be_sync]`.
pub enum ItemTarget {
    Fn,
    Trait,
    Impl,
    Struct,
}

/// Detect the `ItemTarget` from the first non-visibility keyword in `src`.
pub fn detectItemTarget(src: []const u8): ItemTarget {
    let pos: usize = 0;
    while (pos < src.len) {
        pos = visit.skipWs(src, pos);
        if (visit.startsWithKeyword(src, pos, "pub")) {
            pos += 3;
            continue;
        }
        if (visit.startsWithKeyword(src, pos, "async") or visit.startsWithKeyword(src, pos, "unsafe") or visit.startsWithKeyword(src, pos, "const")) {
            while (pos < src.len and visit.isIdentChar(src[pos])) pos += 1;
            continue;
        }
        if (visit.startsWithKeyword(src, pos, "trait")) return ItemTarget.Trait;
        if (visit.startsWithKeyword(src, pos, "impl")) return ItemTarget.Impl;
        if (visit.startsWithKeyword(src, pos, "struct")) return ItemTarget.Struct;
        if (visit.startsWithKeyword(src, pos, "fn")) return ItemTarget.Fn;
        break;
    }
    return ItemTarget.Fn;
}

/// Expand `#[maybe_async]` (or `#[maybe_async(Send | ?Send | AFIT)]`) according to `mode.is_sync`.
pub fn maybeAsync(
    allocator: std.mem.Allocator,
    mode: BuildMode,
    raw_arg: []const u8,
    item_src: []const u8,
): ![]u8 {
    if (mode.is_sync) {
        return mustBeSync(allocator, item_src);
    }
    return mustBeAsync(allocator, raw_arg, item_src);
}

/// Expand `#[must_be_sync]`: always strips `async`, `async move`, `.await`, `#[async_trait]`, and AFIT `impl Future`.
pub fn mustBeSync(allocator: std.mem.Allocator, item_src: []const u8): ![]u8 {
    const no_attr = try visit.stripAsyncTraitAttr(allocator, item_src);
    defer allocator.free(no_attr);
    return visit.convertToSync(allocator, no_attr);
}

/// Expand `#[must_be_async]` (with optional `Send`, `?Send`, or `AFIT` argument).
/// Adds `#[async_trait::async_trait]` or `#[async_trait::async_trait(?Send)]` to traits and impl blocks unless `AFIT`.
pub fn mustBeAsync(allocator: std.mem.Allocator, raw_arg: []const u8, item_src: []const u8): ![]u8 {
    const trait_mode = try AsyncTraitMode.parse(raw_arg);
    const target = detectItemTarget(item_src);
    if (target == ItemTarget.Trait or target == ItemTarget.Impl) {
        if (attr := trait_mode.asyncTraitAttr()) {
            return std.fmt.allocPrint(allocator, "{s}\n{s}", .{ attr, item_src });
        }
    }
    return allocator.dupe(u8, item_src);
}

/// Expand `#[sync_impl]`: emitted only when `mode.is_sync == true`, otherwise erased to empty string.
pub fn syncImpl(allocator: std.mem.Allocator, mode: BuildMode, item_src: []const u8): ![]u8 {
    if (!mode.is_sync) return allocator.dupe(u8, "");
    return allocator.dupe(u8, item_src);
}

/// Expand `#[async_impl]` (with optional `Send` / `?Send` / `AFIT`): emitted only when `mode.is_sync == false`.
pub fn asyncImpl(
    allocator: std.mem.Allocator,
    mode: BuildMode,
    raw_arg: []const u8,
    item_src: []const u8,
): ![]u8 {
    if (mode.is_sync) return allocator.dupe(u8, "");
    return mustBeAsync(allocator, raw_arg, item_src);
}

/// Single async test runtime entry inside `#[maybe_async::test(..., async(cond, attr))]`.
pub struct AsyncTestCase {
    pub condition: []const u8,
    pub test_attr: []const u8,

    pub static fn init(condition: []const u8, test_attr: []const u8): AsyncTestCase {
        return AsyncTestCase{ .condition = condition, .test_attr = test_attr };
    }
}

/// Configuration for `#[maybe_async::test(sync_cond, async(cond, attr), ...)]`.
pub struct TestConfig {
    pub sync_condition: []const u8,
    pub async_cases: []const AsyncTestCase,
    pub sync_test_attr: []const u8,

    pub static fn init(sync_condition: []const u8, async_cases: []const AsyncTestCase): TestConfig {
        return TestConfig{
            .sync_condition = sync_condition,
            .async_cases = async_cases,
            .sync_test_attr = "test",
        };
    }

    pub fn withSyncTestAttr(attr: []const u8): TestConfig {
        return TestConfig{
            .sync_condition = _.sync_condition,
            .async_cases = _.async_cases,
            .sync_test_attr = attr,
        };
    }
}

/// Expand `#[maybe_async::test(...)]` into both sync (`#[cfg(<sync_cond>)] #[test]`) and async
/// (`#[cfg(<async_cond>)] #[<runtime::test>]`) test function definitions.
pub fn expandTest(allocator: std.mem.Allocator, cfg: TestConfig, test_fn_src: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    // 1. Sync test branch
    const sync_fn = try mustBeSync(allocator, test_fn_src);
    defer allocator.free(sync_fn);

    const sync_hdr = try std.fmt.allocPrint(allocator, "#[cfg({s})]\n#[{s}]\n", .{
        cfg.sync_condition,
        cfg.sync_test_attr,
    });
    defer allocator.free(sync_hdr);
    try out.appendSlice(allocator, sync_hdr);
    try out.appendSlice(allocator, sync_fn);

    // 2. Async test branch (if any async runtimes specified)
    if (cfg.async_cases.len > 0) {
        try out.appendSlice(allocator, "\n\n");
        if (cfg.async_cases.len == 1) {
            const c0 = cfg.async_cases[0];
            const hdr = try std.fmt.allocPrint(allocator, "#[cfg({s})]\n#[{s}]\n", .{ c0.condition, c0.test_attr });
            defer allocator.free(hdr);
            try out.appendSlice(allocator, hdr);
        } else {
            // Multiple async runtimes: emit `#[cfg(any(...))]` + per-runtime `#[cfg_attr(cond, attr)]`
            try out.appendSlice(allocator, "#[cfg(any(");
            let i: usize = 0;
            while (i < cfg.async_cases.len) {
                if (i > 0) try out.appendSlice(allocator, ", ");
                try out.appendSlice(allocator, cfg.async_cases[i].condition);
                i += 1;
            }
            try out.appendSlice(allocator, "))]\n");
            let j: usize = 0;
            while (j < cfg.async_cases.len) {
                const line = try std.fmt.allocPrint(allocator, "#[cfg_attr({s}, {s})]\n", .{
                    cfg.async_cases[j].condition,
                    cfg.async_cases[j].test_attr,
                });
                defer allocator.free(line);
                try out.appendSlice(allocator, line);
                j += 1;
            }
        }
        try out.appendSlice(allocator, test_fn_src);
    }

    return out.toOwnedSlice(allocator);
}

/// Transform a complete module containing multiple `#[maybe_async]`, `#[sync_impl]`, and `#[async_impl]` items.
pub fn transformModule(
    allocator: std.mem.Allocator,
    mode: BuildMode,
    items: []const ModuleItem,
): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < items.len) {
        const it = items[i];
        const expanded = switch (it.attr) {
            .MaybeAsync => try maybeAsync(allocator, mode, it.arg, it.source),
            .MustBeSync => try mustBeSync(allocator, it.source),
            .MustBeAsync => try mustBeAsync(allocator, it.arg, it.source),
            .SyncImpl => try syncImpl(allocator, mode, it.source),
            .AsyncImpl => try asyncImpl(allocator, mode, it.arg, it.source),
        };
        defer allocator.free(expanded);
        if (expanded.len > 0) {
            if (out.items.len > 0) try out.appendSlice(allocator, "\n\n");
            try out.appendSlice(allocator, expanded);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Attribute kind attached to a `ModuleItem`.
pub enum AttrKind {
    MaybeAsync,
    MustBeSync,
    MustBeAsync,
    SyncImpl,
    AsyncImpl,
}

/// Annotated source item for batch `transformModule` processing.
pub struct ModuleItem {
    pub attr: AttrKind,
    pub arg: []const u8,
    pub source: []const u8,

    pub static fn init(attr: AttrKind, arg: []const u8, source: []const u8): ModuleItem {
        return ModuleItem{ .attr = attr, .arg = arg, .source = source };
    }
}

/// Verify that a sync-converted snippet contains no stray `async` or `.await` tokens.
pub fn verifySyncClean(allocator: std.mem.Allocator, sync_code: []const u8): !bool {
    const has_async = try containsAsyncConstructs(allocator, sync_code);
    return !has_async;
}

/// Build a Cargo feature-gate summary string for documentation or diagnostics.
pub fn describeMode(mode: BuildMode): []const u8 {
    return if (mode.is_sync) "sync (feature = \"is_sync\")" else "async (default)";
}

/// Convenience helper: transform an async function with `maybeAsync` in sync mode and verify cleanliness.
pub fn convertAndVerifySync(allocator: std.mem.Allocator, async_src: []const u8): ![]u8 {
    const sync_src = try mustBeSync(allocator, async_src);
    errdefer allocator.free(sync_src);
    const clean = try verifySyncClean(allocator, sync_src);
    if (!clean) return error.ResidualAsyncConstruct;
    return sync_src;
}

/// Count how many `.await` expressions appear in `src` (ignoring strings and comments).
pub fn countAwaits(allocator: std.mem.Allocator, src: []const u8): !usize {
    let res = try convertToSyncWithStats(allocator, src);
    defer res.deinit(allocator);
    return res.stats.awaits_removed;
}

/// Count how many `async` / `async move` blocks or functions appear in `src`.
pub fn countAsyncBlocks(allocator: std.mem.Allocator, src: []const u8): !usize {
    let res = try convertToSyncWithStats(allocator, src);
    defer res.deinit(allocator);
    return res.stats.async_keywords_removed + res.stats.async_move_removed;
}
