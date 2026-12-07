# symbol-observable@4.0.0 (Agent Quickref)

> Symbol.observable ponyfill and canonical observable symbol descriptor | License: MIT
> Import: `import { ... } from "symbol-observable";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum ObservableSymbolKind`

## Functions
- `export fn resolveRoot(candidates: GlobalCandidates): (&mut RootEnv)?;`
- `export fn symbolObservablePonyfill(root: &mut RootEnv): ObservableSymbol;`
- `export fn symbolObservable(): ObservableSymbol;`
- `export fn isObservableKey(key: string): bool;`
