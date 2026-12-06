// params.cp — Placeholder parameter substitution state machine
// 1:1 port of `crates.io/sqlformat@0.5.1/src/params.rs`.

const std = @import("std");
import { QueryParams, QueryParamsKind, Token } from "./types.cp";

/// Tracks sequential placeholder index and resolves named/indexed `QueryParams`.
pub struct Params {
    pub index: usize,
    pub params: QueryParams,

    pub static fn new(params: QueryParams): Params {
        return Params {
            index: 0,
            params: params,
        };
    }

    /// Resolve `token` to its replacement value, or return `token.value` unchanged.
    pub fn get(*_, token: Token): []const u8 {
        let named_placeholder_token = false;
        if (k := token.key) {
            if (k.named().len > 0) {
                named_placeholder_token = true;
            }
        }

        if (_.params.kind == QueryParamsKind.Named) {
            if (k := token.key) {
                const target_name = k.named();
                let mut_i: usize = 0;
                while (mut_i < _.params.named_items.len) {
                    if (std.mem.eql(u8, _.params.named_items[mut_i].key, target_name)) {
                        return _.params.named_items[mut_i].value;
                    }
                    mut_i += 1;
                }
            }
            return token.value;
        }

        if (_.params.kind == QueryParamsKind.Indexed && !named_placeholder_token) {
            if (k := token.key) {
                if (idx := k.indexed()) {
                    if (idx < _.params.indexed_items.len) {
                        return _.params.indexed_items[idx];
                    }
                    return token.value;
                }
            }
            const cur = _.index;
            _.index += 1;
            if (cur < _.params.indexed_items.len) {
                return _.params.indexed_items[cur];
            }
            return token.value;
        }

        return token.value;
    }
}
