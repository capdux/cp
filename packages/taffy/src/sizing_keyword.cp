// Source: 1:1 port from vendor/taffy/src/compute/common/sizing_keyword.rs
// Shared resolution logic for CSS intrinsic sizing keywords
// (`min-content`, `max-content`, `fit-content`, `fit-content(...)`, and `stretch`).
//
// Shared resolution logic for sizing keywords (`min-content`, `max-content`, `fit-content`,
// `fit-content(...)`, and `stretch`) on the `width`/`height` style properties

import { Size, Rect, AvailableSpace, f32Max, resolveOrZero } from "./geometry.cp";
import { NodeId, SizingMode } from "./store.cp";
import { AbsoluteAxis, measureChildSize, measureChildSizeBoth } from "./traits.cp";

/// CSS sizing keyword discriminant for width/height properties.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SizingKeywordKind {
    None,
    MinContent,
    MaxContent,
    FitContent,
    FitContentPx,
    FitContentPercent,
    Stretch,
}

/// Represents an optional CSS sizing keyword value on a single axis.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizingKeyword {
    kind: SizingKeywordKind = .None;
    value: f32 = 0.0;

    static fn none(): SizingKeyword {
        return SizingKeyword{ kind: .None, value: 0.0 };
    }

    static fn minContent(): SizingKeyword {
        return SizingKeyword{ kind: .MinContent, value: 0.0 };
    }

    static fn maxContent(): SizingKeyword {
        return SizingKeyword{ kind: .MaxContent, value: 0.0 };
    }

    static fn fitContent(): SizingKeyword {
        return SizingKeyword{ kind: .FitContent, value: 0.0 };
    }

    static fn fitContentPx(px: f32): SizingKeyword {
        return SizingKeyword{ kind: .FitContentPx, value: px };
    }

    static fn fitContentPercent(pct: f32): SizingKeyword {
        return SizingKeyword{ kind: .FitContentPercent, value: pct };
    }

    static fn stretch(): SizingKeyword {
        return SizingKeyword{ kind: .Stretch, value: 0.0 };
    }

    fn isKeyword(): bool {
        return _.kind != .None;
    }
}

/// Resolution mode discriminant for a sizing keyword.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SizingKeywordResolutionKind {
    // The size is the result of measuring the item under the given available space constraint
    Measure,
    // The size resolves to an exact value without measuring the item
    Exact,
}

/// How a sizing keyword resolves to a used size:
/// - `Measure`: measure the item under the given `available_space` constraint
/// - `Exact`: resolves to `exact_value` directly without measuring
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizingKeywordResolution {
    kind: SizingKeywordResolutionKind = .Exact;
    available_space: AvailableSpace = AvailableSpace.maxContent();
    exact_value: f32 = 0.0;

    // The size is the result of measuring the item under the given available space constraint
    static fn measure(avail: AvailableSpace): SizingKeywordResolution {
        return SizingKeywordResolution{
            kind: .Measure,
            available_space: avail,
            exact_value: 0.0,
        };
    }

    // The size resolves to an exact value without measuring the item
    static fn exact(val: f32): SizingKeywordResolution {
        return SizingKeywordResolution{
            kind: .Exact,
            available_space: AvailableSpace.maxContent(),
            exact_value: val,
        };
    }

    fn isMeasure(): bool {
        return _.kind == .Measure;
    }

    fn isExact(): bool {
        return _.kind == .Exact;
    }
}

/// Resolve an item's sizing keyword in one axis (`min-content`, `max-content`,
/// `fit-content`, `fit-content(...)`, or `stretch`).
///
/// - `stretch_size`: size the item would take if stretched to fill available space minus margins.
/// - `percent_resolution_basis`: basis that percentages resolve against in this axis.
///
/// Returns `null` if `keyword` is `.None` or cannot be resolved in the current context.
// Resolve an item's size style in one axis if it is a sizing keyword (`min-content`,
// `max-content`, `fit-content`, `fit-content(...)`, or `stretch`).
//
// - `stretch_size` is the size the item would take if stretched to fill the available space
//   (available space minus margins). Used by `fit-content` and `stretch`.
// - `percent_resolution_basis` is the size that percentages resolve against in this axis.
//   Used by `fit-content(<percentage>)`.
//
// Returns `None` if the size style is not a sizing keyword, or if it cannot
// be resolved in the current context (in which case it behaves as `auto`).
pub fn resolveSizingKeyword(
    keyword: SizingKeyword,
    stretch_size: f32?,
    percent_resolution_basis: f32?
): SizingKeywordResolution? {
    switch (keyword.kind) {
        .MinContent => return SizingKeywordResolution.measure(AvailableSpace.minContent()),
        .MaxContent => return SizingKeywordResolution.measure(AvailableSpace.maxContent()),
        .FitContentPx => return SizingKeywordResolution.measure(AvailableSpace.definite(keyword.value)),
        .FitContentPercent => {
            if (basis := percent_resolution_basis) {
                return SizingKeywordResolution.measure(AvailableSpace.definite(basis * keyword.value));
            }
            return null;
        },
        .FitContent => {
            if (sz := stretch_size) {
                return SizingKeywordResolution.measure(AvailableSpace.definite(sz));
            }
            return null;
        },
        .Stretch => {
            if (sz := stretch_size) {
                return SizingKeywordResolution.exact(sz);
            }
            return null;
        },
        .None => return null,
    }
}

