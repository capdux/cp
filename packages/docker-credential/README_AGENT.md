# docker-credential@1.4.0 (Agent Quickref)

> Retrieve Docker/Podman registry credentials from config.json, auth.json, and credential helpers — pure CP port of crates.io/docker_credential | License: MIT OR Apache-2.0
> Import: `import { ... } from "docker-credential";` | Full types: `src/index.d.cp`

## Functions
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
