// Local Docker image cache, digest verification, platform matching, and registry mirror rewriting.

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";
import { ParsedOciImage } from "./registry_auth.cp";
import { PullPolicy } from "./runner_pipeline.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Local cached image record tracked by `LocalImageStore`.
pub struct CachedImage {
    canonical_ref: []u8 = [],
    digest: []u8 = [],
    platform: []u8 = [],
    size_bytes: u64 = 0,
    pull_count: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, canonical_ref: []const u8, digest: []const u8, platform: []const u8, size: u64): CachedImage! {
        const cr = dupeBytes(alloc, canonical_ref)?;
        errdefer freeBytes(alloc, cr);
        const dg = dupeBytes(alloc, digest)?;
        errdefer freeBytes(alloc, dg);
        return CachedImage{
            canonical_ref: cr,
            digest: dg,
            platform: dupeBytes(alloc, platform)?,
            size_bytes: size,
            pull_count: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        freeBytes(alloc, _.canonical_ref);
        freeBytes(alloc, _.digest);
        freeBytes(alloc, _.platform);
    }
}

/// Decision returned by `LocalImageStore.evaluatePull`.
pub enum PullDecision: u8 {
    UseCached,
    PullRequired,
    RejectMissing,
}

/// Local image cache with OCI reference canonicalization, platform filtering,
/// and optional Docker Hub registry mirror rewriting.
pub struct LocalImageStore {
    images: ManagedVec<CachedImage> = ManagedVec<CachedImage>.init(std.heap.page_allocator),
    hub_mirror_prefix: ([]u8)? = null,
    default_platform: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, default_platform: []const u8): LocalImageStore! {
        return LocalImageStore{
            images: ManagedVec<CachedImage>.init(alloc),
            default_platform: dupeBytes(alloc, if (default_platform.len > 0) default_platform else "linux/amd64")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*img of _.images.items) img.deinit(alloc);
        _.images.deinit();
        if (m := _.hub_mirror_prefix) freeBytes(alloc, m);
        freeBytes(alloc, _.default_platform);
    }

    pub fn setHubMirror(*_, alloc: std.mem.Allocator, prefix: []const u8): !void {
        if (old := _.hub_mirror_prefix) freeBytes(alloc, old);
        _.hub_mirror_prefix = dupeBytes(alloc, prefix)?;
    }

    /// Rewrite a raw image reference applying the configured Docker Hub mirror prefix
    /// (only when the image points at Docker Hub).
    pub fn resolveEffectiveRef(alloc: std.mem.Allocator, raw_ref: []const u8): ([]u8)! {
        let parsed = ParsedOciImage.parse(alloc, raw_ref)?;
        defer parsed.deinit(alloc);
        if (parsed.isDockerHub()) {
            if (mirror := _.hub_mirror_prefix) {
                const trimmed = std.mem.trimEnd(u8, mirror, "/");
                if (d := parsed.digest) {
                    return std.fmt.allocPrint(alloc, "{s}/{s}@{s}", .{ trimmed, parsed.repository, d });
                }
                return std.fmt.allocPrint(alloc, "{s}/{s}:{s}", .{ trimmed, parsed.repository, parsed.tag });
            }
        }
        return parsed.formatCanonical(alloc);
    }

    pub fn recordImage(*_, alloc: std.mem.Allocator, raw_ref: []const u8, digest: []const u8, platform: ([]const u8)?, size: u64): !void {
        const eff = _.resolveEffectiveRef(alloc, raw_ref)?;
        defer freeBytes(alloc, eff);
        const plat = platform orelse _.default_platform;

        for (*img of _.images.items) {
            if (strEq(img.canonical_ref, eff) && strEq(img.platform, plat)) {
                img.pull_count += 1;
                return;
            }
        }
        if (_.images.buf.len == 0) _.images.alloc = alloc;
        _.images.push(CachedImage.init(alloc, eff, digest, plat, size)?)?;
    }

    pub fn contains(alloc: std.mem.Allocator, raw_ref: []const u8, platform: ([]const u8)?): bool! {
        const eff = _.resolveEffectiveRef(alloc, raw_ref)?;
        defer freeBytes(alloc, eff);
        const plat = platform orelse _.default_platform;
        for (img of _.images.items) {
            if (strEq(img.canonical_ref, eff) && strEq(img.platform, plat)) return true;
        }
        return false;
    }

    pub fn evaluatePull(alloc: std.mem.Allocator, raw_ref: []const u8, platform: ([]const u8)?, policy: PullPolicy): PullDecision! {
        const present = _.contains(alloc, raw_ref, platform)?;
        return switch (policy) {
            .Always => .PullRequired,
            .IfMissing => if (present) .UseCached else .PullRequired,
            .Never => if (present) .UseCached else .RejectMissing,
        };
    }

    pub fn totalCachedBytes(): u64 {
        let total: u64 = 0;
        for (img of _.images.items) total += img.size_bytes;
        return total;
    }

    pub fn count(): usize { return _.images.items.len; }
}
