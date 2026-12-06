// Type definitions for CP

export fn detectCompileTimeNode(): bool;
export fn detectNodeFromTag(objectTag: &[]u8): bool;
export fn detectNodeFromEnv(hasProcess: bool, processTag: (&[]u8)?): bool;
export fn detectNode(): bool;
export fn detectBrowserEntry(): bool;
export class RuntimeInfo {
    is_node: bool,
    is_browser: bool,
    object_tag: &[]u8,
    fn detect(): RuntimeInfo;
    fn fromTag(tag: &[]u8): RuntimeInfo;
}

