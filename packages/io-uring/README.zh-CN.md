[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# io-uring

> 版本：`0.7.17` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Low-level Linux io_uring submission/completion ring interface, 65 typed opcode builders, Probe/Restriction registration, Submitter, and multi-arch kernel ABI definitions — 1:1 port of crates.io/io-uring

## 安装与导入

```bash
cap add io-uring
```

```cp
import { example } from "io-uring";
```

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`io-uring@0.7.17`)（https://github.com/tokio-rs/io-uring），许可证：MIT OR Apache-2.0
