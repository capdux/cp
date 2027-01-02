// Cytoscape Animation controller and AnimationQueue (play, pause, stop, reverse, rewind, step)
// Ported from cytoscape/src/animation.mjs & src/core/animation/{index,start,step,step-all}.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Point } from "./math.cp";
import { EasingSpec, easeScalar, easePoint } from "./easings.cp";
import { clampF64 } from "./util.cp";

pub enum AnimationStatus {
    Created,
    Playing,
    Paused,
    Completed,
    Stopped,
}

pub enum AnimationTargetKind {
    CoreViewport,
    Element,
}

pub struct AnimationOptions {
    pub durationMs: f64 = 400.0,
    pub easing: EasingSpec = EasingSpec.linear(),
    pub queue: bool = true,
    pub targetPosition: Point? = null,
    pub targetZoom: f64? = null,
    pub targetPan: Point? = null,
    pub targetOpacity: f64? = null,
    pub targetWidth: f64? = null,
    pub targetHeight: f64? = null,
}

pub struct Animation {
    pub id: u64 = 0,
    pub targetKind: AnimationTargetKind = AnimationTargetKind.Element,
    pub targetElementIdx: usize? = null,
    pub status: AnimationStatus = AnimationStatus.Created,
    pub options: AnimationOptions = AnimationOptions{},
    pub startPosition: Point = Point.zero(),
    pub currentPosition: Point = Point.zero(),
    pub startZoom: f64 = 1.0,
    pub currentZoom: f64 = 1.0,
    pub startPan: Point = Point.zero(),
    pub currentPan: Point = Point.zero(),
    pub startOpacity: f64 = 1.0,
    pub currentOpacity: f64 = 1.0,
    pub elapsedMs: f64 = 0.0,
    pub progressVal: f64 = 0.0,
    pub reversed: bool = false,
    pub stepCount: usize = 0,

    pub static fn initElement(id: u64, elemIdx: usize, startPos: Point, opts: AnimationOptions): Animation {
        return Animation{
            id: id,
            targetKind: AnimationTargetKind.Element,
            targetElementIdx: elemIdx,
            status: AnimationStatus.Created,
            options: opts,
            startPosition: startPos,
            currentPosition: startPos,
        };
    }

    pub static fn initViewport(id: u64, startZoom: f64, startPan: Point, opts: AnimationOptions): Animation {
        return Animation{
            id: id,
            targetKind: AnimationTargetKind.CoreViewport,
            targetElementIdx: null,
            status: AnimationStatus.Created,
            options: opts,
            startZoom: startZoom,
            currentZoom: startZoom,
            startPan: startPan,
            currentPan: startPan,
        };
    }

    pub fn play(*_) {
        if (_.status == AnimationStatus.Completed) {
            _.elapsedMs = 0.0;
            _.progressVal = 0.0;
        }
        _.status = AnimationStatus.Playing;
    }

    pub fn pause(*_) {
        if (_.status == AnimationStatus.Playing) {
            _.status = AnimationStatus.Paused;
        }
    }

    pub fn stop(*_, jumpToEnd: bool) {
        if (jumpToEnd) {
            _.applyProgress(1.0);
            _.status = AnimationStatus.Completed;
        } else {
            _.status = AnimationStatus.Stopped;
        }
    }

    pub fn rewind(*_) {
        _.elapsedMs = 0.0;
        _.applyProgress(0.0);
        if (_.status == AnimationStatus.Completed) {
            _.status = AnimationStatus.Paused;
        }
    }

    pub fn reverse(*_) {
        _.reversed = !_.reversed;
        // Swap start and target endpoints
        if (tp := _.options.targetPosition) {
            const oldStart = _.startPosition;
            _.startPosition = tp;
            _.options.targetPosition = oldStart;
        }
        if (tz := _.options.targetZoom) {
            const oldStart = _.startZoom;
            _.startZoom = tz;
            _.options.targetZoom = oldStart;
        }
        if (tp := _.options.targetPan) {
            const oldStart = _.startPan;
            _.startPan = tp;
            _.options.targetPan = oldStart;
        }
        _.elapsedMs = _.options.durationMs - _.elapsedMs;
        _.progressVal = 1.0 - _.progressVal;
    }

    pub fn playing(): bool {
        return _.status == AnimationStatus.Playing;
    }

    pub fn completed(): bool {
        return _.status == AnimationStatus.Completed;
    }

    pub fn progress(): f64 {
        return _.progressVal;
    }

    pub fn setProgress(*_, p: f64) {
        const clamped = clampF64(p, 0.0, 1.0);
        _.elapsedMs = clamped * _.options.durationMs;
        _.applyProgress(clamped);
    }

    pub fn time(): f64 {
        return _.elapsedMs;
    }

