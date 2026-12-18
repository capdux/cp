// packages/bon/src/cfg_eval.cp — Conditional compilation predicate evaluation
// Ported 1:1 from crates.io/bon@3.10.3 (src/__/cfg_eval.rs)

import { CpVec } from "cap:collections";

/// Key-value configuration predicate (e.g. `feature = "std"`, `target_os = "linux"`).
pub struct CfgPair {
    pub key: string;
    pub value: string;
}

/// Environment holding active cfg flags and key-value pairs for `cfg_eval`.
pub struct CfgContext {
    pub flags: CpVec<string>;
    pub pairs: CpVec<CfgPair>;

    pub static fn new(): CfgContext {
        return CfgContext {
            flags: CpVec<string>.new(),
            pairs: CpVec<CfgPair>.new(),
        };
    }

    pub fn deinit(*_) {
        _.flags.deinit();
        _.pairs.deinit();
    }

    pub fn enableFlag(*_, flag: string) {
        if (!_.hasFlag(flag)) {
            _.flags.push(flag);
        }
    }

    pub fn setPair(*_, key: string, value: string) {
        _.pairs.push(CfgPair { key: key, value: value });
    }

    pub fn enableFeature(*_, feature: string) {
        _.setPair("feature", feature);
    }

    pub fn hasFlag(flag: string): bool {
        let i: usize = 0;
        while (i < _.flags.len) {
            if (_.flags.data[i] == flag) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn hasPair(key: string, value: string): bool {
        let i: usize = 0;
        while (i < _.pairs.len) {
            if (_.pairs.data[i].key == key && _.pairs.data[i].value == value) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn hasFeature(feature: string): bool {
        return _.hasPair("feature", feature);
    }
}

/// Evaluates `cfg(all(...))` over a slice of boolean predicate results.
pub fn cfgEvalAll(predicates: []const bool): bool {
    let i: usize = 0;
    while (i < predicates.len) {
        if (!predicates[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Evaluates `cfg(any(...))` over a slice of boolean predicate results.
pub fn cfgEvalAny(predicates: []const bool): bool {
    let i: usize = 0;
    while (i < predicates.len) {
        if (predicates[i]) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Evaluates `cfg(not(x))`.
pub fn cfgEvalNot(predicate: bool): bool {
    return !predicate;
}
