const std = @import("std");
import { PushPasswordManagerStrategy, MAX_ANCESTOR_BOXES } from "./types";

pub const PWM_BADGE_MARGIN_RIGHT: f64 = 18.0;
pub const PWM_BADGE_SPACE_WIDTH_PX: f64 = 40.0;
pub const PWM_BADGE_SPACE_WIDTH: []const u8 = "40px";

pub const PASSWORD_MANAGERS_SELECTORS: [4][]const u8 = [
    "[data-lastpass-icon-root]",
    "com-1password-button",
    "[data-dashlanecreated]",
    "[style$=\"2147483647 !important;\"]",
];

pub const OverflowX = enum {
    visible,
    hidden,
    clip,
    scroll,
    auto,
};

pub const DomRect = struct {
    pub left: f64,
    pub top: f64,
    pub right: f64,
    pub bottom: f64,
    pub width: f64,
    pub height: f64,

    pub static fn init(left: f64, top: f64, width: f64, height: f64): DomRect {
        return DomRect{
            left: left,
            top: top,
            right: left + width,
            bottom: top + height,
            width: width,
            height: height,
        };
    }
};

pub const LayoutElement = struct {
    pub id: u32,
    pub rect: DomRect,
    pub clientLeft: f64,
    pub clientWidth: f64,
    pub offsetWidth: f64,
    pub offsetHeight: f64,
    pub overflowX: OverflowX,

    pub static fn init(id: u32, left: f64, top: f64, width: f64, height: f64, overflowX: OverflowX): LayoutElement {
        return LayoutElement{
            id: id,
            rect: DomRect.init(left, top, width, height),
            clientLeft: 0.0,
            clientWidth: width,
            offsetWidth: width,
            offsetHeight: height,
            overflowX: overflowX,
        };
    }
};

pub const LayoutChain = struct {
    pub elements: [MAX_ANCESTOR_BOXES]LayoutElement,
    pub count: usize,
    pub viewportClientWidth: f64,
    pub detectedManagerCount: usize,
    pub elementFromPointId: u32,

    pub static fn init(container: LayoutElement, viewportClientWidth: f64): LayoutChain {
        let chain = LayoutChain{
            elements: undefined,
            count: 1,
            viewportClientWidth: viewportClientWidth,
            detectedManagerCount: 0,
            elementFromPointId: container.id,
        };
        chain.elements[0] = container;
        return chain;
    }

    pub fn pushAncestor(*_, ancestor: LayoutElement) {
        if (_.count < MAX_ANCESTOR_BOXES) {
            _.elements[_.count] = ancestor;
            _.count += 1;
        }
    }
};

pub fn availableBadgeSpace(chain: *const LayoutChain): f64 {
    if (chain.count == 0) return 0.0;
    const containerRight = chain.elements[0].rect.right;
    let i: usize = 0;
    while (i < chain.count) : (i += 1) {
        const el = chain.elements[i];
        if (el.overflowX != .visible) {
            return el.rect.left + el.clientLeft + el.clientWidth - containerRight;
        }
    }
    return chain.viewportClientWidth - containerRight;
}

pub const BadgeProbePoint = struct {
    pub x: f64,
    pub y: f64,
};

pub fn computeBadgeProbePoint(container: LayoutElement): BadgeProbePoint {
    const rightCornerX = container.rect.left + container.offsetWidth;
    const centeredY = container.rect.top + container.offsetHeight / 2.0;
    return BadgeProbePoint{
        x: rightCornerX - PWM_BADGE_MARGIN_RIGHT,
        y: centeredY,
    };
}

pub const PWMBadgeTracker = struct {
    pub strategy: PushPasswordManagerStrategy,
    pub hasPWMBadge: bool,
    pub hasPWMBadgeSpace: bool,
    pub done: bool,
    pub elapsedMs: u32,
    pub lastProbePoint: BadgeProbePoint,

    pub static fn init(strategy: PushPasswordManagerStrategy): PWMBadgeTracker {
        return PWMBadgeTracker{
            strategy: strategy,
            hasPWMBadge: false,
            hasPWMBadgeSpace: false,
            done: false,
            elapsedMs: 0,
            lastProbePoint: BadgeProbePoint{ x: 0.0, y: 0.0 },
        };
    }

    pub fn willPushPWMBadge(): bool {
        if (_.strategy == .none) return false;
        const increaseWidthCase = (_.strategy == .increase_width || _.strategy == .experimental_no_flickering) && _.hasPWMBadge && _.hasPWMBadgeSpace;
        return increaseWidthCase;
    }

    pub fn checkHasSpace(*_, chain: *const LayoutChain) {
        if (_.strategy == .none) return;
        _.hasPWMBadgeSpace = availableBadgeSpace(chain) >= PWM_BADGE_SPACE_WIDTH_PX;
    }

    pub fn trackPWMBadge(*_, chain: *const LayoutChain) {
        if (chain.count == 0 || _.done || _.strategy == .none) return;
        const container = chain.elements[0];
        _.lastProbePoint = computeBadgeProbePoint(container);

        if (chain.detectedManagerCount == 0) {
            if (chain.elementFromPointId == container.id) {
                return;
            }
        }

        _.hasPWMBadgeSpace = availableBadgeSpace(chain) >= PWM_BADGE_SPACE_WIDTH_PX;
        _.hasPWMBadge = true;
        _.done = true;
    }

    pub fn tick(*_, deltaMs: u32, isFocused: bool, chain: *const LayoutChain) {
        if (_.strategy == .none || !isFocused) return;
        const prev = _.elapsedMs;
        _.elapsedMs += deltaMs;
        if (prev == 0) {
            _.trackPWMBadge(chain);
        }
        if (prev < 2000 && _.elapsedMs >= 2000) {
            _.trackPWMBadge(chain);
        }
        if (prev < 5000 && _.elapsedMs >= 5000) {
            _.trackPWMBadge(chain);
        }
        if (_.elapsedMs >= 6000) {
            _.done = true;
        }
    }

    pub fn reset(*_) {
        _.hasPWMBadge = false;
        _.hasPWMBadgeSpace = false;
        _.done = false;
        _.elapsedMs = 0;
    }
};
