// SceneChangeDetector, DetectionOptions, DetectionResults, and Y4M header parser.
const std = @import("std");
import { Frame, Plane, ChromaSubsampling, assertPixelType } from "v-frame";
import { Rational32, fastIdiv } from "../math.cp";
import { FrameMEStats } from "../data/motion.cp";
import { VideoDetails } from "../data/frame.cp";
import {
    FAST_THRESHOLD,
    SceneDetectionSpeed,
    ScenecutResult,
    detectScaleFactor,
    runFastScenecut,
} from "./fast.cp";
import { runCostScenecut, evaluateAdaptiveScenecut } from "./standard.cp";

/// Options controlling scene change detection behavior.
pub const DetectionOptions = struct {
    /// Speed/accuracy algorithm selection.
    analysis_speed: SceneDetectionSpeed,
    /// Enable lookahead heuristics to avoid placing keyframes on brief scene flashes.
    detect_flashes: bool,
    /// Minimum distance in frames between two consecutive scene changes.
    min_scenecut_distance: usize?,
    /// Maximum distance in frames between two consecutive scene changes (forced keyframe).
    max_scenecut_distance: usize?,
    /// Number of lookahead frames used when `detect_flashes` is enabled.
    lookahead_distance: usize,

    pub static fn default(): DetectionOptions {
        return DetectionOptions {
            analysis_speed: .Standard,
            detect_flashes: true,
            min_scenecut_distance: null,
            max_scenecut_distance: null,
            lookahead_distance: 5,
        };
    }

    pub static fn fast(): DetectionOptions {
        return DetectionOptions {
            analysis_speed: .Fast,
            detect_flashes: true,
            min_scenecut_distance: null,
            max_scenecut_distance: null,
            lookahead_distance: 5,
        };
    }
};

/// Result pair returned by `SceneChangeDetector.analyzeNextFrame`.
pub const FrameAnalysisResult = struct {
    is_scenecut: bool,
    score: ScenecutResult?,
};

/// Recorded score for a specific frame index.
pub const FrameScoreEntry = struct {
    frameno: usize,
    score: ScenecutResult,
};

/// Aggregate output from analyzing a complete video clip.
pub const DetectionResults = struct {
    allocator: std.mem.Allocator,
    /// 0-indexed frame numbers where scene changes / keyframes were placed.
    scene_changes: std.ArrayListUnmanaged(usize),
    /// Per-frame scenecut scores.
    scores: std.ArrayListUnmanaged(FrameScoreEntry),
    /// Total number of frames processed.
    frame_count: usize,
    /// Average processing speed in frames per second.
    speed: f64,

    pub static fn init(allocator: std.mem.Allocator): DetectionResults {
        return DetectionResults {
            allocator: allocator,
            scene_changes: std.ArrayListUnmanaged(usize).empty,
            scores: std.ArrayListUnmanaged(FrameScoreEntry).empty,
            frame_count: 0,
            speed: 0.0,
        };
    }

    pub fn deinit(*_) {
        _.scene_changes.deinit(_.allocator);
        _.scores.deinit(_.allocator);
    }

    pub fn hasSceneChange(frameno: usize): bool {
        for (sc in _.scene_changes.items) {
            if (sc == frameno) return true;
        }
        return false;
    }

    pub fn scoreForFrame(frameno: usize): ScenecutResult? {
        for (entry in _.scores.items) {
            if (entry.frameno == frameno) return entry.score;
        }
        return null;
    }
};

