[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# create-hash

> Version: `1.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Node crypto.createHash compatible factory supporting md5, sha1, sha224, sha256, sha384, sha512, rmd160 (port of crypto-browserify/createHash)

## Install & Import

```bash
cap add create-hash
```

```cp
import { createHash } from "create-hash";
```

## Core Exported API

- `export fn createHash(alg: &[]u8): !Hash;`
- `export fn md5(data: &[]u8): [16]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`create-hash@1.2.0`) (https://github.com/crypto-browserify/createHash), License: MIT
