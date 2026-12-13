[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# symbol-observable

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Symbol.observable ponyfill and canonical observable symbol descriptor

## Install & Import

```bash
cap add symbol-observable
```

```cp
import { resolveRoot } from "symbol-observable";
```

## Core Exported API

- `export enum ObservableSymbolKind`
- `export class ObservableSymbol`
- `export class SymbolHost`
- `export class RootEnv`
- `export class GlobalCandidates`
- `export fn resolveRoot(candidates: GlobalCandidates): (&mut RootEnv)?;`
- `export fn symbolObservablePonyfill(root: &mut RootEnv): ObservableSymbol;`
- `export fn symbolObservable(): ObservableSymbol;`
- `export fn isObservableKey(key: string): bool;`
