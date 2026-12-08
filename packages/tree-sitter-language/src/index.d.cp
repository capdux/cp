// Type definitions for CP

export class LanguageFn {
    raw: &@c fn(): &anyopaque,
    fn fromRaw(f: RawLanguageFn): LanguageFn;
    fn intoRaw(): RawLanguageFn;
    fn call(): &anyopaque;
    fn eql(other: LanguageFn): bool;
}

