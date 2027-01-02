// BuildKit image registry exporter configuration (`type=image`).
// Mirrors `crates.io/bollard@0.22.0/src/grpc/registry.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { StringPair } from "../docker_types.cp";
import { ImageBuildOutputCompression, OwnedAttrPair, pushAttr, freeOwnedAttrs } from "./build.cp";

/// Configuration for BuildKit `image` exporter (pushing to a container registry or storing in local daemon).
pub struct ImageRegistryOutput {
    pub name: []const u8,
    pub push: bool = false,
    pub push_by_digest: bool = false,
    pub insecure_registry: bool = false,
    pub dangling_name_prefix: ([]const u8)? = null,
    pub name_canonical: bool = false,
    pub compression: ImageBuildOutputCompression? = null,
    pub compression_level: u8? = null,
    pub force_compression: bool = false,
    pub oci_mediatypes: bool? = null,
    pub unpack: bool? = null,
    pub store: bool? = null,
    pub annotations: ManagedVec<StringPair>,

    pub static fn init(name: []const u8): ImageRegistryOutput {
        return ImageRegistryOutput {
            name: name,
            annotations: ManagedVec<StringPair>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.annotations.deinit();
    }

    pub fn setPush(*_, push: bool) {
        _.push = push;
    }

    pub fn setPushByDigest(*_, enabled: bool) {
        _.push_by_digest = enabled;
    }

    pub fn setInsecureRegistry(*_, insecure: bool) {
        _.insecure_registry = insecure;
    }

    pub fn setDanglingNamePrefix(*_, prefix: []const u8) {
        _.dangling_name_prefix = prefix;
    }

    pub fn setNameCanonical(*_, canonical: bool) {
        _.name_canonical = canonical;
    }

    pub fn setCompression(*_, comp: ImageBuildOutputCompression) {
        _.compression = comp;
    }

    pub fn setCompressionLevel(*_, level: u8) {
        _.compression_level = level;
    }

    pub fn setForceCompression(*_, force: bool) {
        _.force_compression = force;
    }

    pub fn setOciMediatypes(*_, enabled: bool) {
        _.oci_mediatypes = enabled;
    }

    pub fn setUnpack(*_, unpack: bool) {
        _.unpack = unpack;
    }

    pub fn setStore(*_, store: bool) {
        _.store = store;
    }

    pub fn addAnnotation(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.annotations.buf.len == 0) _.annotations.alloc = alloc;
        try _.annotations.push(StringPair { key: key, value: value });
    }

    pub fn exporterName(): []const u8 {
        return "image";
    }

    /// Convert this registry output configuration into BuildKit `exporter_attrs`.
    pub fn toExporterAttrsAlloc(alloc: std.mem.Allocator): !ManagedVec<OwnedAttrPair> {
        let attrs = ManagedVec<OwnedAttrPair>.init(alloc);
        errdefer freeOwnedAttrs(alloc, &attrs);

        if (_.name.len > 0) {
            try pushAttr(alloc, &attrs, "name", _.name);
        }
        if (_.push) {
            try pushAttr(alloc, &attrs, "push", "true");
        }
        if (_.push_by_digest) {
            try pushAttr(alloc, &attrs, "push-by-digest", "true");
        }
        if (_.insecure_registry) {
            try pushAttr(alloc, &attrs, "registry.insecure", "true");
        }
        if (dnp := _.dangling_name_prefix) {
            try pushAttr(alloc, &attrs, "dangling-name-prefix", dnp);
        }
        if (_.name_canonical) {
            try pushAttr(alloc, &attrs, "name-canonical", "true");
        }
        if (c := _.compression) {
            try pushAttr(alloc, &attrs, "compression", c.asStr());
        }
        if (lvl := _.compression_level) {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ lvl });
            defer { unsafe { alloc.free(s); } }
            try pushAttr(alloc, &attrs, "compression-level", s);
        }
        if (_.force_compression) {
            try pushAttr(alloc, &attrs, "force-compression", "true");
        }
        if (oci := _.oci_mediatypes) {
            try pushAttr(alloc, &attrs, "oci-mediatypes", if (oci) "true" else "false");
        }
        if (up := _.unpack) {
            try pushAttr(alloc, &attrs, "unpack", if (up) "true" else "false");
        }
        if (st := _.store) {
            try pushAttr(alloc, &attrs, "store", if (st) "true" else "false");
        }

        let i: usize = 0;
        while (i < _.annotations.items.len) {
            const k = try std.fmt.allocPrint(alloc, "annotation.{s}", .{ _.annotations.items[i].key });
            defer { unsafe { alloc.free(k); } }
            try pushAttr(alloc, &attrs, k, _.annotations.items[i].value);
            i += 1;
        }
        return attrs;
    }
}
