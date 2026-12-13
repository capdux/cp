[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# seccompiler

> Version: `0.5.0` | License: `Apache-2.0 OR BSD-3-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Linux seccomp-BPF policy compiler supporting TargetArch (x86_64, aarch64, riscv64), full Linux 6.12 syscall tables, 32/64-bit SeccompCondition/SeccompRule/SeccompFilter cBPF codegen, JSON policy frontend, binary serialization, and cBPF VM evaluator — pure CP port of crates.io/seccompiler

## Install & Import

```bash
cap add seccompiler
```

```cp
import { example } from "seccompiler";
```

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`seccompiler@0.5.0`) (https://github.com/rust-vmm/seccompiler), License: Apache-2.0 OR BSD-3-Clause
