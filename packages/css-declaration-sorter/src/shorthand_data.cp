// Upstream: src/core/shorthand-data.mjs
pub struct ShorthandEntry {
    pub shorthand: []const u8,
    pub longhands: []const ([]const u8),
}

const LH_0: [9]([]const u8) = [
    "animation-duration",
    "animation-timing-function",
    "animation-delay",
    "animation-iteration-count",
    "animation-direction",
    "animation-fill-mode",
    "animation-play-state",
    "animation-name",
    "animation-timeline",
];
const LH_1: [2]([]const u8) = [
    "animation-range-start",
    "animation-range-end",
];
const LH_2: [8]([]const u8) = [
    "background-image",
    "background-position",
    "background-size",
    "background-repeat",
    "background-attachment",
    "background-origin",
    "background-clip",
    "background-color",
];
const LH_3: [2]([]const u8) = [
    "column-width",
    "column-count",
];
const LH_4: [3]([]const u8) = [
    "column-rule-width",
    "column-rule-style",
    "column-rule-color",
];
const LH_5: [4]([]const u8) = [
    "contain-intrinsic-inline-size",
    "contain-intrinsic-block-size",
    "contain-intrinsic-width",
    "contain-intrinsic-height",
];
const LH_6: [2]([]const u8) = [
    "contain-intrinsic-width",
    "contain-intrinsic-height",
];
const LH_7: [2]([]const u8) = [
    "contain-intrinsic-width",
    "contain-intrinsic-height",
];
const LH_8: [3]([]const u8) = [
    "flex-grow",
    "flex-shrink",
    "flex-basis",
];
const LH_9: [2]([]const u8) = [
    "flex-direction",
    "flex-wrap",
];
const LH_10: [7]([]const u8) = [
    "font-style",
    "font-variant",
    "font-weight",
    "font-stretch",
    "font-size",
    "font-family",
    "line-height",
];
const LH_11: [2]([]const u8) = [
    "column-gap",
    "row-gap",
];
const LH_12: [8]([]const u8) = [
    "grid-template-rows",
    "grid-template-columns",
    "grid-template-areas",
    "grid-auto-rows",
    "grid-auto-columns",
    "grid-auto-flow",
    "column-gap",
    "row-gap",
];
const LH_13: [4]([]const u8) = [
    "grid-row-start",
    "grid-column-start",
    "grid-row-end",
    "grid-column-end",
];
const LH_14: [2]([]const u8) = [
    "grid-column-start",
    "grid-column-end",
];
const LH_15: [2]([]const u8) = [
    "grid-row-start",
    "grid-row-end",
];
const LH_16: [3]([]const u8) = [
    "grid-template-columns",
    "grid-template-rows",
    "grid-template-areas",
];
const LH_17: [3]([]const u8) = [
    "list-style-type",
    "list-style-position",
    "list-style-image",
];
const LH_18: [5]([]const u8) = [
    "offset-anchor",
    "offset-distance",
    "offset-path",
    "offset-position",
    "offset-rotate",
];
const LH_19: [10]([]const u8) = [
    "padding-block",
    "padding-block-start",
    "padding-block-end",
    "padding-inline",
    "padding-inline-start",
    "padding-inline-end",
    "padding-top",
    "padding-right",
    "padding-bottom",
    "padding-left",
];
const LH_20: [6]([]const u8) = [
    "padding-block-start",
    "padding-block-end",
    "padding-top",
    "padding-right",
    "padding-bottom",
    "padding-left",
];
const LH_21: [3]([]const u8) = [
    "padding-top",
    "padding-right",
    "padding-left",
];
const LH_22: [3]([]const u8) = [
    "padding-right",
    "padding-bottom",
    "padding-left",
];
const LH_23: [6]([]const u8) = [
    "padding-inline-start",
    "padding-inline-end",
    "padding-top",
    "padding-right",
    "padding-bottom",
    "padding-left",
];
const LH_24: [3]([]const u8) = [
    "padding-top",
    "padding-right",
    "padding-left",
];
const LH_25: [3]([]const u8) = [
    "padding-right",
    "padding-bottom",
    "padding-left",
];
const LH_26: [2]([]const u8) = [
    "position-try-order",
    "position-try-fallbacks",
];
const LH_27: [2]([]const u8) = [
    "scroll-timeline-name",
    "scroll-timeline-axis",
];
const LH_28: [10]([]const u8) = [
    "margin-block",
    "margin-block-start",
    "margin-block-end",
    "margin-inline",
    "margin-inline-start",
    "margin-inline-end",
    "margin-top",
    "margin-right",
    "margin-bottom",
    "margin-left",
];
const LH_29: [6]([]const u8) = [
    "margin-block-start",
    "margin-block-end",
    "margin-top",
    "margin-right",
    "margin-bottom",
    "margin-left",
];
const LH_30: [6]([]const u8) = [
    "margin-inline-start",
    "margin-inline-end",
    "margin-top",
    "margin-right",
    "margin-bottom",
    "margin-left",
];
const LH_31: [4]([]const u8) = [
    "margin-top",
    "margin-right",
    "margin-bottom",
    "margin-left",
];
const LH_32: [4]([]const u8) = [
    "margin-top",
    "margin-right",
    "margin-bottom",
    "margin-left",
];
const LH_33: [3]([]const u8) = [
    "marker-start",
    "marker-mid",
    "marker-end",
];
const LH_34: [3]([]const u8) = [
    "view-timeline-name",
    "view-timeline-axis",
    "view-timeline-inset",
];
const LH_35: [43]([]const u8) = [
    "border-top",
    "border-right",
    "border-bottom",
    "border-left",
    "border-width",
    "border-style",
    "border-color",
    "border-top-width",
    "border-right-width",
    "border-bottom-width",
    "border-left-width",
    "border-inline-start-width",
    "border-inline-end-width",
    "border-block-start-width",
    "border-block-end-width",
    "border-top-style",
    "border-right-style",
    "border-bottom-style",
    "border-left-style",
    "border-inline-start-style",
    "border-inline-end-style",
    "border-block-start-style",
    "border-block-end-style",
    "border-top-color",
    "border-right-color",
    "border-bottom-color",
    "border-left-color",
    "border-inline-start-color",
    "border-inline-end-color",
    "border-block-start-color",
    "border-block-end-color",
    "border-block",
    "border-block-start",
    "border-block-end",
    "border-block-width",
    "border-block-style",
    "border-block-color",
    "border-inline",
    "border-inline-start",
    "border-inline-end",
    "border-inline-width",
    "border-inline-style",
    "border-inline-color",
];
const LH_36: [6]([]const u8) = [
    "border-width",
    "border-style",
    "border-color",
    "border-top-width",
    "border-top-style",
    "border-top-color",
];
const LH_37: [6]([]const u8) = [
    "border-width",
    "border-style",
    "border-color",
    "border-right-width",
    "border-right-style",
    "border-right-color",
];
const LH_38: [6]([]const u8) = [
    "border-width",
    "border-style",
    "border-color",
    "border-bottom-width",
    "border-bottom-style",
    "border-bottom-color",
];
const LH_39: [6]([]const u8) = [
    "border-width",
    "border-style",
    "border-color",
    "border-left-width",
    "border-left-style",
    "border-left-color",
];
const LH_40: [8]([]const u8) = [
    "border-top-color",
    "border-bottom-color",
    "border-left-color",
    "border-right-color",
    "border-inline-start-color",
    "border-inline-end-color",
    "border-block-start-color",
    "border-block-end-color",
];
const LH_41: [8]([]const u8) = [
    "border-top-width",
    "border-bottom-width",
    "border-left-width",
    "border-right-width",
    "border-inline-start-width",
    "border-inline-end-width",
    "border-block-start-width",
    "border-block-end-width",
];
const LH_42: [8]([]const u8) = [
    "border-top-style",
    "border-bottom-style",
    "border-left-style",
    "border-right-style",
    "border-inline-start-style",
    "border-inline-end-style",
    "border-block-start-style",
    "border-block-end-style",
];
const LH_43: [8]([]const u8) = [
    "border-top-right-radius",
    "border-top-left-radius",
    "border-bottom-right-radius",
    "border-bottom-left-radius",
    "border-end-end-radius",
    "border-end-start-radius",
    "border-start-end-radius",
    "border-start-start-radius",
];
const LH_44: [8]([]const u8) = [
    "border-block-start",
    "border-block-end",
    "border-block-width",
    "border-width",
    "border-block-style",
    "border-style",
    "border-block-color",
    "border-color",
];
const LH_45: [6]([]const u8) = [
    "border-block-start-width",
    "border-width",
    "border-block-start-style",
    "border-style",
    "border-block-start-color",
    "border-color",
];
const LH_46: [6]([]const u8) = [
    "border-block-end-width",
    "border-width",
    "border-block-end-style",
    "border-style",
    "border-block-end-color",
    "border-color",
];
const LH_47: [8]([]const u8) = [
    "border-inline-start",
    "border-inline-end",
    "border-inline-width",
    "border-width",
    "border-inline-style",
    "border-style",
    "border-inline-color",
    "border-color",
];
const LH_48: [6]([]const u8) = [
    "border-inline-start-width",
    "border-width",
    "border-inline-start-style",
    "border-style",
    "border-inline-start-color",
    "border-color",
];
const LH_49: [6]([]const u8) = [
    "border-inline-end-width",
    "border-width",
    "border-inline-end-style",
    "border-style",
    "border-inline-end-color",
    "border-color",
];
const LH_50: [5]([]const u8) = [
    "border-image-source",
    "border-image-slice",
    "border-image-width",
    "border-image-outset",
    "border-image-repeat",
];
const LH_51: [8]([]const u8) = [
    "mask-image",
    "mask-mode",
    "mask-position",
    "mask-size",
    "mask-repeat",
    "mask-origin",
    "mask-clip",
    "mask-composite",
];
const LH_52: [2]([]const u8) = [
    "width",
    "height",
];
const LH_53: [2]([]const u8) = [
    "width",
    "height",
];
const LH_54: [2]([]const u8) = [
    "max-width",
    "max-height",
];
const LH_55: [2]([]const u8) = [
    "max-width",
    "max-height",
];
const LH_56: [2]([]const u8) = [
    "min-width",
    "min-height",
];
const LH_57: [2]([]const u8) = [
    "min-width",
    "min-height",
];
const LH_58: [10]([]const u8) = [
    "inset-block",
    "inset-block-start",
    "inset-block-end",
    "inset-inline",
    "inset-inline-start",
    "inset-inline-end",
    "top",
    "right",
    "bottom",
    "left",
];
const LH_59: [6]([]const u8) = [
    "inset-block-start",
    "inset-block-end",
    "top",
    "right",
    "bottom",
    "left",
];
const LH_60: [6]([]const u8) = [
    "inset-inline-start",
    "inset-inline-end",
    "top",
    "right",
    "bottom",
    "left",
];
const LH_61: [3]([]const u8) = [
    "outline-color",
    "outline-style",
    "outline-width",
];
const LH_62: [4]([]const u8) = [
    "overflow-block",
    "overflow-inline",
    "overflow-x",
    "overflow-y",
];
const LH_63: [4]([]const u8) = [
    "overscroll-behavior-block",
    "overscroll-behavior-inline",
    "overscroll-behavior-x",
    "overscroll-behavior-y",
];
const LH_64: [2]([]const u8) = [
    "align-content",
    "justify-content",
];
const LH_65: [2]([]const u8) = [
    "align-items",
    "justify-items",
];
const LH_66: [2]([]const u8) = [
    "align-self",
    "justify-self",
];
const LH_67: [2]([]const u8) = [
    "text-box-trim",
    "text-box-edge",
];
const LH_68: [3]([]const u8) = [
    "text-decoration-color",
    "text-decoration-style",
    "text-decoration-line",
];
const LH_69: [2]([]const u8) = [
    "text-wrap-mode",
    "text-wrap-style",
];
const LH_70: [3]([]const u8) = [
    "white-space-collapse",
    "text-wrap-mode",
    "text-wrap",
];
const LH_71: [4]([]const u8) = [
    "transition-delay",
    "transition-duration",
    "transition-property",
    "transition-timing-function",
];
const LH_72: [2]([]const u8) = [
    "text-emphasis-style",
    "text-emphasis-color",
];
const LH_73: [4]([]const u8) = [
    "font-synthesis-weight",
    "font-synthesis-style",
    "font-synthesis-small-caps",
    "font-synthesis-position",
];
const LH_74: [2]([]const u8) = [
    "-webkit-text-stroke-color",
    "-webkit-text-stroke-width",
];

