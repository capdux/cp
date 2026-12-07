// Type definitions for CP

export enum Stream {
    Stdout,
    Stderr
}

export class HyperlinkEnv {
    force_hyperlink: (&[]u8)?,
    domterm: (&[]u8)?,
    vte_version: (&[]u8)?,
    term_program: (&[]u8)?,
    term: (&[]u8)?,
    colorterm: (&[]u8)?,
    wt_session: (&[]u8)?,
    konsole_version: (&[]u8)?,
    fn fromProcess(): HyperlinkEnv;
}

export fn getEnv(name: [*:0]&u8!): (&[]u8)?;
export fn supportsHyperlinksWithEnv(env: HyperlinkEnv): bool;
export fn supports_hyperlinks(): bool;
export fn supportsHyperlinks(): bool;
export fn isATty(stream: Stream): bool;
export fn onWithEnv(env: HyperlinkEnv, is_tty: bool): bool;
export fn on(stream: Stream): bool;
