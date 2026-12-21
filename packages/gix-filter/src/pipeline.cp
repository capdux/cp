// Standard Git filter pipeline orchestrating working-tree-encoding, EOL, ident, and driver filters.
// Mirrors crates.io/gix-filter/src/pipeline/{mod,util,convert}.rs.

const std = @import("std");
import { HashKind, identApply, identUndo } from "./ident.cp";
import {
    EolMode,
    AutoCrlf,
    AttributesDigest,
    EolConfiguration,
    CrlfRoundTripCheck,
    eolConvertToGit,
    eolConvertToWorktree,
} from "./eol.cp";
import { WorktreeEncoding, encodeToGit, encodeToWorktree } from "./worktree.cp";
import {
    Driver,
    Operation,
    ApplyDelay,
    DelayedKey,
    DriverApplyOutcome,
    DriverHandlerFn,
    DriverState,
} from "./driver.cp";

/// Context passed to long-running process filters during conversion.
pub struct PipelineContext {
    ref_name: ([]const u8)?,
    treeish: ([]const u8)?,
    blob: ([]const u8)?,

    pub static fn empty(): PipelineContext {
        return PipelineContext { ref_name: null, treeish: null, blob: null };
    }
}

/// Configuration options for `Pipeline`.
pub struct PipelineOptions {
    eol_config: EolConfiguration,
    crlf_roundtrip_check: CrlfRoundTripCheck,
    encodings_with_roundtrip_check: []const []const u8,

    pub static fn defaultOptions(): PipelineOptions {
        return PipelineOptions {
            eol_config: EolConfiguration.defaultConfig(),
            crlf_roundtrip_check: CrlfRoundTripCheck.warn,
            encodings_with_roundtrip_check: &.{},
        };
    }

    pub fn shouldCheckEncodingRoundtrip(encoding_attr: []const u8): bool {
        for (name of _.encodings_with_roundtrip_check) {
            if (std.ascii.eqlIgnoreCase(name, encoding_attr)) return true;
        }
        return false;
    }
}

/// Tri-state attribute value for `text`, `crlf`, `ident`.
pub enum TriState: u8 {
    unspecified,
    set,
    unset,
    auto_val,
    input_val,
}

/// Resolved set of the 6 Git filter attributes (`crlf`, `ident`, `filter`, `eol`, `text`, `working-tree-encoding`).
pub struct FilterAttributes {
    crlf: TriState,
    ident: bool,
    filter: ([]const u8)?,
    eol: EolMode?,
    text: TriState,
    working_tree_encoding: ([]const u8)?,

    pub static fn empty(): FilterAttributes {
        return FilterAttributes {
            crlf: TriState.unspecified,
            ident: false,
            filter: null,
            eol: null,
            text: TriState.unspecified,
            working_tree_encoding: null,
        };
    }

    /// Parse a whitespace-separated Git attribute list (e.g. `"text eol=crlf ident filter=lfs"`).
    pub static fn parseAttrLine(line: []const u8): FilterAttributes {
        let out = FilterAttributes.empty();
        let it = std.mem.tokenizeAny(u8, line, " \t\r\n");
        while (tok := it.next()) {
            if (std.mem.eql(u8, tok, "binary")) {
                out.text = TriState.unset;
            } else if (std.mem.eql(u8, tok, "text")) {
                out.text = TriState.set;
            } else if (std.mem.eql(u8, tok, "-text")) {
                out.text = TriState.unset;
            } else if (std.mem.eql(u8, tok, "!text")) {
                out.text = TriState.unspecified;
            } else if (std.mem.eql(u8, tok, "text=auto")) {
                out.text = TriState.auto_val;
            } else if (std.mem.eql(u8, tok, "crlf")) {
                out.crlf = TriState.set;
            } else if (std.mem.eql(u8, tok, "-crlf")) {
                out.crlf = TriState.unset;
            } else if (std.mem.eql(u8, tok, "crlf=input")) {
                out.crlf = TriState.input_val;
            } else if (std.mem.eql(u8, tok, "ident")) {
                out.ident = true;
            } else if (std.mem.eql(u8, tok, "-ident") || std.mem.eql(u8, tok, "!ident")) {
                out.ident = false;
            } else if (std.mem.eql(u8, tok, "eol=lf")) {
                out.eol = EolMode.lf;
            } else if (std.mem.eql(u8, tok, "eol=crlf")) {
                out.eol = EolMode.crlf;
            } else if (std.mem.startsWith(u8, tok, "filter=")) {
                out.filter = tok[7..];
            } else if (std.mem.eql(u8, tok, "-filter") || std.mem.eql(u8, tok, "!filter")) {
                out.filter = null;
            } else if (std.mem.startsWith(u8, tok, "working-tree-encoding=")) {
                out.working_tree_encoding = tok[22..];
            } else if (std.mem.eql(u8, tok, "-working-tree-encoding") || std.mem.eql(u8, tok, "!working-tree-encoding")) {
                out.working_tree_encoding = null;
            }
        }
        return out;
    }

