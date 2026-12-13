// packages/rmcp/src/model_entities.cp — MCP Tools, Resources, Prompts, Content, Sampling, Elicitation, Skills & Tasks

const std = @import("std");

pub enum Role {
    User,
    Assistant,
}

pub enum ContentKind {
    Text,
    Image,
    Audio,
    Resource,
    ResourceLink,
}

pub struct Content {
    pub kind: ContentKind;
    pub text: []const u8;
    pub mime_type: []const u8;
    pub uri: []const u8;

    pub static fn textContent(s: []const u8): Content {
        return Content { kind: ContentKind.Text, text: s, mime_type: "text/plain", uri: "" };
    }
    pub static fn imageContent(data_b64: []const u8, mime: []const u8): Content {
        return Content { kind: ContentKind.Image, text: data_b64, mime_type: mime, uri: "" };
    }
    pub static fn resourceLink(uri: []const u8, mime: []const u8): Content {
        return Content { kind: ContentKind.ResourceLink, text: "", mime_type: mime, uri: uri };
    }
}

pub struct ToolAnnotations {
    pub title: ([]const u8)?;
    pub read_only_hint: bool;
    pub destructive_hint: bool;
    pub idempotent_hint: bool;
    pub open_world_hint: bool;

    pub static fn init(): ToolAnnotations {
        let a = std.mem.zeroes(ToolAnnotations);
        a.destructive_hint = true;
        a.open_world_hint = true;
        return a;
    }
}

pub struct Tool {
    pub tool_name: []const u8;
    pub description: []const u8;
    pub input_schema_json: []const u8;
    pub output_schema_json: ([]const u8)?;
    pub annotations: ToolAnnotations;

    pub static fn init(in_name: []const u8, desc: []const u8, schema: []const u8): Tool {
        return Tool {
            tool_name: in_name,
            description: desc,
            input_schema_json: schema,
            output_schema_json: null,
            annotations: ToolAnnotations.init(),
        };
    }
}

pub struct CallToolResult {
    pub contents: [8]Content;
    pub content_count: usize;
    pub is_error: bool;
    pub structured_json: ([]const u8)?;

    pub static fn success(text: []const u8): CallToolResult {
        let r = std.mem.zeroes(CallToolResult);
        r.contents[0] = Content.textContent(text);
        r.content_count = 1;
        r.is_error = false;
        return r;
    }

    pub static fn failure(msg: []const u8): CallToolResult {
        let r = std.mem.zeroes(CallToolResult);
        r.contents[0] = Content.textContent(msg);
        r.content_count = 1;
        r.is_error = true;
        return r;
    }

    pub fn firstText(): []const u8 {
        if (_.content_count == 0) { return ""; }
        return _.contents[0].text;
    }
}

pub struct Resource {
    pub uri: []const u8;
    pub res_name: []const u8;
    pub description: ([]const u8)?;
    pub mime_type: ([]const u8)?;
    pub content_text: []const u8;

    pub static fn init(uri: []const u8, in_name: []const u8, mime: []const u8, body: []const u8): Resource {
        return Resource {
            uri: uri,
            res_name: in_name,
            description: null,
            mime_type: mime,
            content_text: body,
        };
    }
}

pub struct PromptArgument {
    pub arg_name: []const u8;
    pub description: []const u8;
    pub required: bool;
}

pub struct Prompt {
    pub prompt_name: []const u8;
    pub description: []const u8;
    pub template_text: []const u8;
    pub arg_count: usize;

    pub static fn init(in_name: []const u8, desc: []const u8, tmpl: []const u8): Prompt {
        return Prompt { prompt_name: in_name, description: desc, template_text: tmpl, arg_count: 0 };
    }
}

pub enum ElicitationFieldType {
    String,
    Number,
    Integer,
    Boolean,
    Enum,
}

pub struct ElicitationField {
    pub field_name: []const u8;
    pub field_type: ElicitationFieldType;
    pub required: bool;
    pub description: []const u8;
}

pub struct ElicitationSchema {
    pub title: []const u8;
    pub fields: [16]ElicitationField;
    pub field_count: usize;

    pub static fn init(title: []const u8): ElicitationSchema {
        let s = std.mem.zeroes(ElicitationSchema);
        s.title = title;
        return s;
    }

    pub fn addField(*_, fname: []const u8, ftype: ElicitationFieldType, req: bool, desc: []const u8): bool {
        if (_.field_count >= 16) { return false; }
        _.fields[_.field_count] = ElicitationField { field_name: fname, field_type: ftype, required: req, description: desc };
        _.field_count += 1;
        return true;
    }
}

pub struct SkillDescriptor {
    pub skill_id: []const u8;
    pub title: []const u8;
    pub version: []const u8;
    pub summary: []const u8;

    pub static fn init(id: []const u8, title: []const u8, ver: []const u8, summary: []const u8): SkillDescriptor {
        return SkillDescriptor { skill_id: id, title: title, version: ver, summary: summary };
    }
}

pub enum TaskStatus {
    Working,
    InputRequired,
    Completed,
    Failed,
    Cancelled,
}

pub struct McpTask {
    pub task_id: u64;
    pub method: []const u8;
    pub status: TaskStatus;
    pub progress: f64;
    pub total: f64;
    pub result_text: []const u8;

    pub static fn init(id: u64, method: []const u8): McpTask {
        return McpTask { task_id: id, method: method, status: TaskStatus.Working, progress: 0.0, total: 100.0, result_text: "" };
    }

    pub fn complete(*_, res: []const u8) { _.status = TaskStatus.Completed; _.progress = _.total; _.result_text = res; }
    pub fn fail(*_, reason: []const u8) { _.status = TaskStatus.Failed; _.result_text = reason; }
    pub fn cancel(*_) { _.status = TaskStatus.Cancelled; }
    pub fn isTerminal(): bool {
        return _.status == TaskStatus.Completed || _.status == TaskStatus.Failed || _.status == TaskStatus.Cancelled;
    }
}
