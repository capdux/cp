// Source: npm/svgo@4.1.0 (https://github.com/svg/svgo, MIT) | Upstream LOC: 14903 -> CP LOC: 12226 (82.0%)
// Unified entry point for pure-CP SVGO (SVG Optimizer) library

const std = @import("std");

pub const VERSION: string = "4.1.0";

import { XastDoc, XastNode, XastNodeKind, XastAttr, NO_NODE, VisitAction, visit, detachNodeFromParent, matches, querySelector, querySelectorAll } from "./xast.cp";
import { ParseError, ParseOptions, decodeXmlEntities, parseSvg, parseSvgWithOptions } from "./parser.cp";
import { EolKind, DataUriKind, StringifyOptions, encodeTextEntities, encodeAttrEntities, stringifySvg, stringifyNode, encodeSVGDatauri, decodeSVGDatauri } from "./stringifier.cp";
import { PluginId, BuiltinPluginInfo, BUILTIN_PLUGINS, PRESET_DEFAULT_ORDER, GlobalPluginParams, resolvePluginId, invokePluginById } from "./plugins_convert.cp";
import { CliOptions, LoadedConfig, ConfigError, parseCliArgs, formatOptimizationStats, formatBuiltinPluginsList, loadConfig } from "./coa.cp";

// Re-export core XAST, parser, stringifier & CLI/config modules
export {
    NO_NODE,
    XastNodeKind,
    XastAttr,
    XastNode,
    XastDoc,
    VisitAction,
    visit,
    detachNodeFromParent,
    matches,
    querySelector,
    querySelectorAll,
} from "./xast.cp";

export {
    ParseError,
    ParseOptions,
    decodeXmlEntities,
    parseSvg,
    parseSvgWithOptions,
} from "./parser.cp";

export {
    EolKind,
    DataUriKind,
    StringifyOptions,
    encodeTextEntities,
    encodeAttrEntities,
    encodeAttrEntitiesSingle,
    stringifySvg,
    stringifyNode,
    encodeSVGDatauri,
    decodeSVGDatauri,
} from "./stringifier.cp";

export {
    ElemKeyVal,
    ElemDeprecated,
    ElemSpec,
    ElemGroupEntry,
    ELEMS_GROUPS,
    TEXT_ELEMS,
    PATH_ELEMS,
    EDITOR_NAMESPACES,
    PSEUDO_CLASSES,
    ELEM_SPECS,
    findElemSpec,
    isKnownElem,
    isTextElem,
    isPathElem,
    isShapeElem,
    isContainerElem,
    isNonRenderingElem,
    isAnimationElem,
    isDescriptiveElem,
    isStructuralElem,
    isPaintServerElem,
    isEditorNamespace,
    isElemAllowedChild,
    isDynamicPseudoClass,
} from "./collections_elems.cp";

export {
    KeyVal,
    AttrGroupEntry,
    AttrGroupDefaultsEntry,
    AttrGroupDeprecatedEntry,
    ATTRS_GROUPS,
    ATTRS_GROUPS_DEFAULTS,
    ATTRS_GROUPS_DEPRECATED,
    REFERENCES_PROPS,
    INHERITABLE_ATTRS,
    PRESENTATION_NON_INHERITABLE_GROUP_ATTRS,
    COLORS_NAMES,
    COLORS_SHORT_NAMES,
    COLORS_PROPS,
    isElemAllowedAttr,
    getDefaultAttrValue,
    isAttrDeprecated,
    isInheritableAttr,
    isPresentationAttr,
    isPresentationNonInheritableGroupAttr,
    isReferencesProp,
    isColorProp,
    isEventAttr,
    lookupColorNameToHex,
    lookupHexToShortColorName,
} from "./collections_attrs.cp";

export {
    PathItem,
    PathData,
    StringifyPathOptions,
    commandArgCount,
    isPathCommand,
    isRelativeCommand,
    toUpperCommand,
    toLowerCommand,
    roundFloat,
    formatCompactFloat,
    parsePathData,
    stringifyPathData,
    convertPathToAbsolute,
    convertPathToRelative,
    roundPathData,
} from "./path_parser.cp";

