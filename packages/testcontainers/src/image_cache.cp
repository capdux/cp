// Local Docker image cache, digest verification, platform matching, and registry mirror rewriting.

const std = @import("std");
import { strEq, startsWith } from "cap:ascii";
import { TcErr } from "./error.cp";
import { ParsedOciImage } from "./registry_auth.cp";
import { PullPolicy } from "./runner_pipeline.cp";

/// Local cached image record tracked by `LocalImageStore`.
pub struct CachedImage {
    canonical_ref: []u8 = [],
    digest: []u8 = [],
    platform: []u8 = [],
    size_bytes: u64 = 0,
    pull_count: u64 = 1,

    pub static fn init(alloc: std.mem.Allocator, canonical_ref: []const u8, digest: []const u8, platform: []const u8, size: u64): CachedImage! {
        const cr = alloc.dupe(u8, canonical_ref)?;
        errdefer alloc.free(cr);
        const dg = alloc.dupe(u8, digest)?;
        errdefer alloc.free(dg);
        return CachedImage{
            canonical_ref: cr,
            digest: dg,
            platform: alloc.dupe(u8, platform)?,
            size_bytes: size,
            pull_count: 1,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.canonical_ref.len > 0) alloc.free(_.canonical_ref);
        if (_.digest.len > 0) alloc.free(_.digest);
        if (_.platform.len > 0) alloc.free(_.platform);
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
    images: std.ArrayList(CachedImage) = std.ArrayList(CachedImage).empty,
    hub_mirror_prefix: ([]u8)? = null,
    default_platform: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, default_platform: []const u8): LocalImageStore! {
        return LocalImageStore{
            default_platform: alloc.dupe(u8, if (default_platform.len > 0) default_platform else "linux/amd64")?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*img of _.images.items) img.deinit(alloc);
        _.images.deinit(alloc);
        if (m := _.hub_mirror_prefix) alloc.free(m);
        if (_.default_platform.len > 0) alloc.free(_.default_platform);
    }

    pub fn setHubMirror(*_, alloc: std.mem.Allocator, prefix: []const u8): !void {
        if (old := _.hub_mirror_prefix) alloc.free(old);
        _.hub_mirror_prefix = alloc.dupe(u8, prefix)?;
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
        defer alloc.free(eff);
        const plat = platform orelse _.default_platform;

        for (*img of _.images.items) {
            if (strEq(img.canonical_ref, eff) && strEq(img.platform, plat)) {
                img.pull_count += 1;
                return;
            }
        }
        _.images.append(alloc, CachedImage.init(alloc, eff, digest, plat, size)?)?;
    }

    pub fn contains(alloc: std.mem.Allocator, raw_ref: []const u8, platform: ([]const u8)?): bool! {
        const eff = _.resolveEffectiveRef(alloc, raw_ref)?;
        defer alloc.free(eff);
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
