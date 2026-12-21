// packages/metro/src/deltaBundler/worker.cp — WorkerFarm job scheduler, Worker transform wrapper,
// and RAM bundle source map with metadata builder.
// Ports:
//   - src/DeltaBundler/Worker.flow.js & Worker.js
//   - src/DeltaBundler/WorkerFarm.js
//   - src/shared/output/RamBundle/buildSourcemapWithMetadata.js
//   - src/shared/output/RamBundle/write-sourcemap.js
//   - src/shared/output/unbundle.js
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    BasicSourceMap,
    IndexSourceMap,
    IndexMapSection,
    Generator,
    GeneratorFlags,
    ToMapOptions,
    appendJsonString,
    serializeBasicSourceMapJson,
} from "../../../metro-source-map/src/index.cp";
import {
    JsTransformerConfig,
    JsTransformOptions,
    TransformFileType,
    transform as workerTransform,
} from "../../../metro-transform-worker/src/index.cp";
import {
    MetroError,
    MetroTransformOptions,
    RamBundleInfo,
    RamModuleEntry,
    RamModuleGroup,
} from "../types.cp";
import { countLines } from "../lib/utils.cp";

// ---------------------------------------------------------------------------
// Worker.flow.js — Single worker execution & error formatting
// ---------------------------------------------------------------------------

pub struct WorkerTransformJob {
    pub filename: []const u8 = "",
    pub source_code: []const u8 = "",
    pub project_root: []const u8 = "/",
    pub is_asset: bool = false,
    pub options: MetroTransformOptions = MetroTransformOptions{},
}

pub struct WorkerTransformOutput {
    pub filename: []const u8 = "",
    pub code: []const u8 = "",
    pub line_count: usize = 1,
    pub dependency_count: usize = 0,
    pub sha1_hex: []const u8 = "",
    pub succeeded: bool = false,
    pub error_message: ([]const u8)? = null,
}

pub struct WorkerErrorInfo {
    pub error_type: []const u8 = "TransformError",
    pub message: []const u8 = "",
    pub filename: []const u8 = "",
    pub line_number: u32 = 0,
    pub column: u32 = 0,
}

pub fn formatWorkerError(allocator: std.mem.Allocator, info: WorkerErrorInfo): ![]u8 {
    if (info.line_number > 0) {
        return try std.fmt.allocPrint(
            allocator,
            "{s} in {s}:{d}:{d}: {s}",
            .{ info.error_type, info.filename, info.line_number, info.column, info.message },
        );
    }
    return try std.fmt.allocPrint(
        allocator,
        "{s} in {s}: {s}",
        .{ info.error_type, info.filename, info.message },
    );
}

/// Execute a single transform job synchronously using metro-transform-worker.
pub fn executeWorkerJob(
    allocator: std.mem.Allocator,
    worker_config: JsTransformerConfig,
    job: WorkerTransformJob,
): !WorkerTransformOutput {
    const file_type = if (job.is_asset)
        TransformFileType.Asset
    else if (strEq(job.options.type_kind, "script"))
        TransformFileType.Script
    else
        TransformFileType.Module;

    const w_opts = JsTransformOptions{
        dev: job.options.dev,
        experimental_import_support: job.options.experimental_import_support,
        hot: job.options.hot,
        inline_platform: job.options.inline_platform,
        inline_requires: job.options.inline_requires,
        minify: job.options.minify,
        platform: job.options.platform ?? "ios",
        file_type: file_type,
        unstable_transform_profile: job.options.unstable_transform_profile,
    };

    const res = workerTransform(
        allocator,
        worker_config,
        job.project_root,
        job.filename,
        job.source_code,
        w_opts,
        null,
    ) catch {
        return WorkerTransformOutput{
            filename: job.filename,
            succeeded: false,
            error_message: "Worker transform failed",
        };
    };

    const out_code: []const u8 = if (res.output.len > 0) res.output[0].data.code else "";
    const lc: usize = if (res.output.len > 0) res.output[0].data.line_count else 0;

    return WorkerTransformOutput{
        filename: job.filename,
        code: out_code,
        line_count: lc,
        dependency_count: res.dependencies.len,
        succeeded: true,
        error_message: null,
    };
}

