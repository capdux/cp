[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# p521

> 版本：`0.14.1` | 许可证：`Apache-2.0 OR MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Pure CP implementation of the NIST P-521 (secp521r1) elliptic curve: 64-bit & 32-bit fiat-crypto prime field arithmetic, Montgomery scalar field, complete projective curve arithmetic, precomputed basepoint tables, SEC1 codec, ECDH, ECDSA (SHA-512 & RFC 6979), hash-to-curve (RFC 9380 SSWU), and NIST test vectors

## 安装与导入

```bash
cap add p521
```

```cp
import { example } from "p521";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`p521@0.14.1`)（https://github.com/RustCrypto/elliptic-curves），许可证：Apache-2.0 OR MIT
