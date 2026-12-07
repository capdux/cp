// Source: npm/symbol-observable@4.0.0 (https://github.com/blesh/symbol-observable, MIT) | Upstream LOC: 53 -> CP LOC: 148 (279%)
const std = @import("std");

/// Canonical global registry key used when `Symbol.for` is available.
/// Matches upstream `Symbol.for('https://github.com/benlesh/symbol-observable')`.
pub const SYMBOL_KEY: string = "https://github.com/benlesh/symbol-observable";

/// Fallback string key returned in environments where `Symbol` is not available.
/// Matches upstream `'@@observable'`.
pub const FALLBACK_SYMBOL: string = "@@observable";

/// Represents a resolved observable symbol value (either a registered `Symbol` or string fallback).
pub enum ObservableSymbolKind {
    /// Resolved via `Symbol.observable` (pre-existing) or `Symbol.for(SYMBOL_KEY)`.
    GlobalSymbol,
    /// Resolved via unique `Symbol(SYMBOL_KEY)` when `Symbol.for` is absent.
    UniqueSymbol,
    /// Fallback string `'@@observable'` when `Symbol` is not a function.
    FallbackString,
}

/// Resolved observable symbol descriptor returned by `symbolObservablePonyfill` and `symbolObservable`.
pub struct ObservableSymbol {
    pub kind: ObservableSymbolKind,
    pub key: string,
    pub id: u64,

    /// Returns the string representation of this observable symbol.
    pub fn toString(*_): string {
        return _.key;
    }

    /// Checks equality between two `ObservableSymbol` values.
    pub fn eql(*_, other: ObservableSymbol): bool {
        if (_.kind != other.kind) {
            return false;
        }
        if (_.kind == ObservableSymbolKind.UniqueSymbol) {
            return _.id == other.id;
        }
        return std.mem.eql(u8, _.key, other.key);
    }
}

/// Simulated host `Symbol` object capability descriptor for `symbolObservablePonyfill(root)`.
pub struct SymbolHost {
    /// Whether `typeof root.Symbol === 'function'`.
    pub has_symbol: bool = true,
    /// Whether `typeof root.Symbol.for === 'function'`.
    pub has_symbol_for: bool = true,
    /// Whether `Symbol` is frozen (assigning `Symbol.observable` is ignored without throwing).
    pub is_frozen: bool = false,
    /// Pre-existing or cached `Symbol.observable` value.
    pub observable: ObservableSymbol? = null,
    /// Monotonic counter for unique `Symbol(desc)` allocation when `Symbol.for` is unavailable.
    pub next_unique_id: u64 = 1,
}

/// Simulated global root environment (`self`, `window`, `global`, `module`).
pub struct RootEnv {
    pub symbol_host: SymbolHost = SymbolHost {},
}

/// Global environment selector mirroring `es/index.js` root resolution order
/// (`self` -> `window` -> `global` -> `module` -> fallback).
pub struct GlobalCandidates {
    pub self_env: (*RootEnv)? = null,
    pub window_env: (*RootEnv)? = null,
    pub global_env: (*RootEnv)? = null,
    pub module_env: (*RootEnv)? = null,
}

/// Resolves the active global root following `symbol-observable/es/index.js` precedence:
/// `self` -> `window` -> `global` -> `module`.
pub fn resolveRoot(candidates: GlobalCandidates): (*RootEnv)? {
    if (env := candidates.self_env) {
        return env;
    }
    if (env := candidates.window_env) {
        return env;
    }
    if (env := candidates.global_env) {
        return env;
    }
    if (env := candidates.module_env) {
        return env;
    }
    return null;
}

/// Ponyfill for `Symbol.observable`, ported 1:1 from `symbol-observable/es/ponyfill.js`.
///
/// Resolution rules:
/// 1. If `root.Symbol` exists:
///    - If `Symbol.observable` is already set, returns it.
///    - Otherwise, if `Symbol.for` exists, creates a global symbol for `SYMBOL_KEY`.
///    - Otherwise, creates a unique symbol with descriptor `SYMBOL_KEY`.
///    - Unless `Symbol` is frozen, assigns the result to `Symbol.observable`.
/// 2. If `root.Symbol` does not exist, returns the fallback string `'@@observable'`.
pub fn symbolObservablePonyfill(root: *RootEnv): ObservableSymbol {
    if (root.symbol_host.has_symbol) {
        if (existing := root.symbol_host.observable) {
            return existing;
        }

        let result: ObservableSymbol = undefined;
        if (root.symbol_host.has_symbol_for) {
            result = ObservableSymbol {
                kind: ObservableSymbolKind.GlobalSymbol,
                key: SYMBOL_KEY,
                id: 0,
            };
        } else {
            const uid = root.symbol_host.next_unique_id;
            root.symbol_host.next_unique_id += 1;
            result = ObservableSymbol {
                kind: ObservableSymbolKind.UniqueSymbol,
                key: SYMBOL_KEY,
                id: uid,
            };
        }

        if (!root.symbol_host.is_frozen) {
            root.symbol_host.observable = result;
        }
        return result;
    }

    return ObservableSymbol {
        kind: ObservableSymbolKind.FallbackString,
        key: FALLBACK_SYMBOL,
        id: 0,
    };
}

/// Returns the default canonical `Symbol.observable` value (equivalent to default export of `symbol-observable`).
pub fn symbolObservable(): ObservableSymbol {
    return ObservableSymbol {
        kind: ObservableSymbolKind.GlobalSymbol,
        key: SYMBOL_KEY,
        id: 0,
    };
}

/// Checks whether a given key string matches either the canonical `SYMBOL_KEY` or `FALLBACK_SYMBOL`.
pub fn isObservableKey(key: string): bool {
    return std.mem.eql(u8, key, SYMBOL_KEY) || std.mem.eql(u8, key, FALLBACK_SYMBOL);
}
