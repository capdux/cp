# serde-nanos@0.1.4 (Agent Quickref)

> Wrapper to process duration and timestamps as nanoseconds | License: MIT OR Apache-2.0
> Import: `import { ... } from "serde-nanos";` | Full types: `src/index.d.cp`

## Functions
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
