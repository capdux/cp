[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# docker-credential

> Version: `1.4.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Retrieve Docker/Podman registry credentials from config.json, auth.json, and credential helpers — pure CP port of crates.io/docker_credential

## Install & Import

```bash
cap add docker-credential
```

```cp
import { errorMessage } from "docker-credential";
```

## Core Exported API

- `export class UsernamePassword`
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
## Upstream Source & License

- **Upstream**: `crates.io` (`docker_credential@1.4.0`) (https://github.com/keirlawson/docker_credential), License: MIT OR Apache-2.0
