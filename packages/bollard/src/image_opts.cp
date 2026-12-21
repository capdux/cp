// Image API option structs, BuildKit builder version, and query/JSON serializers.
// Mirrors types & query parameters in `crates.io/bollard@0.22.0/src/image.rs`.

const std = @import("std");
import { QueryBuilder } from "./uri.cp";
import {
    FilterEntry,
    StringPair,
    serializeFiltersJsonAlloc,
    serializeStringMapJsonAlloc,
    serializeStringArrayJsonAlloc,
} from "./docker_types.cp";

/// Docker builder engine version for `POST /build`.
pub enum BuilderVersion: u8 {
    /// Legacy Docker Builder (V1).
    BuilderV1 = 1,
    /// BuildKit Builder (V2).
    BuilderBuildKit = 2,

    pub fn queryValue(): []const u8 {
        if (_ == BuilderVersion.BuilderV1) return "1";
        return "2";
    }
}

/// Query options for `GET /images/json`.
pub struct ListImagesOptions {
    pub all: bool = false,
    pub filters: []const FilterEntry = [],
    pub shared_size: bool = false,
    pub digests: bool = false,
    pub manifests: bool = false,

    pub static fn defaultOptions(): ListImagesOptions {
        return ListImagesOptions {};
    }

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.all) try qb.addBool(alloc, "all", true);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        if (_.shared_size) try qb.addBool(alloc, "shared-size", true);
        if (_.digests) try qb.addBool(alloc, "digests", true);
        if (_.manifests) try qb.addBool(alloc, "manifests", true);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /images/create` (pull or import from URL).
pub struct CreateImageOptions {
    pub from_image: ([]const u8)? = null,
    pub from_src: ([]const u8)? = null,
    pub repo: ([]const u8)? = null,
    pub tag: ([]const u8)? = null,
    pub message: ([]const u8)? = null,
    pub changes: []const []const u8 = [],
    pub platform: ([]const u8)? = null,

    pub static fn fromImage(image: []const u8, tag: ([]const u8)?): CreateImageOptions {
        return CreateImageOptions {
            from_image: image,
            tag: tag,
        };
    }

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (v := _.from_image) try qb.add(alloc, "fromImage", v);
        if (v := _.from_src) try qb.add(alloc, "fromSrc", v);
        if (v := _.repo) try qb.add(alloc, "repo", v);
        if (v := _.tag) try qb.add(alloc, "tag", v);
        if (v := _.message) try qb.add(alloc, "message", v);
        let i: usize = 0;
        while (i < _.changes.len) {
            try qb.add(alloc, "changes", _.changes[i]);
            i += 1;
        }
        if (v := _.platform) try qb.add(alloc, "platform", v);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /images/prune`.