/// Streaming keyframe / scene change detector operating on `v-frame` `Frame(T)` sequences.
pub fn SceneChangeDetector(comptime T: type): type {
    assertPixelType(T);
    return struct {
        allocator: std.mem.Allocator,
        scene_detection_mode: SceneDetectionSpeed,
        lookahead_offset: usize,
        min_key_frame_interval: usize,
        max_key_frame_interval: usize,
        threshold: f64,
        width: usize,
        height: usize,
        bit_depth: usize,
        frame_rate: Rational32,
        chroma_sampling: ChromaSubsampling,
        scale_factor: usize,
        scaled_pixels: usize,
        deque_offset: usize,
        score_deque: std.ArrayListUnmanaged(ScenecutResult),
        downscaled_buf0: (Plane(T))?,
        downscaled_buf1: (Plane(T))?,
        frame_me_stats: FrameMEStats?,
        cache_enabled: bool,

        const Self = @This();

        pub static fn new(
            allocator: std.mem.Allocator,
            width: usize,
            height: usize,
            bit_depth: usize,
            frame_rate: Rational32,
            chroma_sampling: ChromaSubsampling,
            lookahead_distance: usize,
            scene_detection_mode: SceneDetectionSpeed,
            min_key_frame_interval: usize,
            max_key_frame_interval: usize,
        ): Self {
            const scale_factor = detectScaleFactor(width, height, scene_detection_mode);
            const lookahead_offset: usize = if (lookahead_distance >= 5) 5 else 0;
            const scaled_pixels: usize = if (scene_detection_mode == .Fast)
                @max(@as(usize, 1), fastIdiv(height, scale_factor) * fastIdiv(width, scale_factor))
            else
                1;
            const threshold = FAST_THRESHOLD * @as(f64, @floatFromInt(bit_depth)) / 8.0;

            return Self {
                allocator: allocator,
                scene_detection_mode: scene_detection_mode,
                lookahead_offset: lookahead_offset,
                min_key_frame_interval: min_key_frame_interval,
                max_key_frame_interval: max_key_frame_interval,
                threshold: threshold,
                width: width,
                height: height,
                bit_depth: bit_depth,
                frame_rate: frame_rate,
                chroma_sampling: chroma_sampling,
                scale_factor: scale_factor,
                scaled_pixels: scaled_pixels,
                deque_offset: lookahead_offset,
                score_deque: std.ArrayListUnmanaged(ScenecutResult).empty,
                downscaled_buf0: null,
                downscaled_buf1: null,
                frame_me_stats: null,
                cache_enabled: false,
            };
        }

        pub static fn fromDetails(
            allocator: std.mem.Allocator,
            details: VideoDetails,
            opts: DetectionOptions,
        ): Self {
            return Self.new(
                allocator,
                details.width,
                details.height,
                @intCast(details.bit_depth),
                details.timeBase(),
                details.chroma_sampling,
                if (opts.detect_flashes) opts.lookahead_distance else 1,
                opts.analysis_speed,
                opts.min_scenecut_distance orelse 0,
                opts.max_scenecut_distance orelse @as(usize, std.math.maxInt(u32)),
            );
        }

        pub fn deinit(*_) {
            _.score_deque.deinit(_.allocator);
            if (_.downscaled_buf0 != null) _.downscaled_buf0.?.deinit();
            if (_.downscaled_buf1 != null) _.downscaled_buf1.?.deinit();
            if (_.frame_me_stats != null) _.frame_me_stats.?.deinit();
        }

        pub fn enableCache(*_) {
            _.cache_enabled = true;
        }

        /// Evaluates min/max keyframe interval overrides.
        /// Returns `true` if forced keyframe (`distance >= max`), `false` if suppressed (`distance < min`),
        /// or `null` if content analysis should decide.
        pub fn handleMinMaxIntervals(distance: usize): bool? {
            if (distance < _.min_key_frame_interval) return false;
            if (distance >= _.max_key_frame_interval) return true;
            return null;
        }

        /// Analyzes the transition from `frame_set[0]` to `frame_set[1]` (with optional lookahead
        /// frames in `frame_set[2..]`), returning whether `input_frameno` is a scene cut and its score.
        pub fn analyzeNextFrame(
            *_,
            frame_set: []const *const Frame(T),
            input_frameno: usize,
            previous_keyframe: usize,
        ): !FrameAnalysisResult {
            const distance = if (input_frameno >= previous_keyframe) input_frameno - previous_keyframe else 0;
            if (frame_set.len < 2) {
                return FrameAnalysisResult { is_scenecut: false, score: null };
            }

            if (_.scene_detection_mode == .None) {
                if (forced := _.handleMinMaxIntervals(distance)) {
                    return FrameAnalysisResult { is_scenecut: forced, score: null };
                }
                return FrameAnalysisResult { is_scenecut: false, score: null };
            }

            const score = switch (_.scene_detection_mode) {
                .Fast => runFastScenecut(
                    T,
                    _.allocator,
                    frame_set[0],
                    frame_set[1],
                    _.scale_factor,
                    _.scaled_pixels,
                    _.threshold,
                    &_.downscaled_buf0,
                    &_.downscaled_buf1,
                )?,
                .Standard => runCostScenecut(
                    T,
                    _.allocator,
                    frame_set[0],
                    frame_set[1],
                    _.width,
                    _.height,
                    _.bit_depth,
                    _.frame_rate,
                    _.chroma_sampling,
                    &_.frame_me_stats,
                )?,
                .None => ScenecutResult.zero(_.threshold),
            };

            _.score_deque.append(_.allocator, score)?;
            const max_deque = 5 + _.lookahead_offset + 1;
            if (_.score_deque.items.len > max_deque) {
                * = _.score_deque.orderedRemove(0);
            }

            if (forced := _.handleMinMaxIntervals(distance)) {
                return FrameAnalysisResult { is_scenecut: forced, score: score };
            }

            let is_cut = false;
            if (_.scene_detection_mode == .Fast) {
                is_cut = score.inter_cost >= score.threshold;
            } else {
                const idx = _.score_deque.items.len - 1;
                is_cut = evaluateAdaptiveScenecut(_.score_deque.items, idx, 0);
            }

            return FrameAnalysisResult {
                is_scenecut: is_cut,
                score: score,
            };
        }
    };
}