    /// Condense `text`, `crlf`, `eol` attributes together with `eol_config` into an `AttributesDigest`
    /// following Git's exact precedence rules (`text` > `crlf` > `eol` > `core.autocrlf`).
    pub fn toEolDigest(config: EolConfiguration): AttributesDigest {
        // Explicit `-text` / `binary`
        if (_.text == TriState.unset) return AttributesDigest.binary;

        // Explicit `text=auto`
        if (_.text == TriState.auto_val) {
            if (e := _.eol) {
                return if (e == EolMode.crlf) AttributesDigest.text_auto_crlf else AttributesDigest.text_auto_input;
            }
            return AttributesDigest.text_auto;
        }

        // Explicit `text`
        if (_.text == TriState.set) {
            if (e := _.eol) return AttributesDigest.fromMode(e);
            return AttributesDigest.text;
        }

        // Fallback to legacy `crlf` attribute when `text` is unspecified.
        if (_.crlf == TriState.unset) return AttributesDigest.binary;
        if (_.crlf == TriState.input_val) return AttributesDigest.text_input;
        if (_.crlf == TriState.set) {
            if (e := _.eol) return AttributesDigest.fromMode(e);
            return AttributesDigest.text;
        }

        // Explicit `eol=lf` / `eol=crlf` implies `text`.
        if (e := _.eol) return AttributesDigest.fromMode(e);

        // Fallback to `core.autocrlf`.
        return AttributesDigest.fromAutoCrlf(config.auto_crlf);
    }
}

/// Reusable double-buffer for chaining filter stages without redundant allocations.
pub struct DoubleBuffers {
    src: std.ArrayListUnmanaged(u8),
    dst: std.ArrayListUnmanaged(u8),

    pub static fn init(): DoubleBuffers {
        return DoubleBuffers {
            src: std.ArrayListUnmanaged(u8).empty,
            dst: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.src.deinit(alloc);
        _.dst.deinit(alloc);
    }

    pub fn swap(*_) {
        const tmp = _.src;
        _.src = _.dst;
        _.dst = tmp;
    }
}

/// Result of `Pipeline.convertToGit()`.
pub union(enum) ToGitOutcome {
    /// Input needed no filtering and can be used as-is.
    unchanged,
    /// Filtered output bytes (owned by caller; free with allocator).
    buffer: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .unchanged => {},
            .buffer => |b| unsafe { alloc.free(b) },
        }
    }
}

/// Result of `Pipeline.convertToWorktree()`.
pub union(enum) ToWorktreeOutcome {
    /// Input needed no filtering and can be used as-is.
    unchanged,
    /// Filtered output bytes (owned by caller; free with allocator).
    buffer: []u8,
    /// Filter driver delayed output; retrieve later via `Pipeline.driverStateMut().fetchDelayed()`.
    delayed: DelayedKey,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .unchanged => {},
            .buffer => |b| unsafe { alloc.free(b) },
            .delayed => |*k| k.deinit(alloc),
        }
    }
}

/// Standard Git filter pipeline orchestrating:
/// - **To Git**: `working-tree-encoding` -> `eol` -> `ident` (undo) -> `driver` (`clean`)
/// - **To Worktree**: `driver` (`smudge`) -> `ident` (apply) -> `eol` -> `working-tree-encoding`
pub struct Pipeline {
    alloc: std.mem.Allocator,
    object_hash: HashKind,
    options: PipelineOptions,
    context: PipelineContext,
    drivers: std.ArrayListUnmanaged(Driver),
    driver_state: DriverState,
    bufs: DoubleBuffers,

    pub static fn init(
        alloc: std.mem.Allocator,
        object_hash: HashKind,
        options: PipelineOptions,
    ): Pipeline {
        return Pipeline {
            alloc: alloc,
            object_hash: object_hash,
            options: options,
            context: PipelineContext.empty(),
            drivers: std.ArrayListUnmanaged(Driver).empty,
            driver_state: DriverState.init(alloc),
            bufs: DoubleBuffers.init(),
        };
    }

    pub fn deinit(*_) {
        _.drivers.deinit(_.alloc);
        _.driver_state.deinit();
        _.bufs.deinit(_.alloc);
    }

    pub fn addDriver(*_, driver: Driver): !void {
        try _.drivers.append(_.alloc, driver);
    }

    pub fn setDriverHandler(*_, handler: DriverHandlerFn?) {
        _.driver_state.setHandler(handler);
    }

    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    pub fn driverStateMut(*_): *DriverState {
        return &_.driver_state;
    }

    pub fn contextMut(*_): *PipelineContext {
        return &_.context;
    }

    pub fn optionsMut(*_): *PipelineOptions {
        return &_.options;
    }

    fn findDriverIndex(name: []const u8): usize? {
        let i: usize = 0;
        while (i < _.drivers.items.len) {
            if (std.mem.eql(u8, _.drivers.items[i].name, name)) return i;
            i += 1;
        }
        return null;
    }

