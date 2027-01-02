// clean-css/src/clean.cp — Main CleanCSS optimizer facade (mirrors lib/clean.js)
import {
    CssToken,
    deinitTokenList,
} from "./utils.cp";
import {
    CleanCssOptions,
    CleanCssContext,
    MinifyStats,
    MinifyOutput,
} from "./options.cp";
import {
    readSources,
    readSourcesMultiple,
} from "./reader.cp";
import {
    level0Optimize,
    level1Optimize,
} from "./level1.cp";
import {
    level2Optimize,
} from "./level2.cp";
import {
    tidyRuleDuplicates,
    restructureRules,
} from "./restructure.cp";
import {
    BatchInput,
    BatchOutput,
    BatchOutputEntry,
} from "./plugins.cp";
import {
    serializeStyles,
    serializeSourceMap,
} from "./writer.cp";
const std = @import("std");
import { ManagedVec } from "cap:col";

// ---------------------------------------------------------------------------
// CleanCSS struct (mirrors CleanCSS in lib/clean.js)
// ---------------------------------------------------------------------------
pub struct CleanCSS {
    pub options: CleanCssOptions = CleanCssOptions{},

    pub static fn init(options: CleanCssOptions): CleanCSS {
        return CleanCSS{ options: options };
    }

    pub static fn initDefault(): CleanCSS {
        return CleanCSS{ options: CleanCssOptions.defaults() };
    }

    pub static fn initLevel(lvl: u8): CleanCSS {
        return CleanCSS{ options: CleanCssOptions.withLevel(lvl) };
    }

    pub fn minify(allocator: std.mem.Allocator, input: string): MinifyOutput! {
        let context = CleanCssContext.init(_.options);
        defer context.deinit(allocator);

        if (_.options.rebase && !_.options.explicit_rebase_to) {
            context.addWarning(
                allocator,
                "You have set `rebase: true` without giving `rebaseTo` option, which defaults to current working directory.",
            )?;
        }

        let tokens = readSources(allocator, input, *context)?;
        defer deinitTokenList(allocator, *tokens);

        return runOptimizeAndSerialize(allocator, *tokens, *context, input);
    }

    pub fn minifyMultiple(allocator: std.mem.Allocator, inputs: []const string): MinifyOutput! {
        let context = CleanCssContext.init(_.options);
        defer context.deinit(allocator);

        let tokens = readSourcesMultiple(allocator, inputs, *context)?;
        defer deinitTokenList(allocator, *tokens);

        let combined_orig: string = if (inputs.len > 0) inputs[0] else "";
        return runOptimizeAndSerialize(allocator, *tokens, *context, combined_orig);
    }

    pub fn minifyBatch(allocator: std.mem.Allocator, items: []const BatchInput): BatchOutput! {
        let result = BatchOutput.init();
        result.entries = ManagedVec<BatchOutputEntry>.init(allocator);
        errdefer result.deinit(allocator);

        let i: usize = 0;
        while (i < items.len) {
            let key_dup = unsafe { allocator.dupe(u8, items[i].key) }?;
            errdefer { unsafe { allocator.free(key_dup); } }
            let min_out = _.minify(allocator, items[i].styles)?;
            result.entries.push(BatchOutputEntry{
                key: key_dup,
                output: min_out,
            })?;
            i += 1;
        }
        return result;
    }
}

fn runOptimizeAndSerialize(
    allocator: std.mem.Allocator,
    tokens: *ManagedVec<CssToken>,
    context: *CleanCssContext,
    original_input: string,
): MinifyOutput! {
    level0Optimize(allocator, tokens, context)?;

    if (context.options.level.level1.enabled) {
        level1Optimize(allocator, tokens, context)?;
    }

    if (context.options.level.level2.enabled) {
        level2Optimize(allocator, tokens, context, true)?;
        * = tidyRuleDuplicates(allocator, tokens)?;
        if (context.options.level.level2.restructure_rules) {
            * = restructureRules(allocator, tokens, context)?;
        }
    }

    let styles = serializeStyles(allocator, tokens.items, context.*)?;
    errdefer { unsafe { allocator.free(styles); } }

    let smap: string = "";
    if (context.options.source_map) {
        smap = serializeSourceMap(
            allocator,
            context.source,
            styles,
            context.options.source_map_inline_sources,
            original_input,
        )?;
    }
    errdefer if (smap.len > 0) unsafe { allocator.free(smap); }

    let orig_size = context.original_size;
    let min_size = styles.len;
    let eff: f64 = if (orig_size > 0)
        (1.0 - (min_size as f64) / (orig_size as f64))
    else
        0.0;

    let out = MinifyOutput{
        styles: styles,
        source_map: smap,
        stats: MinifyStats{
            original_size: orig_size,
            minified_size: min_size,
            time_spent_ms: 0,
            efficiency: eff,
        },
        errors: ManagedVec<string>.init(allocator),
        warnings: ManagedVec<string>.init(allocator),
        inlined_stylesheets: ManagedVec<string>.init(allocator),
    };
    errdefer out.deinit(allocator);

    // Move errors, warnings, inlined_stylesheets into output
    let ei: usize = 0;
    while (ei < context.errors.items.len) {
        out.errors.push(unsafe { allocator.dupe(u8, context.errors.items[ei]) }?)?;
        ei += 1;
    }
    let wi: usize = 0;
    while (wi < context.warnings.items.len) {
        out.warnings.push(unsafe { allocator.dupe(u8, context.warnings.items[wi]) }?)?;
        wi += 1;
    }
    let ii: usize = 0;
    while (ii < context.inlined_stylesheets.items.len) {
        out.inlined_stylesheets.push(unsafe { allocator.dupe(u8, context.inlined_stylesheets.items[ii]) }?)?;
        ii += 1;
    }

    return out;
}

// Convenience one-shot helper
pub fn minifyCss(allocator: std.mem.Allocator, input: string, options: CleanCssOptions): MinifyOutput! {
    let engine = CleanCSS.init(options);
    return engine.minify(allocator, input);
}
