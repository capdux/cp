const std = @import("std");
import {
    FEATURE_ALL_ENABLED, FEATURE_BIGINT, FEATURE_BIGINT_TYPED_ARRAY,
    FEATURE_SYMBOL, FEATURE_MAP, FEATURE_SET, FEATURE_REGEXP, FEATURE_DATE,
    FEATURE_PROMISE, FEATURE_ERROR, FEATURE_AGGREGATE_ERROR,
    FEATURE_TYPED_ARRAY, FEATURE_ARRAY_BUFFER, FEATURE_DATA_VIEW, FEATURE_TEMPORAL,
    isFeatureEnabled, SerovalNodeType,
} from "./constants.cp";
import { SerovalError } from "./errors.cp";
import {
    NO_VAL, ValueKind, ValuePool, ReferenceMap, PluginRegistry,
} from "./value.cp";
import {
    NO_NODE, DEFAULT_MAX_BASE64_LENGTH, NodeProp, NodeMapPair, NodeArena,
} from "./node.cp";

pub const DEFAULT_DEPTH_LIMIT: usize = 1000;
pub const DEFAULT_MAX_ARRAY_LENGTH: usize = 1000000;

pub struct ParserOptions {
    pub disabled_features: u32 = 0,
    pub depth_limit: usize = DEFAULT_DEPTH_LIMIT,
    pub max_base64_length: usize = DEFAULT_MAX_BASE64_LENGTH,
    pub max_array_length: usize = DEFAULT_MAX_ARRAY_LENGTH,
    pub refs: (*const ReferenceMap)? = null,
    pub plugins: (*const PluginRegistry)? = null,
    pub scope_id: ([]const u8)? = null,
    pub aborted: bool = false,
}

pub struct IdMapping {
    pub value_id: usize,
    pub ref_id: usize,
}

pub struct ParsedTree {
    pub arena: NodeArena = NodeArena{},
    pub root: usize = NO_NODE,
    pub features: u32 = 0,
    pub marked_ids: std.ArrayList(usize) = .empty,
    pub ref_count: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.arena.deinit(allocator);
        _.marked_ids.deinit(allocator);
    }

    pub fn isMarked(ref_id: usize): bool {
        let i: usize = 0;
        while (i < _.marked_ids.items.len) : (i += 1) {
            if (_.marked_ids.items[i] == ref_id) return true;
        }
        return false;
    }
}