pub const SHORTHAND_DATA: [75]ShorthandEntry = [
    ShorthandEntry{ shorthand: "animation", longhands: LH_0[0..] },
    ShorthandEntry{ shorthand: "animation-range", longhands: LH_1[0..] },
    ShorthandEntry{ shorthand: "background", longhands: LH_2[0..] },
    ShorthandEntry{ shorthand: "columns", longhands: LH_3[0..] },
    ShorthandEntry{ shorthand: "column-rule", longhands: LH_4[0..] },
    ShorthandEntry{ shorthand: "contain-intrinsic-size", longhands: LH_5[0..] },
    ShorthandEntry{ shorthand: "contain-intrinsic-inline-size", longhands: LH_6[0..] },
    ShorthandEntry{ shorthand: "contain-intrinsic-block-size", longhands: LH_7[0..] },
    ShorthandEntry{ shorthand: "flex", longhands: LH_8[0..] },
    ShorthandEntry{ shorthand: "flex-flow", longhands: LH_9[0..] },
    ShorthandEntry{ shorthand: "font", longhands: LH_10[0..] },
    ShorthandEntry{ shorthand: "gap", longhands: LH_11[0..] },
    ShorthandEntry{ shorthand: "grid", longhands: LH_12[0..] },
    ShorthandEntry{ shorthand: "grid-area", longhands: LH_13[0..] },
    ShorthandEntry{ shorthand: "grid-column", longhands: LH_14[0..] },
    ShorthandEntry{ shorthand: "grid-row", longhands: LH_15[0..] },
    ShorthandEntry{ shorthand: "grid-template", longhands: LH_16[0..] },
    ShorthandEntry{ shorthand: "list-style", longhands: LH_17[0..] },
    ShorthandEntry{ shorthand: "offset", longhands: LH_18[0..] },
    ShorthandEntry{ shorthand: "padding", longhands: LH_19[0..] },
    ShorthandEntry{ shorthand: "padding-block", longhands: LH_20[0..] },
    ShorthandEntry{ shorthand: "padding-block-start", longhands: LH_21[0..] },
    ShorthandEntry{ shorthand: "padding-block-end", longhands: LH_22[0..] },
    ShorthandEntry{ shorthand: "padding-inline", longhands: LH_23[0..] },
    ShorthandEntry{ shorthand: "padding-inline-start", longhands: LH_24[0..] },
    ShorthandEntry{ shorthand: "padding-inline-end", longhands: LH_25[0..] },
    ShorthandEntry{ shorthand: "position-try", longhands: LH_26[0..] },
    ShorthandEntry{ shorthand: "scroll-timeline", longhands: LH_27[0..] },
    ShorthandEntry{ shorthand: "margin", longhands: LH_28[0..] },
    ShorthandEntry{ shorthand: "margin-block", longhands: LH_29[0..] },
    ShorthandEntry{ shorthand: "margin-inline", longhands: LH_30[0..] },
    ShorthandEntry{ shorthand: "margin-inline-start", longhands: LH_31[0..] },
    ShorthandEntry{ shorthand: "margin-inline-end", longhands: LH_32[0..] },
    ShorthandEntry{ shorthand: "marker", longhands: LH_33[0..] },
    ShorthandEntry{ shorthand: "view-timeline", longhands: LH_34[0..] },
    ShorthandEntry{ shorthand: "border", longhands: LH_35[0..] },
    ShorthandEntry{ shorthand: "border-top", longhands: LH_36[0..] },
    ShorthandEntry{ shorthand: "border-right", longhands: LH_37[0..] },
    ShorthandEntry{ shorthand: "border-bottom", longhands: LH_38[0..] },
    ShorthandEntry{ shorthand: "border-left", longhands: LH_39[0..] },
    ShorthandEntry{ shorthand: "border-color", longhands: LH_40[0..] },
    ShorthandEntry{ shorthand: "border-width", longhands: LH_41[0..] },
    ShorthandEntry{ shorthand: "border-style", longhands: LH_42[0..] },
    ShorthandEntry{ shorthand: "border-radius", longhands: LH_43[0..] },
    ShorthandEntry{ shorthand: "border-block", longhands: LH_44[0..] },
    ShorthandEntry{ shorthand: "border-block-start", longhands: LH_45[0..] },
    ShorthandEntry{ shorthand: "border-block-end", longhands: LH_46[0..] },
    ShorthandEntry{ shorthand: "border-inline", longhands: LH_47[0..] },
    ShorthandEntry{ shorthand: "border-inline-start", longhands: LH_48[0..] },
    ShorthandEntry{ shorthand: "border-inline-end", longhands: LH_49[0..] },
    ShorthandEntry{ shorthand: "border-image", longhands: LH_50[0..] },
    ShorthandEntry{ shorthand: "mask", longhands: LH_51[0..] },
    ShorthandEntry{ shorthand: "inline-size", longhands: LH_52[0..] },
    ShorthandEntry{ shorthand: "block-size", longhands: LH_53[0..] },
    ShorthandEntry{ shorthand: "max-inline-size", longhands: LH_54[0..] },
    ShorthandEntry{ shorthand: "max-block-size", longhands: LH_55[0..] },
    ShorthandEntry{ shorthand: "min-inline-size", longhands: LH_56[0..] },
    ShorthandEntry{ shorthand: "min-block-size", longhands: LH_57[0..] },
    ShorthandEntry{ shorthand: "inset", longhands: LH_58[0..] },
    ShorthandEntry{ shorthand: "inset-block", longhands: LH_59[0..] },
    ShorthandEntry{ shorthand: "inset-inline", longhands: LH_60[0..] },
    ShorthandEntry{ shorthand: "outline", longhands: LH_61[0..] },
    ShorthandEntry{ shorthand: "overflow", longhands: LH_62[0..] },
    ShorthandEntry{ shorthand: "overscroll-behavior", longhands: LH_63[0..] },
    ShorthandEntry{ shorthand: "place-content", longhands: LH_64[0..] },
    ShorthandEntry{ shorthand: "place-items", longhands: LH_65[0..] },
    ShorthandEntry{ shorthand: "place-self", longhands: LH_66[0..] },
    ShorthandEntry{ shorthand: "text-box", longhands: LH_67[0..] },
    ShorthandEntry{ shorthand: "text-decoration", longhands: LH_68[0..] },
    ShorthandEntry{ shorthand: "text-wrap", longhands: LH_69[0..] },
    ShorthandEntry{ shorthand: "white-space", longhands: LH_70[0..] },
    ShorthandEntry{ shorthand: "transition", longhands: LH_71[0..] },
    ShorthandEntry{ shorthand: "text-emphasis", longhands: LH_72[0..] },
    ShorthandEntry{ shorthand: "font-synthesis", longhands: LH_73[0..] },
    ShorthandEntry{ shorthand: "-webkit-text-stroke", longhands: LH_74[0..] },
];
