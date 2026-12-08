// Type definitions for CP

import { XastDoc, XastNode, XastNodeKind, XastAttr, NO_NODE, VisitAction, visit, detachNodeFromParent, matches, querySelector, querySelectorAll } from "./xast.cp";
import { ParseError, ParseOptions, decodeXmlEntities, parseSvg, parseSvgWithOptions } from "./parser.cp";
import { EolKind, DataUriKind, StringifyOptions, encodeTextEntities, encodeAttrEntities, stringifySvg, stringifyNode, encodeSVGDatauri, decodeSVGDatauri } from "./stringifier.cp";
import { PluginId, BuiltinPluginInfo, BUILTIN_PLUGINS, PRESET_DEFAULT_ORDER, GlobalPluginParams, resolvePluginId, invokePluginById } from "./plugins_convert.cp";
import { CliOptions, LoadedConfig, ConfigError, parseCliArgs, formatOptimizationStats, formatBuiltinPluginsList, loadConfig } from "./coa.cp";
export class OptimizeConfig {
    path: &[]u8,
    multipass: bool,
    float_precision: i32?,
    datauri: DataUriKind,
    js2svg: StringifyOptions,
    plugins: &[]PluginId,
    plugin_params: GlobalPluginParams,
}

export class OptimizeResult {
    data: []u8,
    passes: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn isBuiltinPlugin(name: &[]u8): bool;
export fn getBuiltinPlugin(name: &[]u8): BuiltinPluginInfo?;
export fn optimize(alloc: std.mem.Allocator, input: &[]u8, config: OptimizeConfig): !OptimizeResult;
export fn optimizeWithLoadedConfig(alloc: std.mem.Allocator, input: &[]u8, loaded: &LoadedConfig): !OptimizeResult;
