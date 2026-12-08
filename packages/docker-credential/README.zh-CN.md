[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# docker-credential

> 版本：`1.4.0` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Retrieve Docker/Podman registry credentials from config.json, auth.json, and credential helpers — pure CP port of crates.io/docker_credential

## 安装与导入

```bash
cap add docker-credential
```

```cp
import { errorMessage } from "docker-credential";
```

## 核心导出 API

- `export fn errorMessage(e: CredentialRetrievalError): &[]u8;`
- `export fn credentialFromHelperStdout(alloc: std.mem.Allocator, stdout_bytes: &[]u8): !DockerCredential;`
- `export fn defaultHelperFallback(alloc: std.mem.Allocator, server: &[]u8, helper: &[]u8): !DockerCredential;`
- `export fn configDir(alloc: std.mem.Allocator): !([]u8)?;`
- `export fn decodeAuth(alloc: std.mem.Allocator, encoded_auth: &[]u8): !DockerCredential;`
- `export fn extractCredential(alloc: std.mem.Allocator, conf: &DockerConfig, server: &[]u8, from_helper: HelperFn): !DockerCredential;`
- `export fn getCredentialFromBytesWithHelper(alloc: std.mem.Allocator, json_bytes: &[]u8, server: &[]u8, from_helper: HelperFn): !DockerCredential;`
- `export fn getCredentialFromBytes(alloc: std.mem.Allocator, json_bytes: &[]u8, server: &[]u8): !DockerCredential;`
- `export fn getCredential(alloc: std.mem.Allocator, server: &[]u8): !DockerCredential;`
- `export fn getPodmanCredential(alloc: std.mem.Allocator, server: &[]u8): !DockerCredential;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`docker_credential@1.4.0`)，许可证：MIT OR Apache-2.0
