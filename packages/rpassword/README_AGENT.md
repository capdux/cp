# rpassword@7.5.5 (Agent Quickref)

> Cross-platform console password reading with raw TTY echo suppression, masking feedback, and secure zeroing — pure CP port of crates.io/rpassword | License: Apache-2.0
> Import: `import { ... } from "rpassword";` | Full types: `src/index.d.cp`

## Functions
- `export fn readPasswordLoop(alloc: std.mem.Allocator, raw: &mut RawModeInput, password_feedback: PasswordFeedback): ![]u8;`
- `export fn readPasswordWithConfig(alloc: std.mem.Allocator, config: Config): ![]u8;`
- `export fn readPassword(alloc: std.mem.Allocator): ![]u8;`
- `export fn promptPasswordWithConfig(alloc: std.mem.Allocator, prompt: &[]u8, config: Config): ![]u8;`
- `export fn promptPassword(alloc: std.mem.Allocator, prompt: &[]u8): ![]u8;`
- `export fn readPasswordFromBufRead(alloc: std.mem.Allocator, input: &[]u8, cursor: &mut usize): ![]u8;`
- `export fn promptPasswordFromBufRead(alloc: std.mem.Allocator, input: &[]u8, cursor: &mut usize, writer: &mut SafeBuffer, prompt: &[]u8): ![]u8;`
