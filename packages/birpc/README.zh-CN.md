[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# birpc

> 版本：`4.2.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Message-based bidirectional RPC protocol in pure CP (npm/birpc 1:1 port)

## 安装与导入

```bash
cap add birpc
```

```cp
import { nanoid } from "birpc";
```

## 核心导出 API

- `export fn nanoid(allocator: std.mem.Allocator, size: usize, seed: &mut u64): ![]u8;`
- `export fn serializeRequest(allocator: std.mem.Allocator, req: RpcRequest): ![]u8;`
- `export fn serializeResponse(allocator: std.mem.Allocator, resp: RpcResponse): ![]u8;`
- `export fn deserializeFrame(allocator: std.mem.Allocator, raw: &[]u8): !ParsedFrame;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`birpc@4.2.0`)，许可证：MIT
