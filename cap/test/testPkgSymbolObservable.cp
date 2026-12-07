// Tests for symbol-observable (npm/symbol-observable@4.0.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    SYMBOL_KEY,
    FALLBACK_SYMBOL,
    ObservableSymbolKind,
    SymbolHost,
    RootEnv,
    GlobalCandidates,
    resolveRoot,
    symbolObservablePonyfill,
    symbolObservable,
    isObservableKey,
} from "symbol-observable";

test("symbol-observable: default symbol and Symbol.for registration", () => {
    const def = symbolObservable();
    expect(def.kind == ObservableSymbolKind.GlobalSymbol).toBe(true);
    expect(std.mem.eql(u8, def.key, SYMBOL_KEY)).toBe(true);
    expect(isObservableKey(def.key)).toBe(true);
    expect(isObservableKey(FALLBACK_SYMBOL)).toBe(true);
    expect(isObservableKey("other")).toBe(false);

    let root = RootEnv {};
    const sym1 = symbolObservablePonyfill(&root);
    const sym2 = symbolObservablePonyfill(&root);
    expect(sym1.kind == ObservableSymbolKind.GlobalSymbol).toBe(true);
    expect(sym1.eql(sym2)).toBe(true);
    expect(root.symbol_host.observable != null).toBe(true);
});

test("symbol-observable: unique Symbol, frozen Symbol, and fallback string", () => {
    // No Symbol.for, not frozen -> unique symbol cached on Symbol.observable
    let root_unique = RootEnv {
        symbol_host: SymbolHost { has_symbol: true, has_symbol_for: false, is_frozen: false },
    };
    const u1 = symbolObservablePonyfill(&root_unique);
    const u2 = symbolObservablePonyfill(&root_unique);
    expect(u1.kind == ObservableSymbolKind.UniqueSymbol).toBe(true);
    expect(u1.eql(u2)).toBe(true);

    // Frozen Symbol -> does not mutate Symbol.observable
    let root_frozen = RootEnv {
        symbol_host: SymbolHost { has_symbol: true, has_symbol_for: true, is_frozen: true },
    };
    const f1 = symbolObservablePonyfill(&root_frozen);
    expect(f1.kind == ObservableSymbolKind.GlobalSymbol).toBe(true);
    expect(root_frozen.symbol_host.observable == null).toBe(true);

    // No Symbol -> '@@observable' fallback
    let root_no_sym = RootEnv {
        symbol_host: SymbolHost { has_symbol: false },
    };
    const fb = symbolObservablePonyfill(&root_no_sym);
    expect(fb.kind == ObservableSymbolKind.FallbackString).toBe(true);
    expect(std.mem.eql(u8, fb.key, "@@observable")).toBe(true);

    // Root resolution order: self > window > global > module
    let win_env = RootEnv {};
    let glob_env = RootEnv {};
    const chosen = resolveRoot(GlobalCandidates {
        window_env: &win_env,
        global_env: &glob_env,
    });
    expect(chosen != null).toBe(true);
});