pub struct ParserContext {
    pub allocator: std.mem.Allocator,
    pub pool: *const ValuePool,
    pub options: ParserOptions,
    pub arena: NodeArena = NodeArena{},
    pub value_to_ref: std.ArrayList(IdMapping) = .empty,
    pub marked_ids: std.ArrayList(usize) = .empty,
    pub features: u32 = 0,
    pub next_ref_id: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, pool: *const ValuePool, options: ParserOptions): ParserContext {
        return ParserContext{
            allocator: allocator,
            pool: pool,
            options: options,
        };
    }

    pub fn deinit(*_) {
        _.arena.deinit(_.allocator);
        _.value_to_ref.deinit(_.allocator);
        _.marked_ids.deinit(_.allocator);
    }

    fn lookupRef(value_id: usize): usize? {
        let i: usize = 0;
        while (i < _.value_to_ref.items.len) : (i += 1) {
            if (_.value_to_ref.items[i].value_id == value_id) return _.value_to_ref.items[i].ref_id;
        }
        return null;
    }

    fn markRef(*_, ref_id: usize): !void {
        let i: usize = 0;
        while (i < _.marked_ids.items.len) : (i += 1) {
            if (_.marked_ids.items[i] == ref_id) return;
        }
        try _.marked_ids.append(_.allocator, ref_id);
    }

    fn assignRef(*_, value_id: usize): !usize {
        const rid = _.next_ref_id;
        _.next_ref_id += 1;
        try _.value_to_ref.append(_.allocator, IdMapping{ value_id: value_id, ref_id: rid });
        return rid;
    }

    fn checkFeature(*_, flag: u32): !void {
        if (!isFeatureEnabled(_.options.disabled_features, flag)) {
            return error.UnsupportedType;
        }
        _.features = _.features | flag;
    }

    pub fn parseValue(*_, value_id: usize, depth: usize): !usize {
        if (_.options.aborted) return error.Aborted;
        if (depth > _.options.depth_limit) return error.DepthLimit;
        if (value_id == NO_VAL) return NO_NODE;

        const v = _.pool.get(value_id);

        // Primitives do not need reference tracking
        if (v.kind == ValueKind.Constant) {
            return try _.arena.createConstantNode(_.allocator, v.constant);
        }
        if (v.kind == ValueKind.Number) {
            return try _.arena.createNumberNode(_.allocator, v.num_val);
        }
        if (v.kind == ValueKind.String) {
            return try _.arena.createStringNode(_.allocator, v.str_val);
        }
        if (v.kind == ValueKind.BigInt) {
            try _.checkFeature(FEATURE_BIGINT);
            return try _.arena.createBigIntNode(_.allocator, v.str_val);
        }

        // Check existing reference (cycle or shared object)
        if (existing_ref := _.lookupRef(value_id)) {
            try _.markRef(existing_ref);
            return try _.arena.createIndexedValueNode(_.allocator, existing_ref);
        }

        // Check external ReferenceMap
        if (rmap := _.options.refs) {
            if (rkey := rmap.getKeyForValue(value_id)) {
                const rid = try _.assignRef(value_id);
                return try _.arena.createReferenceNode(_.allocator, rid, rkey);
            }
        }

        const rid = try _.assignRef(value_id);

        if (v.kind == ValueKind.Reference) {
            return try _.arena.createReferenceNode(_.allocator, rid, v.str_val);
        }
        if (v.kind == ValueKind.OpaqueReference) {
            return try _.arena.createOpaqueReferenceNode(_.allocator, rid, v.str_val);
        }
        if (v.kind == ValueKind.WKSymbol) {
            try _.checkFeature(FEATURE_SYMBOL);
            return try _.arena.createWKSymbolNode(_.allocator, rid, v.symbol_tag);
        }
        if (v.kind == ValueKind.Date) {
            try _.checkFeature(FEATURE_DATE);
            return try _.arena.createDateNode(_.allocator, rid, v.str_val);
        }
        if (v.kind == ValueKind.RegExp) {
            try _.checkFeature(FEATURE_REGEXP);
            return try _.arena.createRegExpNode(_.allocator, rid, v.str_val, v.str_val2);
        }
        if (v.kind == ValueKind.Temporal) {
            try _.checkFeature(FEATURE_TEMPORAL);
            return try _.arena.createTemporalNode(_.allocator, rid, v.temporal_kind, v.str_val);
        }
        if (v.kind == ValueKind.ArrayBuffer) {
            try _.checkFeature(FEATURE_ARRAY_BUFFER);
            return try _.arena.createArrayBufferNode(_.allocator, rid, v.bytes, _.options.max_base64_length);
        }
        if (v.kind == ValueKind.TypedArray) {
            try _.checkFeature(FEATURE_TYPED_ARRAY);
            const buf_node = try _.parseValue(v.inner_id, depth + 1);
            return try _.arena.createTypedArrayNode(_.allocator, rid, v.typed_array_tag, buf_node, v.byte_offset, v.byte_length);
        }
        if (v.kind == ValueKind.BigIntTypedArray) {
            try _.checkFeature(FEATURE_BIGINT_TYPED_ARRAY);
            const buf_node = try _.parseValue(v.inner_id, depth + 1);
            return try _.arena.createBigIntTypedArrayNode(_.allocator, rid, v.bigint_typed_array_tag, buf_node, v.byte_offset, v.byte_length);
        }
        if (v.kind == ValueKind.DataView) {
            try _.checkFeature(FEATURE_DATA_VIEW);
            const buf_node = try _.parseValue(v.inner_id, depth + 1);
            return try _.arena.createDataViewNode(_.allocator, rid, buf_node, v.byte_offset, v.byte_length);
        }
        if (v.kind == ValueKind.Boxed) {
            const inner_node = try _.parseValue(v.inner_id, depth + 1);
            return try _.arena.createBoxedNode(_.allocator, rid, inner_node);
        }
        if (v.kind == ValueKind.Promise) {
            try _.checkFeature(FEATURE_PROMISE);
            const inner_node = try _.parseValue(v.inner_id, depth + 1);
            return try _.arena.createPromiseNode(_.allocator, rid, v.resolved, inner_node);
        }
        if (v.kind == ValueKind.Custom) {
            if (preg := _.options.plugins) {
                if (!preg.has(v.custom_tag)) return error.MissingPlugin;
            }
            const payload_node = try _.parseValue(v.inner_id, depth + 1);
            return try _.arena.createCustomNode(_.allocator, rid, v.custom_tag, payload_node);
        }
        if (v.kind == ValueKind.Array) {
            if (v.items.items.len > _.options.max_array_length) return error.ArrayLengthLimit;
            const node_idx = try _.arena.createArrayNode(_.allocator, rid, v.object_flag);
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                const elem_node = try _.parseValue(v.items.items[i], depth + 1);
                try _.arena.getMut(node_idx).a_items.append(_.allocator, elem_node);
            }
            return node_idx;
        }
        if (v.kind == ValueKind.Object) {
            const node_idx = try _.arena.createObjectNode(_.allocator, rid, v.null_proto, v.object_flag);
            let i: usize = 0;
            while (i < v.props.items.len) : (i += 1) {
                const p = v.props.items[i];
                const val_node = try _.parseValue(p.value_id, depth + 1);
                const key_dup = try unsafe { _.allocator.dupe(u8, p.key) };
                try _.arena.getMut(node_idx).p_props.append(_.allocator, NodeProp{
                    key: key_dup,
                    value_node: val_node,
                });
            }
            return node_idx;
        }
        if (v.kind == ValueKind.Set) {
            try _.checkFeature(FEATURE_SET);
            const node_idx = try _.arena.createSetNode(_.allocator, rid);
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                const elem_node = try _.parseValue(v.items.items[i], depth + 1);
                try _.arena.getMut(node_idx).a_items.append(_.allocator, elem_node);
            }
            return node_idx;
        }
        if (v.kind == ValueKind.Map) {
            try _.checkFeature(FEATURE_MAP);
            const node_idx = try _.arena.createMapNode(_.allocator, rid);
            let i: usize = 0;
            while (i < v.map_entries.items.len) : (i += 1) {
                const pair = v.map_entries.items[i];
                const kn = try _.parseValue(pair.key_id, depth + 1);
                const vn = try _.parseValue(pair.value_id, depth + 1);
                try _.arena.getMut(node_idx).e_pairs.append(_.allocator, NodeMapPair{
                    key_node: kn,
                    value_node: vn,
                });
            }
            return node_idx;
        }
        if (v.kind == ValueKind.Error) {
            try _.checkFeature(FEATURE_ERROR);
            const node_idx = try _.arena.createErrorNode(_.allocator, rid, v.error_kind, v.str_val, v.str_val2);
            let i: usize = 0;
            while (i < v.props.items.len) : (i += 1) {
                const p = v.props.items[i];
                const vn = try _.parseValue(p.value_id, depth + 1);
                const kd = try unsafe { _.allocator.dupe(u8, p.key) };
                try _.arena.getMut(node_idx).p_props.append(_.allocator, NodeProp{ key: kd, value_node: vn });
            }
            return node_idx;
        }
        if (v.kind == ValueKind.AggregateError) {
            try _.checkFeature(FEATURE_AGGREGATE_ERROR);
            const node_idx = try _.arena.createAggregateErrorNode(_.allocator, rid, v.str_val, v.str_val2);
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                const en = try _.parseValue(v.items.items[i], depth + 1);
                try _.arena.getMut(node_idx).a_items.append(_.allocator, en);
            }
            i = 0;
            while (i < v.props.items.len) : (i += 1) {
                const p = v.props.items[i];
                const vn = try _.parseValue(p.value_id, depth + 1);
                const kd = try unsafe { _.allocator.dupe(u8, p.key) };
                try _.arena.getMut(node_idx).p_props.append(_.allocator, NodeProp{ key: kd, value_node: vn });
            }
            return node_idx;
        }
        if (v.kind == ValueKind.Sequence) {
            const node_idx = try _.arena.createSequenceNode(_.allocator, rid);
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                const en = try _.parseValue(v.items.items[i], depth + 1);
                try _.arena.getMut(node_idx).a_items.append(_.allocator, en);
            }
            return node_idx;
        }
        if (v.kind == ValueKind.Stream) {
            const node_idx = try _.arena.createStreamConstructorNode(_.allocator, rid, v.is_live_stream);
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                const en = try _.parseValue(v.items.items[i], depth + 1);
                try _.arena.getMut(node_idx).a_items.append(_.allocator, en);
            }
            return node_idx;
        }
        return error.UnsupportedType;
    }

    pub fn finish(*_, root: usize): ParsedTree {
        const res = ParsedTree{
            arena: _.arena,
            root: root,
            features: _.features,
            marked_ids: _.marked_ids,
            ref_count: _.next_ref_id,
        };
        _.arena = NodeArena{};
        _.marked_ids = .empty;
        return res;
    }
}

pub fn parseSync(allocator: std.mem.Allocator, pool: *const ValuePool, root_value_id: usize, options: ParserOptions): !ParsedTree {
    let ctx = ParserContext.init(allocator, pool, options);
    defer ctx.deinit();
    const root_node = try ctx.parseValue(root_value_id, 0);
    return ctx.finish(root_node);
}