    pub fn setTime(*_, ms: f64) {
        _.elapsedMs = clampF64(ms, 0.0, _.options.durationMs);
        const p = if (_.options.durationMs > 0.0) _.elapsedMs / _.options.durationMs else 1.0;
        _.applyProgress(p);
    }

    pub fn applyProgress(*_, pIn: f64) {
        const p = clampF64(pIn, 0.0, 1.0);
        _.progressVal = p;
        if (tp := _.options.targetPosition) {
            _.currentPosition = easePoint(_.startPosition, tp, p, _.options.easing);
        }
        if (tz := _.options.targetZoom) {
            _.currentZoom = easeScalar(_.startZoom, tz, p, _.options.easing);
        }
        if (tpan := _.options.targetPan) {
            _.currentPan = easePoint(_.startPan, tpan, p, _.options.easing);
        }
        if (top := _.options.targetOpacity) {
            _.currentOpacity = easeScalar(_.startOpacity, top, p, _.options.easing);
        }
    }

    /// Advance animation by `deltaMs`. Returns true if animation is still active, false when finished.
    pub fn step(*_, deltaMs: f64): bool {
        if (_.status != AnimationStatus.Playing) return false;
        _.stepCount += 1;
        _.elapsedMs += deltaMs;
        const dur = _.options.durationMs;
        if (dur <= 0.0 || _.elapsedMs >= dur) {
            _.elapsedMs = dur;
            _.applyProgress(1.0);
            _.status = AnimationStatus.Completed;
            return false;
        }
        const p = clampF64(_.elapsedMs / dur, 0.0, 1.0);
        _.applyProgress(p);
        return true;
    }
}

/// Manager for active and queued animations across elements and viewport.
pub struct AnimationManager {
    pub animations: ManagedVec<Animation> = ManagedVec<Animation>.init(std.heap.page_allocator),
    pub nextId: u64 = 1,

    pub static fn init(): AnimationManager {
        return AnimationManager{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.animations.deinit();
    }

    pub fn enqueueElement(*_, allocator: std.mem.Allocator, elemIdx: usize, startPos: Point, opts: AnimationOptions): !u64 {
        const id = _.nextId;
        _.nextId += 1;
        let anim = Animation.initElement(id, elemIdx, startPos, opts);
        anim.play();
        if (_.animations.capacity() == 0) _.animations.alloc = allocator;
        try _.animations.push(anim);
        return id;
    }

    pub fn enqueueViewport(*_, allocator: std.mem.Allocator, startZoom: f64, startPan: Point, opts: AnimationOptions): !u64 {
        const id = _.nextId;
        _.nextId += 1;
        let anim = Animation.initViewport(id, startZoom, startPan, opts);
        anim.play();
        if (_.animations.capacity() == 0) _.animations.alloc = allocator;
        try _.animations.push(anim);
        return id;
    }

    pub fn getById(*_, id: u64): (*Animation)? {
        let i: usize = 0;
        while (i < _.animations.items.len) {
            if (_.animations.items[i].id == id) return &_.animations.items[i];
            i += 1;
        }
        return null;
    }

    /// Advance all playing animations by `deltaMs`, returning count of active animations stepped.
    pub fn stepAll(*_, deltaMs: f64): usize {
        let stepped: usize = 0;
        let i: usize = 0;
        while (i < _.animations.items.len) {
            if (_.animations.items[i].status == AnimationStatus.Playing) {
                * = _.animations.items[i].step(deltaMs);
                stepped += 1;
            }
            i += 1;
        }
        return stepped;
    }

    pub fn stopAll(*_, clearQueue: bool, jumpToEnd: bool) {
        let i: usize = 0;
        while (i < _.animations.items.len) {
            _.animations.items[i].stop(jumpToEnd);
            i += 1;
        }
        if (clearQueue) {
            _.animations.clearRetainingCapacity();
        }
    }

    pub fn stopForElement(*_, elemIdx: usize, jumpToEnd: bool) {
        let i: usize = 0;
        while (i < _.animations.items.len) {
            if (tidx := _.animations.items[i].targetElementIdx) {
                if (tidx == elemIdx) {
                    _.animations.items[i].stop(jumpToEnd);
                }
            }
            i += 1;
        }
    }

    pub fn isElementAnimated(elemIdx: usize): bool {
        for (anim of _.animations.items) {
            if (anim.status == AnimationStatus.Playing) {
                if (tidx := anim.targetElementIdx) {
                    if (tidx == elemIdx) return true;
                }
            }
        }
        return false;
    }

    pub fn activeCount(): usize {
        let c: usize = 0;
        for (anim of _.animations.items) {
            if (anim.status == AnimationStatus.Playing) c += 1;
        }
        return c;
    }

    pub fn pruneFinished(*_) {
        let i: usize = 0;
        while (i < _.animations.items.len) {
            const st = _.animations.items[i].status;
            if (st == AnimationStatus.Completed || st == AnimationStatus.Stopped) {
                * = _.animations.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }
}