// ---------------------------------------------------------------------------
// WorkerFarm.js — Worker pool queue, concurrency stats, and batch execution
// ---------------------------------------------------------------------------

pub struct WorkerFarmStats {
    pub max_workers: usize = 4,
    pub jobs_submitted: usize = 0,
    pub jobs_completed: usize = 0,
    pub jobs_failed: usize = 0,
    pub is_ended: bool = false,
}

pub struct WorkerFarm {
    pub worker_config: JsTransformerConfig = JsTransformerConfig{},
    pub stats: WorkerFarmStats = WorkerFarmStats{},
    pub pending_jobs: std.ArrayListUnmanaged(WorkerTransformJob) = std.ArrayListUnmanaged(WorkerTransformJob).empty,

    pub static fn init(worker_config: JsTransformerConfig, max_workers: usize): WorkerFarm {
        return WorkerFarm{
            worker_config: worker_config,
            stats: WorkerFarmStats{
                max_workers: if (max_workers == 0) 1 else max_workers,
            },
            pending_jobs: std.ArrayListUnmanaged(WorkerTransformJob).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pending_jobs.deinit(allocator);
        _.stats.is_ended = true;
    }

    pub fn enqueue(*_, allocator: std.mem.Allocator, job: WorkerTransformJob): !void {
        if (_.stats.is_ended) {
            return MetroError.InternalError;
        }
        try _.pending_jobs.append(allocator, job);
        _.stats.jobs_submitted += 1;
    }

    pub fn transform(*_, allocator: std.mem.Allocator, job: WorkerTransformJob): !WorkerTransformOutput {
        if (_.stats.is_ended) {
            return MetroError.InternalError;
        }
        _.stats.jobs_submitted += 1;
        const out = try executeWorkerJob(allocator, _.worker_config, job);
        if (out.succeeded) {
            _.stats.jobs_completed += 1;
        } else {
            _.stats.jobs_failed += 1;
        }
        return out;
    }

    pub fn drainAll(*_, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(WorkerTransformOutput) {
        let results = std.ArrayListUnmanaged(WorkerTransformOutput).empty;
        errdefer results.deinit(allocator);

        for (job of _.pending_jobs.items) {
            const out = try executeWorkerJob(allocator, _.worker_config, job);
            if (out.succeeded) {
                _.stats.jobs_completed += 1;
            } else {
                _.stats.jobs_failed += 1;
            }
            try results.append(allocator, out);
        }
        _.pending_jobs.clearRetainingCapacity();
        return results;
    }

    pub fn end(*_) {
        _.stats.is_ended = true;
    }
}

// ---------------------------------------------------------------------------
// shared/output/RamBundle/buildSourcemapWithMetadata.js & write-sourcemap.js
// Builds an Index Source Map (sections per startup/lazy module + x_facebook_offsets + x_metro_module_paths)
// ---------------------------------------------------------------------------

pub struct RamSourceMapMetadata {
    pub version: u32 = 3,
    pub x_facebook_offsets: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty,
    pub x_metro_module_paths: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub section_count: usize = 0,
    pub json: []u8 = &.{},

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.x_facebook_offsets.deinit(allocator);
        _.x_metro_module_paths.deinit(allocator);
        if (_.json.len > 0) {
            unsafe { allocator.free(_.json); }
            _.json = &.{};
        }
    }
}

/// Build an Index Source Map with `x_facebook_offsets` and `x_metro_module_paths` for a RAM bundle.
pub fn buildRamSourcemapWithMetadata(
    allocator: std.mem.Allocator,
    info: RamBundleInfo,
    fix_wrapper_offset: bool,
): !RamSourceMapMetadata {
    let meta = RamSourceMapMetadata{};
    errdefer meta.deinit(allocator);

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"version\":3,\"sections\":[");