export {
    ConvertPathDataParams,
    BBox,
    bboxesIntersect,
    CubicSegment,
    ArcCubics,
    a2c,
    computePathBBox,
    pathsIntersect,
    optimizePathData,
    runConvertPathData,
    CircleFit,
    findCircumcircle,
    fitCubicToArc,
    computeArcSagitta,
    smartRoundArcItem,
    computePathLength,
} from "./path_optimizer.cp";

export {
    TransformKind,
    TransformItem,
    Matrix2D,
    ConvertTransformParams,
    transformToMatrix,
    transformsMultiply,
    transform2js,
    matrixToTransform,
    matrixToTransformSVD,
    simplifyTransforms,
    js2transform,
    optimizeTransformString,
    runConvertTransform,
    applyMatrixToPathData,
    runApplyTransforms,
    invertMatrix,
    isUniformScaleMatrix,
    isPureTranslation,
    makeTranslateMatrix,
    makeScaleMatrix,
    makeRotateMatrix,
    applyTranslationToBasicShape,
} from "./transforms.cp";

export {
    Specificity,
    CssDecl,
    CssRule,
    Stylesheet,
    ComputedProp,
    ComputedStyle,
    computeSelectorSpecificity,
    selectorHasDynamicPseudo,
    stripCssComments,
    parseInlineStyle,
    freeCssDecls,
    stringifyInlineStyle,
    parseStylesheet,
    collectStylesheet,
    computeOwnStyle,
    computeStyle,
    minifyCssString,
    ConvertColorsParams,
    convertColorValue,
    CleanupNumericParams,
    CleanupListParams,
    cleanupNumericValue,
    cleanupListOfValuesString,
    InlineStylesParams,
    runMinifyStyles,
    runInlineStyles,
    runConvertStyleToAttrs,
    runConvertColors,
} from "./style.cp";

export {
    CleanupAttrsParams,
    runCleanupAttrs,
    runCleanupEnableBackground,
    CleanupIdsParams,
    runCleanupIds,
    runCleanupNumericValues,
    runCleanupListOfValues,
    runCollapseGroups,
    MergePathsParams,
    runMergePaths,
    runMergeStyles,
    XmlnsOrder,
    SortAttrsParams,
    runSortAttrs,
    runSortDefsChildren,
    runReusePaths,
} from "./plugins_cleanup.cp";

export {
    RemoveCommentsParams,
    RemoveDescParams,
    RemoveEditorsNSDataParams,
    RemoveHiddenElemsParams,
    RemoveEmptyTextParams,
    RemoveUnknownsAndDefaultsParams,
    RemoveUselessStrokeAndFillParams,
    RemoveAttrsParams,
    SelectorAttrRule,
    RemoveAttributesBySelectorParams,
    RemoveElementsByAttrParams,
    RemoveXlinkParams,
    RemoveDeprecatedAttrsParams,
    runRemoveDoctype,
    runRemoveXMLProcInst,
    runRemoveComments,
    runRemoveMetadata,
    runRemoveTitle,
    runRemoveDesc,
    runRemoveUselessDefs,
    runRemoveEditorsNSData,
    runRemoveEmptyAttrs,
    runRemoveHiddenElems,
    runRemoveEmptyText,
    runRemoveEmptyContainers,
    runRemoveViewBox,
    runRemoveUnusedNS,
    runRemoveXMLNS,
    runRemoveUnknownsAndDefaults,
    runRemoveNonInheritableGroupAttrs,
    runRemoveUselessStrokeAndFill,
    runRemoveDimensions,
    runRemoveAttrs,
    runRemoveAttributesBySelector,
    runRemoveElementsByAttr,
    runRemoveOffCanvasPaths,
    runRemoveRasterImages,
    runRemoveScripts,
    runRemoveScriptElement,
    runRemoveStyleElement,
    runRemoveXlink,
    runRemoveDeprecatedAttrs,
} from "./plugins_remove.cp";

export {
    ConvertShapeToPathParams,
    runConvertShapeToPath,
    runConvertEllipseToCircle,
    runConvertOneStopGradients,
    runMoveElemsAttrsToGroup,
    runMoveGroupAttrsToElems,
    AddAttributesToSVGElementParams,
    runAddAttributesToSVGElement,
    AddClassesToSVGElementParams,
    runAddClassesToSVGElement,
    PrefixIdsParams,
    runPrefixIds,
    PluginId,
    BuiltinPluginInfo,
    BUILTIN_PLUGINS,
    PRESET_DEFAULT_ORDER,
    GlobalPluginParams,
    resolvePluginId,
    invokePluginById,
} from "./plugins_convert.cp";