pub struct PruneImagesOptions {
    pub filters: []const FilterEntry = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /images/search`.
pub struct SearchImagesOptions {
    pub term: []const u8,
    pub limit: i64? = null,
    pub filters: []const FilterEntry = [],

    pub static fn init(term: []const u8): SearchImagesOptions {
        return SearchImagesOptions { term: term };
    }

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "term", _.term);
        if (l := _.limit) try qb.addInt(alloc, "limit", l);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `DELETE /images/{name}`.
pub struct RemoveImageOptions {
    pub force: bool = false,
    pub noprune: bool = false,
    pub platforms: []const []const u8 = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.force) try qb.addBool(alloc, "force", true);
        if (_.noprune) try qb.addBool(alloc, "noprune", true);
        let i: usize = 0;
        while (i < _.platforms.len) {
            try qb.add(alloc, "platforms", _.platforms[i]);
            i += 1;
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /images/{name}/tag`.
pub struct TagImageOptions {
    pub repo: []const u8,
    pub tag: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "repo", _.repo);
        if (t := _.tag) try qb.add(alloc, "tag", t);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /images/{name}/push`.
pub struct PushImageOptions {
    pub tag: ([]const u8)? = null,
    pub platform: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (t := _.tag) try qb.add(alloc, "tag", t);
        if (p := _.platform) try qb.add(alloc, "platform", p);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /commit`.
pub struct CommitContainerOptions {
    pub container: []const u8,
    pub repo: ([]const u8)? = null,
    pub tag: ([]const u8)? = null,
    pub comment: ([]const u8)? = null,
    pub author: ([]const u8)? = null,
    pub pause: bool = true,
    pub changes: ([]const u8)? = null,

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        try qb.add(alloc, "container", _.container);
        if (v := _.repo) try qb.add(alloc, "repo", v);
        if (v := _.tag) try qb.add(alloc, "tag", v);
        if (v := _.comment) try qb.add(alloc, "comment", v);
        if (v := _.author) try qb.add(alloc, "author", v);
        try qb.addBool(alloc, "pause", _.pause);
        if (v := _.changes) try qb.add(alloc, "changes", v);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /build` (supports both Legacy Builder V1 and BuildKit V2).
pub struct BuildImageOptions {
    pub dockerfile: []const u8 = "Dockerfile",
    pub t: ([]const u8)? = null,
    pub extra_hosts: ([]const u8)? = null,
    pub remote: ([]const u8)? = null,
    pub q: bool = false,
    pub nocache: bool = false,
    pub cachefrom: []const []const u8 = [],
    pub pull: bool = false,
    pub rm: bool = true,
    pub forcerm: bool = false,
    pub memory: i64? = null,
    pub memswap: i64? = null,
    pub cpushares: i64? = null,
    pub cpusetcpus: ([]const u8)? = null,
    pub cpuperiod: i64? = null,
    pub cpuquota: i64? = null,
    pub buildargs: []const StringPair = [],
    pub shmsize: i64? = null,
    pub squash: bool = false,
    pub labels: []const StringPair = [],
    pub networkmode: ([]const u8)? = null,
    pub platform: ([]const u8)? = null,
    pub target: ([]const u8)? = null,
    pub outputs: ([]const u8)? = null,
    pub version: BuilderVersion = BuilderVersion.BuilderV1,
    pub session: ([]const u8)? = null,
    pub buildid: ([]const u8)? = null,

    pub static fn defaultOptions(): BuildImageOptions {
        return BuildImageOptions {};
    }

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.dockerfile.len > 0) try qb.add(alloc, "dockerfile", _.dockerfile);
        if (v := _.t) try qb.add(alloc, "t", v);
        if (v := _.extra_hosts) try qb.add(alloc, "extrahosts", v);
        if (v := _.remote) try qb.add(alloc, "remote", v);
        if (_.q) try qb.addBool(alloc, "q", true);
        if (_.nocache) try qb.addBool(alloc, "nocache", true);
        if (_.cachefrom.len > 0) {
            const cj = try serializeStringArrayJsonAlloc(alloc, _.cachefrom);
            defer { unsafe { alloc.free(cj); } }
            try qb.add(alloc, "cachefrom", cj);
        }
        if (_.pull) try qb.addBool(alloc, "pull", true);
        if (!_.rm) try qb.addBool(alloc, "rm", false);
        if (_.forcerm) try qb.addBool(alloc, "forcerm", true);
        if (v := _.memory) try qb.addInt(alloc, "memory", v);
        if (v := _.memswap) try qb.addInt(alloc, "memswap", v);
        if (v := _.cpushares) try qb.addInt(alloc, "cpushares", v);
        if (v := _.cpusetcpus) try qb.add(alloc, "cpusetcpus", v);
        if (v := _.cpuperiod) try qb.addInt(alloc, "cpuperiod", v);
        if (v := _.cpuquota) try qb.addInt(alloc, "cpuquota", v);
        if (_.buildargs.len > 0) {
            const bj = try serializeStringMapJsonAlloc(alloc, _.buildargs);
            defer { unsafe { alloc.free(bj); } }
            try qb.add(alloc, "buildargs", bj);
        }
        if (v := _.shmsize) try qb.addInt(alloc, "shmsize", v);
        if (_.squash) try qb.addBool(alloc, "squash", true);
        if (_.labels.len > 0) {
            const lj = try serializeStringMapJsonAlloc(alloc, _.labels);
            defer { unsafe { alloc.free(lj); } }
            try qb.add(alloc, "labels", lj);
        }
        if (v := _.networkmode) try qb.add(alloc, "networkmode", v);
        if (v := _.platform) try qb.add(alloc, "platform", v);
        if (v := _.target) try qb.add(alloc, "target", v);
        if (v := _.outputs) try qb.add(alloc, "outputs", v);
        try qb.add(alloc, "version", _.version.queryValue());
        if (v := _.session) try qb.add(alloc, "session", v);
        if (v := _.buildid) try qb.add(alloc, "buildid", v);
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /build/prune`.
pub struct PruneBuildOptions {
    pub keep_storage: i64? = null,
    pub all: bool = false,
    pub filters: []const FilterEntry = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (ks := _.keep_storage) try qb.addInt(alloc, "keep-storage", ks);
        if (_.all) try qb.addBool(alloc, "all", true);
        if (_.filters.len > 0) {
            const fj = try serializeFiltersJsonAlloc(alloc, _.filters);
            defer { unsafe { alloc.free(fj); } }
            try qb.add(alloc, "filters", fj);
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `GET /images/get` (export multiple images).
pub struct ExportImagesOptions {
    pub names: []const []const u8 = [],
    pub platform: []const []const u8 = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        let i: usize = 0;
        while (i < _.names.len) {
            try qb.add(alloc, "names", _.names[i]);
            i += 1;
        }
        let j: usize = 0;
        while (j < _.platform.len) {
            try qb.add(alloc, "platform", _.platform[j]);
            j += 1;
        }
        return qb.toOwnedSlice(alloc);
    }
}

/// Query options for `POST /images/load`.
pub struct ImportImageOptions {
    pub quiet: bool = false,
    pub platform: []const []const u8 = [],

    pub fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8 {
        let qb = QueryBuilder.init();
        defer qb.deinit(alloc);
        if (_.quiet) try qb.addBool(alloc, "quiet", true);
        let i: usize = 0;
        while (i < _.platform.len) {
            try qb.add(alloc, "platform", _.platform[i]);
            i += 1;
        }
        return qb.toOwnedSlice(alloc);
    }
}
