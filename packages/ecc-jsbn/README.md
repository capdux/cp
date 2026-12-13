[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ecc-jsbn

> Version: `0.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Elliptic Curve Cryptography over jsbn BigInteger: secp128r1/secp160r1/secp192r1/secp224r1/secp256r1, ECPointFp, ECDH

## Install & Import

```bash
cap add ecc-jsbn
```

```cp
import { getCurveByName } from "ecc-jsbn";
```

## Core Exported API

- `export enum NamedCurve`
- `export class ECKey`
- `export fn getCurveByName(allocator: std.mem.Allocator, kind: NamedCurve): !X9ECParameters;`
