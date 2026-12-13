// OCI Image Manifest v2 and Multi-Arch Image Index platform matcher.

const std = @import("std");
import { strEq } from "cap:ascii";
import { TcErr } from "./error.cp";

pub const MEDIA_TYPE_OCI_MANIFEST: []const u8 = "application/vnd.oci.image.manifest.v1+json";
pub const MEDIA_TYPE_OCI_INDEX: []const u8 = "application/vnd.oci.image.index.v1+json";
pub const MEDIA_TYPE_DOCKER_MANIFEST: []const u8 = "application/vnd.docker.distribution.manifest.v2+json";

/// Target OS/architecture/variant tuple (`linux/amd64`, `linux/arm64/v8`).
pub struct OciPlatform {
    os_name: []u8 = [],
    architecture: []u8 = [],
    variant: ([]u8)? = null,

    pub static fn parse(alloc: std.mem.Allocator, spec: []const u8): OciPlatform! {
        const s1 = std.mem.indexOfScalar(u8, spec, '/') orelse return TcErr.InvalidConfig;
        const os_part = spec[0..s1];
        const rest = spec[s1 + 1 ..];
        if (os_part.len == 0 || rest.len == 0) return TcErr.InvalidConfig;

        let arch_part = rest;
        let var_part: ([]const u8)? = null;
        if (s2 := std.mem.indexOfScalar(u8, rest, '/')) {
            arch_part = rest[0..s2];
            var_part = rest[s2 + 1 ..];
        }
        const os_dup = alloc.dupe(u8, os_part)?;
        errdefer alloc.free(os_dup);
        const arch_dup = alloc.dupe(u8, arch_part)?;
        errdefer alloc.free(arch_dup);
        let var_dup: ([]u8)? = null;
        if (vp := var_part) {
            if (vp.len > 0) var_dup = alloc.dupe(u8, vp)?;
        }
        return OciPlatform{ os_name: os_dup, architecture: arch_dup, variant: var_dup };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.os_name.len > 0) alloc.free(_.os_name);
        if (_.architecture.len > 0) alloc.free(_.architecture);
        if (v := _.variant) alloc.free(v);
    }

    pub fn matches(other: OciPlatform): bool {
        if (!strEq(_.os_name, other.os_name)) return false;
        if (!strEq(_.architecture, other.architecture)) return false;
        if (v1 := _.variant) {
            if (v2 := other.variant) {
                return strEq(v1, v2);
            }
        }
        return true;
    }

    pub fn formatSpec(alloc: std.mem.Allocator): ([]u8)! {
        if (v := _.variant) {
            return std.fmt.allocPrint(alloc, "{s}/{s}/{s}", .{ _.os_name, _.architecture, v });
        }
        return std.fmt.allocPrint(alloc, "{s}/{s}", .{ _.os_name, _.architecture });
    }
}

/// Content-addressable OCI descriptor (layer, config, or sub-manifest).
pub struct OciDescriptor {
    media_type: []u8 = [],
    digest: []u8 = [],
    size: u64 = 0,
    platform: OciPlatform? = null,

    pub static fn init(alloc: std.mem.Allocator, media_type: []const u8, digest: []const u8, size: u64): OciDescriptor! {
        const mt = alloc.dupe(u8, media_type)?;
        errdefer alloc.free(mt);
        return OciDescriptor{
            media_type: mt,
            digest: alloc.dupe(u8, digest)?,
            size: size,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.media_type.len > 0) alloc.free(_.media_type);
        if (_.digest.len > 0) alloc.free(_.digest);
        if (*p := _.platform) p.deinit(alloc);
    }
}

/// Single-platform OCI Image Manifest containing config and ordered layer descriptors.
pub struct OciManifest {
    schema_version: u32 = 2,
    media_type: []u8 = [],
    config: OciDescriptor = OciDescriptor{},
    layers: std.ArrayList(OciDescriptor) = std.ArrayList(OciDescriptor).empty,

    pub static fn init(alloc: std.mem.Allocator, config_digest: []const u8, config_size: u64): OciManifest! {
        const mt = alloc.dupe(u8, MEDIA_TYPE_OCI_MANIFEST)?;
        errdefer alloc.free(mt);
        return OciManifest{
            media_type: mt,
            config: OciDescriptor.init(alloc, "application/vnd.oci.image.config.v1+json", config_digest, config_size)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.media_type.len > 0) alloc.free(_.media_type);
        _.config.deinit(alloc);
        for (*l of _.layers.items) l.deinit(alloc);
        _.layers.deinit(alloc);
    }

    pub fn addLayer(*_, alloc: std.mem.Allocator, digest: []const u8, size: u64): !void {
        _.layers.append(alloc, OciDescriptor.init(alloc, "application/vnd.oci.image.layer.v1.tar+gzip", digest, size)?)?;
    }

    pub fn totalCompressedSize(): u64 {
        let sum = _.config.size;
        for (l of _.layers.items) sum += l.size;
        return sum;
    }

    pub fn layerCount(): usize { return _.layers.items.len; }
}

/// Multi-architecture OCI Image Index selecting the best manifest for a target `OciPlatform`.
pub struct OciImageIndex {
    manifests: std.ArrayList(OciDescriptor) = std.ArrayList(OciDescriptor).empty,

    pub static fn init(): OciImageIndex { return OciImageIndex{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*m of _.manifests.items) m.deinit(alloc);
        _.manifests.deinit(alloc);
    }

    pub fn addManifest(*_, alloc: std.mem.Allocator, digest: []const u8, size: u64, platform_spec: []const u8): !void {
        let desc = OciDescriptor.init(alloc, MEDIA_TYPE_OCI_MANIFEST, digest, size)?;
        errdefer desc.deinit(alloc);
        desc.platform = OciPlatform.parse(alloc, platform_spec)?;
        _.manifests.append(alloc, desc)?;
    }

    pub fn selectForPlatform(target: OciPlatform): ([]const u8)? {
        for (m of _.manifests.items) {
            if (p := m.platform) {
                if (p.matches(target)) return m.digest;
            }
        }
        return null;
    }

    pub fn manifestCount(): usize { return _.manifests.items.len; }
}
