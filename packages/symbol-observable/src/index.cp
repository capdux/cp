// Source: npm/symbol-observable@4.0.0 (https://github.com/blesh/symbol-observable, MIT) | Upstream LOC: 53 -> CP LOC: 54 (101.9%)
const std = @import("std");
pub const SYMBOL_KEY: string = "https://github.com/benlesh/symbol-observable";
pub const FALLBACK_SYMBOL: string = "@@observable";
pub enum ObservableSymbolKind { GlobalSymbol, UniqueSymbol, FallbackString }
pub struct ObservableSymbol {
    pub kind: ObservableSymbolKind,
    pub key: string,
    pub id: u64,
    pub fn toString(*_): string { return _.key; }
    pub fn eql(*_, other: ObservableSymbol): bool {
        if (_.kind != other.kind) return false;
        return if (_.kind == ObservableSymbolKind.UniqueSymbol) _.id == other.id else std.mem.eql(u8, _.key, other.key);
    }
}
pub struct SymbolHost {
    pub has_symbol: bool = true,
    pub has_symbol_for: bool = true,
    pub is_frozen: bool = false,
    pub observable: ObservableSymbol? = null,
    pub next_unique_id: u64 = 1,
}
pub struct RootEnv { pub symbol_host: SymbolHost = SymbolHost {} }
pub struct GlobalCandidates {
    pub self_env: (*RootEnv)? = null,
    pub window_env: (*RootEnv)? = null,
    pub global_env: (*RootEnv)? = null,
    pub module_env: (*RootEnv)? = null,
}
pub fn resolveRoot(candidates: GlobalCandidates): (*RootEnv)? {
    return candidates.self_env orelse candidates.window_env orelse candidates.global_env orelse candidates.module_env;
}
pub fn symbolObservablePonyfill(root: *RootEnv): ObservableSymbol {
    if (root.symbol_host.has_symbol) {
        if (existing := root.symbol_host.observable) return existing;
        let result: ObservableSymbol = undefined;
        if (root.symbol_host.has_symbol_for) {
            result = ObservableSymbol { kind: ObservableSymbolKind.GlobalSymbol, key: SYMBOL_KEY, id: 0 };
        } else {
            const uid = root.symbol_host.next_unique_id;
            root.symbol_host.next_unique_id += 1;
            result = ObservableSymbol { kind: ObservableSymbolKind.UniqueSymbol, key: SYMBOL_KEY, id: uid };
        }
        if (!root.symbol_host.is_frozen) root.symbol_host.observable = result;
        return result;
    }
    return ObservableSymbol { kind: ObservableSymbolKind.FallbackString, key: FALLBACK_SYMBOL, id: 0 };
}
pub fn symbolObservable(): ObservableSymbol {
    return ObservableSymbol { kind: ObservableSymbolKind.GlobalSymbol, key: SYMBOL_KEY, id: 0 };
}
pub fn isObservableKey(key: string): bool {
    return std.mem.eql(u8, key, SYMBOL_KEY) || std.mem.eql(u8, key, FALLBACK_SYMBOL);
}
