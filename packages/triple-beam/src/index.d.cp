// Type definitions for CP

export class BeamSymbol {
    key: string,
    fn forKey(key: string): BeamSymbol;
    fn eql(other: BeamSymbol): bool;
    fn description(): string;
}

export class LevelEntry {
    name: string,
    value: u8,
}

export class ColorEntry {
    name: string,
    color: string,
}

export class LogConfig {
    levels: &[]LevelEntry,
    colors: &[]ColorEntry,
    fn levelOf(name: string): u8?;
    fn colorOf(name: string): string?;
    fn hasLevel(name: string): bool;
    fn levelCount(): usize;
    fn colorCount(): usize;
    fn levelNameByValue(val: u8): string?;
}

export class Configs {
    cli: LogConfig,
    npm: LogConfig,
    syslog: LogConfig,
    fn byName(name: string): LogConfig?;
}