    let line_offset: usize = 0;
    let first_section = true;

    // Startup sections (pre + startup_modules + post)
    for (m of info.pre.items) {
        if (!first_section) { try out.append(allocator, ','); }
        first_section = false;
        const sec = try formatSimpleSectionJson(allocator, line_offset, m.source_path, m.code);
        defer { unsafe { allocator.free(sec); } }
        try out.appendSlice(allocator, sec);
        line_offset += countLines(m.code);
        meta.section_count += 1;
    }

    for (m of info.startup_modules.items) {
        if (!first_section) { try out.append(allocator, ','); }
        first_section = false;
        const sec = try formatSimpleSectionJson(allocator, line_offset, m.source_path, m.code);
        defer { unsafe { allocator.free(sec); } }
        try out.appendSlice(allocator, sec);
        line_offset += countLines(m.code);
        meta.section_count += 1;
    }

    for (m of info.post.items) {
        if (!first_section) { try out.append(allocator, ','); }
        first_section = false;
        const sec = try formatSimpleSectionJson(allocator, line_offset, m.source_path, m.code);
        defer { unsafe { allocator.free(sec); } }
        try out.appendSlice(allocator, sec);
        line_offset += countLines(m.code);
        meta.section_count += 1;
    }

    // Lazy module sections + offsets table
    const extra_offset: usize = if (fix_wrapper_offset) 1 else 0;
    for (m of info.lazy_modules.items) {
        try meta.x_facebook_offsets.append(allocator, line_offset + extra_offset);
        try meta.x_metro_module_paths.append(allocator, m.source_path);

        if (!first_section) { try out.append(allocator, ','); }
        first_section = false;
        const sec = try formatSimpleSectionJson(allocator, line_offset, m.source_path, m.code);
        defer { unsafe { allocator.free(sec); } }
        try out.appendSlice(allocator, sec);
        line_offset += countLines(m.code);
        meta.section_count += 1;
    }

    try out.appendSlice(allocator, "],\"x_facebook_offsets\":[");
    let off_idx: usize = 0;
    for (off_val of meta.x_facebook_offsets.items) {
        if (off_idx > 0) { try out.append(allocator, ','); }
        const s = try std.fmt.allocPrint(allocator, "{d}", .{off_val});
        defer { unsafe { allocator.free(s); } }
        try out.appendSlice(allocator, s);
        off_idx += 1;
    }

    try out.appendSlice(allocator, "],\"x_metro_module_paths\":[");
    let path_idx: usize = 0;
    for (mp of meta.x_metro_module_paths.items) {
        if (path_idx > 0) { try out.append(allocator, ','); }
        try appendJsonString(allocator, &out, mp);
        path_idx += 1;
    }
    try out.appendSlice(allocator, "]}");

    meta.json = try out.toOwnedSlice(allocator);
    return meta;
}

fn formatSimpleSectionJson(
    allocator: std.mem.Allocator,
    line_offset: usize,
    source_path: []const u8,
    code: []const u8,
): ![]u8 {
    let gen = Generator.init(allocator);
    defer gen.deinit();

    try gen.startFile(source_path, null, null, GeneratorFlags{});
    const lc: i32 = @intCast(countLines(code));
    let ln: i32 = 1;
    while (ln <= lc) : (ln += 1) {
        try gen.addSourceMapping(ln, 0, ln, 0);
    }
    gen.endFile();

    const sm = try gen.toMap(allocator, null, ToMapOptions{});
    const sm_json = try serializeBasicSourceMapJson(allocator, sm);
    defer { unsafe { allocator.free(sm_json); } }

    return try std.fmt.allocPrint(
        allocator,
        "{{\"offset\":{{\"line\":{d},\"column\":0}},\"map\":{s}}}",
        .{ line_offset, sm_json },
    );
}
