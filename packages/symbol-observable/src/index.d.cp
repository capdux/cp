// Type definitions for CP

export enum ObservableSymbolKind {
    GlobalSymbol,
    UniqueSymbol,
    FallbackString
}

export class ObservableSymbol {
    kind: ObservableSymbolKind,
    key: string,
    id: u64,
    fn toString(_: auto): string;
    fn eql(_: auto, other: ObservableSymbol): bool;
}

export class SymbolHost {
    has_symbol: bool,
    has_symbol_for: bool,
    is_frozen: bool,
    observable: ObservableSymbol?,
    next_unique_id: u64,
}

export class RootEnv {
    symbol_host: SymbolHost,
}

export class GlobalCandidates {
    self_env: (&mut RootEnv)?,
    window_env: (&mut RootEnv)?,
    global_env: (&mut RootEnv)?,
    module_env: (&mut RootEnv)?,
}

export fn resolveRoot(candidates: GlobalCandidates): (&mut RootEnv)?;
export fn symbolObservablePonyfill(root: &mut RootEnv): ObservableSymbol;
export fn symbolObservable(): ObservableSymbol;
export fn isObservableKey(key: string): bool;
