[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# p521

> Version: `0.14.1` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pure CP implementation of the NIST P-521 (secp521r1) elliptic curve: 64-bit & 32-bit fiat-crypto prime field arithmetic, Montgomery scalar field, complete projective curve arithmetic, precomputed basepoint tables, SEC1 codec, ECDH, ECDSA (SHA-512 & RFC 6979), hash-to-curve (RFC 9380 SSWU), and NIST test vectors

## Install & Import

```bash
cap add p521
```

```cp
import { example } from "p521";
```

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`p521@0.14.1`) (https://github.com/RustCrypto/elliptic-curves), License: Apache-2.0 OR MIT