/// Resolve sizing keywords on an absolutely positioned item, filling in the corresponding
/// `known_dimensions` axes.
///
/// - `area_size`: size of the item's containing block (which insets and percentages resolve against).
/// - `inset`: resolved insets of the item (optional per edge).
/// - `margin`: resolved margins of the item (optional per edge).
// Resolve the sizing keywords (`min-content`, `max-content`, `fit-content`, `fit-content(...)`,
// and `stretch`) on the size styles of an absolutely positioned item, filling in the
// corresponding `known_dimensions` axes.
//
// - `area_size` is the size of the item's containing block (which insets and percentages
//   resolve against).
// - The stretch size in each axis is the containing block minus the item's insets and margins
//   in that axis.
// If both axes need to be measured then resolve them with a single measurement pass.
pub fn resolveAbsoluteSizingKeywords(
    comptime Tree: type,
    tree: *Tree,
    node: NodeId,
    known_dimensions: *Size<f32?>,
    keyword_size: Size<SizingKeyword>,
    area_size: Size<f32>,
    inset: Rect<f32?>,
    margin: Rect<f32?>,
    sizing_mode: SizingMode
) {
    const stretch_w = f32Max(
        area_size.width
            - resolveOrZero(inset.left)
            - resolveOrZero(inset.right)
            - resolveOrZero(margin.left)
            - resolveOrZero(margin.right),
        0.0
    );
    const stretch_h = f32Max(
        area_size.height
            - resolveOrZero(inset.top)
            - resolveOrZero(inset.bottom)
            - resolveOrZero(margin.top)
            - resolveOrZero(margin.bottom),
        0.0
    );

    let keyword_width: SizingKeywordResolution? = null;
    if (known_dimensions.width == null) {
        keyword_width = resolveSizingKeyword(keyword_size.width, stretch_w, area_size.width);
    }

    let keyword_height: SizingKeywordResolution? = null;
    if (known_dimensions.height == null) {
        keyword_height = resolveSizingKeyword(keyword_size.height, stretch_h, area_size.height);
    }

    // If both axes need measuring, resolve them with a single measureChildSizeBoth call.
    if (kw_w := keyword_width) {
        if (kw_h := keyword_height) {
            if (kw_w.isMeasure() && kw_h.isMeasure()) {
                const measured = measureChildSizeBoth(
                    Tree,
                    tree,
                    node,
                    null,
                    null,
                    area_size.width,
                    area_size.height,
                    kw_w.available_space,
                    kw_h.available_space,
                    sizing_mode
                );
                known_dimensions.width = measured.width;
                known_dimensions.height = measured.height;
                return;
            }
        }
    }

    if (kw_w := keyword_width) {
        if (kw_w.isExact()) {
            known_dimensions.width = kw_w.exact_value;
        } else {
            known_dimensions.width = measureChildSize(
                Tree,
                tree,
                node,
                known_dimensions.width,
                known_dimensions.height,
                area_size.width,
                area_size.height,
                kw_w.available_space,
                AvailableSpace.definite(stretch_h),
                sizing_mode,
                AbsoluteAxis.Horizontal
            );
        }
    }

    if (kw_h := keyword_height) {
        if (kw_h.isExact()) {
            known_dimensions.height = kw_h.exact_value;
        } else {
            let avail_w = AvailableSpace.definite(stretch_w);
            if (kw := known_dimensions.width) {
                avail_w = AvailableSpace.definite(kw);
            }
            known_dimensions.height = measureChildSize(
                Tree,
                tree,
                node,
                known_dimensions.width,
                known_dimensions.height,
                area_size.width,
                area_size.height,
                avail_w,
                kw_h.available_space,
                sizing_mode,
                AbsoluteAxis.Vertical
            );
        }
    }
}
