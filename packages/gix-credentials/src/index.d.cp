// Type definitions for CP

export error CredentialsError { InvalidFormat, InvalidProtocolValue, InvalidUtf8, MissingUrlOrHost, InvalidUrl, CredentialsMissing, Cancelled, HelperFailed, OutOfMemory }

export union(enum) Credentials {
    username_password: UsernamePasswordCredentials,
    encoded: EncodedCredentials,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn isEncoded(): bool;
}

export union(enum) Capability {
    authtype: void,
    unsupported: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Capability;
    fn isAuthtype(): bool;
    fn eql(other: Capability): bool;
}

export class ContextOptions {
    protect_protocol: bool,
    fn default(): ContextOptions;
}

export class Context {
    options: ContextOptions,
    capability: std.ArrayList(Capability),
    protocol: ([]u8)?,
    host: ([]u8)?,
    path: ([]u8)?,
    username: ([]u8)?,
    password: ([]u8)?,
    authtype: ([]u8)?,
    credential: ([]u8)?,
    ephemeral: bool?,
    oauth_refresh_token: ([]u8)?,
    password_expiry_utc: i64?,
    www_authenticate: std.ArrayList([]u8),
    url: ([]u8)?,
    quit: bool?,
    fn init(options: ContextOptions): Context;
    fn default(): Context;
    fn fromUrl(allocator: std.mem.Allocator, url_str: &[]u8, options: ContextOptions): !Context;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Context;
    fn supportsAuthtype(): bool;
    fn enableAuthtype(_: auto, allocator: std.mem.Allocator): !void;
    fn disableAuthtype(_: auto, allocator: std.mem.Allocator);
    fn hasCompleteCredentials(): bool;
    fn clearSecrets(_: auto, allocator: std.mem.Allocator);
    fn clearWwwAuthenticate(_: auto, allocator: std.mem.Allocator);
    fn redacted(allocator: std.mem.Allocator): !Context;
    fn setProtocol(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn setHost(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn setPath(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn setUsername(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn setPassword(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn setAuthtype(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn setCredential(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn setOauthRefreshToken(_: auto, allocator: std.mem.Allocator, val: &[]u8): !void;
    fn toUrl(allocator: std.mem.Allocator): !([]u8)?;
    fn toPrompt(allocator: std.mem.Allocator, field: &[]u8): ![]u8;
    fn destructureUrlInPlace(_: auto, allocator: std.mem.Allocator, use_http_path: bool): !void;
    fn writeTo(allocator: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
    fn toBytes(allocator: std.mem.Allocator): ![]u8;
    fn fromBytes(allocator: std.mem.Allocator, input: &[]u8, options: ContextOptions): !Context;
}

export fn isSecretField(key: &[]u8): bool;
export fn validateField(key: &[]u8, value: &[]u8, protect_protocol: bool): !void;
export fn parseGitBool(val: &[]u8): bool?;
export union(enum) ProgramKind {
    builtin: void,
    external_name: []u8,
    external_path: []u8,
    external_shell_script: []u8,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !ProgramKind;
    fn isExternal(): bool;
}

export fn quoteSingle(allocator: std.mem.Allocator, input: &[]u8): ![]u8;
export fn isAbsolutePath(path: &[]u8): bool;
export class Program {
    kind: ProgramKind,
    stderr: bool,
    fn fromKind(kind: ProgramKind): Program;
    fn fromCustomDefinition(allocator: std.mem.Allocator, input: &[]u8): !Program;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !Program;
    fn suppressStderr(_: auto);
    fn formatCommandLine(allocator: std.mem.Allocator, git_program: &[]u8, action_arg: &[]u8): ![]u8;
    fn buildArgv(allocator: std.mem.Allocator, git_program: &[]u8, action_arg: &[]u8): ![][]u8;
}

export enum MainAction {
    get,
    store,
    erase,
    unknown
}

export class MainResult {
    action: MainAction,
    output: ([]u8)?,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn runHelperMain(allocator: std.mem.Allocator, arg: &[]u8, stdin_bytes: &[]u8, options: ContextOptions, handler: &(std.mem.Allocator, MainAction, &mut Context) => bool ! AnyErr): !MainResult;
export union(enum) Action {
    get: Context,
    store: []u8,
    erase: []u8,
    fn getForUrl(allocator: std.mem.Allocator, url_str: &[]u8): !Action;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn payload(): (&[]u8)?;
    fn context(): (&Context)?;
    fn contextMut(_: auto): (&mut Context)?;
    fn expectsOutput(): bool;
    fn asArg(is_external: bool): &[]u8;
}

export class NextAction {
    previous_output: []u8,
    options: ContextOptions,
    fn fromContext(allocator: std.mem.Allocator, ctx: Context): !NextAction;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn clone(allocator: std.mem.Allocator): !NextAction;
    fn toContext(allocator: std.mem.Allocator): !Context;
    fn store(allocator: std.mem.Allocator): !Action;
    fn erase(allocator: std.mem.Allocator): !Action;
}

export class HelperOutcome {
    username: ([]u8)?,
    password: ([]u8)?,
    authtype: ([]u8)?,
    credential: ([]u8)?,
    oauth_refresh_token: ([]u8)?,
    quit: bool,
    next: NextAction,
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn consumeCredentials(_: auto): Credentials?;
}

export class Outcome {
    credentials: Credentials,
    next: NextAction,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn helperOutcomeToResult(allocator: std.mem.Allocator, outcome_opt: &mut HelperOutcome?, action: Action): !Outcome?;
export enum PromptMode {
    disable,
    visible,
    hidden
}

export class PromptOptions {
    mode: PromptMode,
    fn disabled(): PromptOptions;
}

export class Cascade {
    programs: std.ArrayList(Program),
    stderr: bool,
    use_http_path: bool,
    context_options: ContextOptions,
    query_user_only: bool,
    fn default(): Cascade;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn platformBuiltin(allocator: std.mem.Allocator): ![]Program;
    fn addProgram(_: auto, allocator: std.mem.Allocator, program: Program): !void;
    fn setUseHttpPath(_: auto, toggle: bool);
    fn setQueryUserOnly(_: auto, toggle: bool);
    fn invokeWithHandler(_: auto, allocator: std.mem.Allocator, action: &mut Action, now_utc_seconds: i64, invoker: HelperInvokerFn): !Outcome?;
}

