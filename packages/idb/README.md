[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# idb

> Version: `8.0.4` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

IndexedDB wrapper with typed transactions, object stores, indexes, cursors, shortcut methods, and openDB/deleteDB lifecycle

## Install & Import

```bash
cap add idb
```

```cp
import { keyRangeOnly } from "idb";
```

## Core Exported API

- `export enum IDBTransactionMode`
- `export enum IDBCursorDirection`
- `export enum IDBProxyKind`
- `export class IDBKeyRange`
- `export class IDBEntry`
- `export class IDBIndexDef`
- `export class IDBObjectStore`
- `export class IDBCursor`
- `export class IDBTransaction`
- `export class IDBDatabase`
- `export class IDBWrapped`
- `export class OpenDBCallbacks`
- `export class IDBFactory`
- `export class ShortcutResolution`
- `export fn keyRangeOnly(value: string): IDBKeyRange;`
- `export fn keyRangeLowerBound(lower: string, open: bool): IDBKeyRange;`
- `export fn keyRangeUpperBound(upper: string, open: bool): IDBKeyRange;`
- `export fn keyRangeBound(lower: string, upper: string, lowerOpen: bool, upperOpen: bool): IDBKeyRange;`
- `export fn keyRangeIncludes(range: IDBKeyRange, key: string): bool;`
- `export fn isReadMethod(name: string): bool;`
- `export fn isWriteMethod(name: string): bool;`
- `export fn isCursorAdvanceMethod(name: string): bool;`
- `export fn resolveShortcutMethod(prop: string): ShortcutResolution;`
- `export fn wrap(kind: IDBProxyKind, rawId: usize): IDBWrapped;`
- `export fn unwrap(wrapped: IDBWrapped): usize?;`
- `export fn createFactory(): IDBFactory;`
- `export fn openDB(factory: &mut IDBFactory, name: string, version: u64, callbacks: OpenDBCallbacks): !&mut IDBDatabase;`
- `export fn deleteDB(factory: &mut IDBFactory, name: string, onBlocked: (&(u64) => void)?): bool;`
- `export fn closeDB(db: &mut IDBDatabase, onTerminated: (&() => void)?);`
- `export fn createObjectStore(db: &mut IDBDatabase, name: string, keyPath: string?, autoIncrement: bool): !&mut IDBObjectStore;`
- `export fn deleteObjectStore(db: &mut IDBDatabase, name: string): bool;`
- `export fn getStore(db: &mut IDBDatabase, name: string): (&mut IDBObjectStore)?;`
- `export fn createIndex(store: &mut IDBObjectStore, name: string, keyPath: string, unique: bool): !void;`
- `export fn beginTransaction(storeNames: &[]string, mode: IDBTransactionMode): !IDBTransaction;`
- `export fn txSingleStoreName(tx: IDBTransaction): string?;`
- `export fn txComplete(tx: &mut IDBTransaction);`
- `export fn txAbort(tx: &mut IDBTransaction, reason: string?);`
- `export fn txDone(tx: IDBTransaction): !void;`
- `export fn storePut(store: &mut IDBObjectStore, key: string, value: string, indexKey: string): !string;`
- `export fn storeAdd(store: &mut IDBObjectStore, key: string, value: string, indexKey: string): !string;`
- `export fn storeGet(store: &IDBObjectStore, key: string): string?;`
- `export fn storeGetFromIndex(store: &IDBObjectStore, indexKey: string): string?;`
- `export fn storeDelete(store: &mut IDBObjectStore, key: string): bool;`
- `export fn storeClear(store: &mut IDBObjectStore);`
- `export fn storeCount(store: &IDBObjectStore, range: IDBKeyRange?): usize;`
- `export fn openCursor(store: &IDBObjectStore, range: IDBKeyRange?, direction: IDBCursorDirection): IDBCursor;`
- `export fn cursorCurrent(cur: IDBCursor, store: &IDBObjectStore): IDBEntry?;`
- `export fn cursorAdvance(cur: &mut IDBCursor, count: usize): bool;`
- `export fn cursorContinue(cur: &mut IDBCursor, store: &IDBObjectStore, targetKey: string?): bool;`
- `export fn dbGet(db: &mut IDBDatabase, storeName: string, key: string): !string?;`
- `export fn dbPut(db: &mut IDBDatabase, storeName: string, key: string, value: string, indexKey: string): !string;`
- `export fn dbAdd(db: &mut IDBDatabase, storeName: string, key: string, value: string, indexKey: string): !string;`
- `export fn dbDelete(db: &mut IDBDatabase, storeName: string, key: string): !bool;`
- `export fn dbClear(db: &mut IDBDatabase, storeName: string): !void;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`idb@8.0.4`) (https://github.com/jakearchibald/idb), License: ISC