export {
    ConfigError,
    CliOptions,
    LoadedConfig,
    parseCliArgs,
    formatOptimizationStats,
    formatBuiltinPluginsList,
    loadConfig,
} from "./coa.cp";

// ============================================================================
// Core `optimize` API & `builtinPlugins`
// ============================================================================

pub const builtinPlugins: []const BuiltinPluginInfo = BUILTIN_PLUGINS;

pub struct OptimizeConfig {
    pub path: []const u8 = "",
    pub multipass: bool = false,
    pub float_precision: i32? = null,
    pub datauri: DataUriKind = .None,
    pub js2svg: StringifyOptions = StringifyOptions{},
    /// Empty slice defaults to `&[ .PresetDefault ]`.
    pub plugins: []const PluginId = &.{},
    pub plugin_params: GlobalPluginParams = GlobalPluginParams{},
}

pub struct OptimizeResult {
    pub data: []u8,
    pub passes: usize = 1,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.data); }
    }
}

/// Checks if a plugin name is a known builtin plugin (including deprecated `removeScriptElement`).
pub fn isBuiltinPlugin(name: []const u8): bool {
    return resolvePluginId(name) != null;
}

/// Returns metadata for a builtin plugin by name, or `null` if unknown.
pub fn getBuiltinPlugin(name: []const u8): BuiltinPluginInfo? {
    const pid = resolvePluginId(name) orelse return null;
    let i: usize = 0;
    while (i < BUILTIN_PLUGINS.len) : (i += 1) {
        if (BUILTIN_PLUGINS[i].id == pid) return BUILTIN_PLUGINS[i];
    }
    return null;
}

/// Optimizes an SVG string using the configured SVGO plugin pipeline.
/// Supports `multipass` (up to 10 passes, stopping when output size no longer shrinks),
/// global `float_precision`, `js2svg` formatting options, and `datauri` encoding.
pub fn optimize(alloc: std.mem.Allocator, input: []const u8, config: OptimizeConfig): OptimizeResult! {
    const max_passes: usize = if (config.multipass) 10 else 1;
    let prev_size: usize = std.math.maxInt(usize);
    let current = try unsafe { alloc.dupe(u8, input) };
    errdefer { unsafe { alloc.free(current); } }

    let gparams = config.plugin_params;
    if (fp := config.float_precision) {
        gparams.float_precision = fp;
    }

    const default_plugins: [1]PluginId = [ PluginId.PresetDefault ];
    const active_plugins: []const PluginId = if (config.plugins.len > 0) config.plugins else default_plugins[0..];

    let passes_done: usize = 0;
    let pass: usize = 0;
    while (pass < max_passes) : (pass += 1) {
        passes_done = pass + 1;
        let doc = try parseSvgWithOptions(alloc, current, ParseOptions{ path: config.path });
        defer doc.deinit();

        let pi: usize = 0;
        while (pi < active_plugins.len) : (pi += 1) {
            try invokePluginById(alloc, &doc, active_plugins[pi], gparams);
        }

        const next_out = try stringifySvg(alloc, &doc, config.js2svg);
        if (next_out.len < prev_size) {
            unsafe { alloc.free(current); }
            current = next_out;
            prev_size = current.len;
        } else {
            if (pass == 0) {
                unsafe { alloc.free(current); }
                current = next_out;
            } else {
                unsafe { alloc.free(next_out); }
            }
            break;
        }
    }

    if (config.datauri != .None) {
        const encoded = try encodeSVGDatauri(alloc, current, config.datauri);
        unsafe { alloc.free(current); }
        current = encoded;
    }

    return OptimizeResult{
        data: current,
        passes: passes_done,
    };
}

/// Convenience helper: optimizes an SVG string using a `LoadedConfig` returned by `loadConfig`.
pub fn optimizeWithLoadedConfig(
    alloc: std.mem.Allocator,
    input: []const u8,
    loaded: *const LoadedConfig,
): OptimizeResult! {
    return try optimize(alloc, input, OptimizeConfig{
        path: loaded.path,
        multipass: loaded.multipass,
        float_precision: loaded.float_precision,
        datauri: loaded.datauri,
        js2svg: loaded.js2svg,
        plugins: loaded.plugins.items,
    });
}
