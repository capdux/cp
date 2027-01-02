// BuildKit OCI / Docker tar image exporter configuration and attribute builder.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/export.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { StringPair } from "../docker_types.cp";
import { ImageBuildOutputCompression, OwnedAttrPair, pushAttr, freeOwnedAttrs } from "./build.cp";

/// OCI/Docker tar output compression mode.
pub enum ImageExporterOCIOutputCompression: u8 {
    Uncompressed,
    Gzip,
    EStargz,
    Zstd,

    pub static fn fromBuildCompression(c: ImageBuildOutputCompression): ImageExporterOCIOutputCompression {
        if (c == ImageBuildOutputCompression.Uncompressed) return ImageExporterOCIOutputCompression.Uncompressed;
        if (c == ImageBuildOutputCompression.Gzip) return ImageExporterOCIOutputCompression.Gzip;
        if (c == ImageBuildOutputCompression.EStargz) return ImageExporterOCIOutputCompression.EStargz;
        return ImageExporterOCIOutputCompression.Zstd;
    }

    pub fn asStr(): []const u8 {
        if (_ == ImageExporterOCIOutputCompression.Uncompressed) return "uncompressed";
        if (_ == ImageExporterOCIOutputCompression.Gzip) return "gzip";
        if (_ == ImageExporterOCIOutputCompression.EStargz) return "estargz";
        return "zstd";
    }
}

/// Exporter target format (`oci` or `docker`).
pub enum ImageExporterFormat: u8 {
    Oci,
    Docker,

    pub fn exporterName(): []const u8 {
        return if (_ == ImageExporterFormat.Oci) "oci" else "docker";
    }
}

/// Configuration for exporting a built image as an OCI or Docker tarball archive.
pub struct ImageExporterOutput {
    pub name: []const u8,
    pub format: ImageExporterFormat = ImageExporterFormat.Oci,
    pub compression: ImageExporterOCIOutputCompression? = null,
    pub compression_level: u8? = null,
    pub force_compression: bool = false,
    pub oci_mediatypes: bool? = null,
    pub annotations: ManagedVec<StringPair>,
    pub image_config_json: ([]const u8)? = null,
    pub tar: bool = true,

    pub static fn init(name: []const u8): ImageExporterOutput {
        return ImageExporterOutput {
            name: name,
            annotations: ManagedVec<StringPair>.init(std.heap.page_allocator),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.annotations.deinit();
    }

    pub fn setFormat(*_, fmt: ImageExporterFormat) {
        _.format = fmt;
    }

    pub fn setCompression(*_, comp: ImageBuildOutputCompression) {
        _.compression = ImageExporterOCIOutputCompression.fromBuildCompression(comp);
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

    pub fn addAnnotation(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        if (_.annotations.buf.len == 0) _.annotations.alloc = alloc;
        try _.annotations.push(StringPair { key: key, value: value });
    }

    pub fn setImageConfigJson(*_, config_json: []const u8) {
        _.image_config_json = config_json;
    }

    /// Build the BuildKit `exporter_attrs` map for this exporter configuration.
    pub fn toExporterAttrsAlloc(alloc: std.mem.Allocator): !ManagedVec<OwnedAttrPair> {
        let attrs = ManagedVec<OwnedAttrPair>.init(alloc);
        errdefer freeOwnedAttrs(alloc, &attrs);

        if (_.name.len > 0) {
            try pushAttr(alloc, &attrs, "name", _.name);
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
        if (!_.tar) {
            try pushAttr(alloc, &attrs, "tar", "false");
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

    /// Pair this exporter configuration with a destination tarball path.
    pub fn intoRequest(dest_path: []const u8): ImageExporterRequest {
        return ImageExporterRequest {
            output: _,
            dest_path: dest_path,
        };
    }
}

/// Complete image export request combining `ImageExporterOutput` and destination path.
pub struct ImageExporterRequest {
    pub output: ImageExporterOutput,
    pub dest_path: []const u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.output.deinit(alloc);
    }

    pub fn exporterName(): []const u8 {
        return _.output.format.exporterName();
    }
}