    /// Convert worktree bytes `src` into canonical Git object bytes using `attrs`.
    ///
    /// Stage order (matching Git):
    /// 1. `working-tree-encoding` -> UTF-8
    /// 2. `eol` -> LF (with `core.safecrlf` check)
    /// 3. `ident` -> undo `$Id: <hex> $` to `$Id$`
    /// 4. `filter` driver -> `clean`
    pub fn convertToGit(
        *_,
        src: []const u8,
        rel_path: []const u8,
        attrs: FilterAttributes,
    ): !ToGitOutcome {
        let current: []const u8 = src;
        let changed = false;

        // Stage 1: working-tree-encoding -> UTF-8
        if (enc_name := attrs.working_tree_encoding) {
            if (enc := WorktreeEncoding.parse(enc_name)) {
                const check_rt = _.options.shouldCheckEncodingRoundtrip(enc_name);
                try encodeToGit(_.alloc, current, enc, check_rt, &_.bufs.dst);
                _.bufs.swap();
                current = _.bufs.src.items;
                changed = true;
            }
        }

        // Stage 2: EOL conversion -> LF
        const digest = attrs.toEolDigest(_.options.eol_config);
        if (try eolConvertToGit(_.alloc, current, digest, _.options.eol_config, _.options.crlf_roundtrip_check, &_.bufs.dst)) {
            _.bufs.swap();
            current = _.bufs.src.items;
            changed = true;
        }

        // Stage 3: ident undo ($Id: <hex> $ -> $Id$)
        if (attrs.ident) {
            if (try identUndo(_.alloc, current, &_.bufs.dst)) {
                _.bufs.swap();
                current = _.bufs.src.items;
                changed = true;
            }
        }

        // Stage 4: external clean filter driver
        if (filter_name := attrs.filter) {
            if (idx := _.findDriverIndex(filter_name)) {
                const driver = _.drivers.items[idx];
                let outcome = try _.driver_state.apply(
                    idx,
                    driver,
                    Operation.clean,
                    rel_path,
                    current,
                    ApplyDelay.forbid,
                    _.context.ref_name,
                    _.context.treeish,
                    _.context.blob,
                );
                switch (outcome) {
                    .unchanged => {},
                    .buffer => |b| {
                        return ToGitOutcome { .buffer = b };
                    },
                    .delayed => |*k| {
                        k.deinit(_.alloc);
                        return error.UnexpectedDelayedClean;
                    },
                }
            }
        }

        if (!changed) return ToGitOutcome.unchanged;
        return ToGitOutcome { .buffer = try unsafe { _.alloc.dupe(u8, current) } };
    }

    /// Convert canonical Git object bytes `src` into worktree bytes using `attrs`.
    ///
    /// Stage order (matching Git):
    /// 1. `filter` driver -> `smudge` (may delay if `delay == ApplyDelay.allow`)
    /// 2. `ident` -> expand `$Id$` to `$Id: <blob-hex> $`
    /// 3. `eol` -> worktree line endings (CRLF or LF)
    /// 4. `working-tree-encoding` -> target encoding
    pub fn convertToWorktree(
        *_,
        src: []const u8,
        rel_path: []const u8,
        attrs: FilterAttributes,
        delay: ApplyDelay,
    ): !ToWorktreeOutcome {
        let current: []const u8 = src;
        let changed = false;

        // Stage 1: external smudge filter driver
        if (filter_name := attrs.filter) {
            if (idx := _.findDriverIndex(filter_name)) {
                const driver = _.drivers.items[idx];
                const outcome = try _.driver_state.apply(
                    idx,
                    driver,
                    Operation.smudge,
                    rel_path,
                    current,
                    delay,
                    _.context.ref_name,
                    _.context.treeish,
                    _.context.blob,
                );
                switch (outcome) {
                    .unchanged => {},
                    .delayed => |key| return ToWorktreeOutcome { .delayed = key },
                    .buffer => |b| {
                        defer { unsafe { _.alloc.free(b); } }
                        _.bufs.src.clearRetainingCapacity();
                        try _.bufs.src.appendSlice(_.alloc, b);
                        current = _.bufs.src.items;
                        changed = true;
                    },
                }
            }
        }

        // Stage 2: ident apply ($Id$ -> $Id: <blob-hex> $)
        if (attrs.ident) {
            if (try identApply(_.alloc, current, _.object_hash, &_.bufs.dst)) {
                _.bufs.swap();
                current = _.bufs.src.items;
                changed = true;
            }
        }

        // Stage 3: EOL conversion -> worktree (CRLF/LF)
        const digest = attrs.toEolDigest(_.options.eol_config);
        if (try eolConvertToWorktree(_.alloc, current, digest, _.options.eol_config, &_.bufs.dst)) {
            _.bufs.swap();
            current = _.bufs.src.items;
            changed = true;
        }

        // Stage 4: working-tree-encoding -> target encoding
        if (enc_name := attrs.working_tree_encoding) {
            if (enc := WorktreeEncoding.parse(enc_name)) {
                try encodeToWorktree(_.alloc, current, enc, &_.bufs.dst);
                _.bufs.swap();
                current = _.bufs.src.items;
                changed = true;
            }
        }

        if (!changed) return ToWorktreeOutcome.unchanged;
        return ToWorktreeOutcome { .buffer = try unsafe { _.alloc.dupe(u8, current) } };
    }
}
