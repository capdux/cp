[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# serde-nanos

> Version: `0.1.4` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Wrapper to process duration and timestamps as nanoseconds

## Install & Import

```bash
cap add serde-nanos
```

```cp
import { serializeDuration } from "serde-nanos";
```

## Core Exported API

- `export error SerdeNanosError { InvalidFormat, NegativeDuration, Overflow, UnexpectedEof, TrailingCharacters }`
- `export class Duration`
- `export class SignedDuration`
- `export class JsonSerializer`
- `export class JsonDeserializer`
- `export fn serializeDuration(dur: Duration, serializer: &mut JsonSerializer): !void;`
- `export fn serializeOptionDuration(opt_dur: Duration?, serializer: &mut JsonSerializer): !void;`
- `export fn serializeSliceDuration(durations: &[]Duration, serializer: &mut JsonSerializer): !void;`
- `export fn serializeSignedDuration(dur: SignedDuration, serializer: &mut JsonSerializer): !void;`
- `export fn serializeOptionSignedDuration(opt_dur: SignedDuration?, serializer: &mut JsonSerializer): !void;`
- `export fn serializeSliceSignedDuration(durations: &[]SignedDuration, serializer: &mut JsonSerializer): !void;`
- `export fn deserializeDuration(deserializer: &mut JsonDeserializer): !Duration;`
- `export fn deserializeOptionDuration(deserializer: &mut JsonDeserializer): !Duration?;`
- `export fn deserializeVecDuration(allocator: std.mem.Allocator, deserializer: &mut JsonDeserializer): ![]Duration;`
- `export fn deserializeSignedDuration(deserializer: &mut JsonDeserializer): !SignedDuration;`
- `export fn deserializeOptionSignedDuration(deserializer: &mut JsonDeserializer): !SignedDuration?;`
- `export fn deserializeVecSignedDuration(allocator: std.mem.Allocator, deserializer: &mut JsonDeserializer): ![]SignedDuration;`
- `export fn toJson(allocator: std.mem.Allocator, dur: Duration): ![]u8;`
- `export fn fromJson(input: &[]u8): !Duration;`