/// Runs scene change detection across an in-memory slice of `v-frame` `Frame(T)` frames.
pub fn detectSceneChanges(
    comptime T: type,
    allocator: std.mem.Allocator,
    frames: []const Frame(T),
    details: VideoDetails,
    opts: DetectionOptions,
): !DetectionResults {
    assertPixelType(T);
    let results = DetectionResults.init(allocator);
    errdefer results.deinit();

    if (frames.len == 0) return results;

    let detector = SceneChangeDetector(T).fromDetails(allocator, details, opts);
    defer detector.deinit();

    results.scene_changes.append(allocator, 0)?;
    let last_keyframe: usize = 0;

    let i: usize = 1;
    while (i < frames.len) {
        const pair: [2]*const Frame(T) = [&frames[i - 1], &frames[i]];
        const res = detector.analyzeNextFrame(&pair, i, last_keyframe)?;
        if (sc := res.score) {
            results.scores.append(allocator, FrameScoreEntry { frameno: i, score: sc })?;
        }
        if (res.is_scenecut) {
            results.scene_changes.append(allocator, i)?;
            last_keyframe = i;
        }
        i += 1;
    }

    results.frame_count = frames.len;
    results.speed = @floatFromInt(frames.len);
    return results;
}

/// Parsed YUV4MPEG2 (`YUV4MPEG2 W... H... F... C...`) stream header.
pub const Y4mHeader = struct {
    width: usize,
    height: usize,
    frame_rate: Rational32,
    chroma_sampling: ChromaSubsampling,
    bit_depth: u8,
};

/// Parses a YUV4MPEG2 header line (e.g. `"YUV4MPEG2 W1920 H1080 F30000:1001 Ip C420jpeg"`).
pub fn parseY4mHeader(line: []const u8): !Y4mHeader {
    const trimmed = std.mem.trim(u8, line, " \t\r\n");
    if (!std.mem.startsWith(u8, trimmed, "YUV4MPEG2")) return error.InvalidY4mHeader;

    let width: usize = 0;
    let height: usize = 0;
    let fps = Rational32.new(30, 1);
    let chroma = ChromaSubsampling.Yuv420;
    let bit_depth: u8 = 8;

    let tokens = std.mem.tokenizeScalar(u8, trimmed, ' ');
    * = tokens.next(); // "YUV4MPEG2"
    while (tok := tokens.next()) {
        if (tok.len < 2) continue;
        const tag = tok[0];
        const val = tok[1..];
        if (tag == 'W') {
            width = std.fmt.parseInt(usize, val, 10) catch return error.InvalidY4mHeader;
        } else if (tag == 'H') {
            height = std.fmt.parseInt(usize, val, 10) catch return error.InvalidY4mHeader;
        } else if (tag == 'F') {
            if (colon := std.mem.indexOfScalar(u8, val, ':')) {
                const n = std.fmt.parseInt(i32, val[0..colon], 10) catch return error.InvalidY4mHeader;
                const d = std.fmt.parseInt(i32, val[colon + 1 ..], 10) catch return error.InvalidY4mHeader;
                fps = Rational32.new(n, d);
            }
        } else if (tag == 'C') {
            if (std.mem.startsWith(u8, val, "420")) {
                chroma = .Yuv420;
            } else if (std.mem.startsWith(u8, val, "422")) {
                chroma = .Yuv422;
            } else if (std.mem.startsWith(u8, val, "444")) {
                chroma = .Yuv444;
            } else if (std.mem.startsWith(u8, val, "mono")) {
                chroma = .Monochrome;
            }
            if (std.mem.indexOf(u8, val, "p10") != null) {
                bit_depth = 10;
            } else if (std.mem.indexOf(u8, val, "p12") != null) {
                bit_depth = 12;
            } else if (std.mem.indexOf(u8, val, "p16") != null) {
                bit_depth = 16;
            }
        }
    }

    if (width == 0 or height == 0) return error.InvalidY4mHeader;
    return Y4mHeader {
        width: width,
        height: height,
        frame_rate: fps,
        chroma_sampling: chroma,
        bit_depth: bit_depth,
    };
}
