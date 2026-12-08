[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# cranelift-native

> 版本：`0.138.1` | 许可证：`Apache-2.0 WITH LLVM-exception` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Host ISA autodetection and Cranelift target flag builder in pure CP (1:1 port of crates.io/cranelift-native)

## 安装与导入

```bash
cap add cranelift-native
```

```cp
import { builder } from "cranelift-native";
```

## 核心导出 API

- `export fn builder(allocator: std.mem.Allocator): !IsaBuilder;`
- `export fn builderWithOptions(allocator: std.mem.Allocator, infer_flags: bool): !IsaBuilder;`
- `export fn inferNativeFlags(isa_builder: &mut IsaBuilder): !void;`
- `export fn parseRiscvIsaString(isa_str: &[]u8, isa_builder: &mut IsaBuilder): !void;`
- `export fn isKnownRiscvExtension(ext: &[]u8): bool;`
- `export fn isKnownX86Flag(flag_name: &[]u8): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`cranelift-native@0.138.1`)，许可证：Apache-2.0 WITH LLVM-exception
