// Fluent option builders for Docker Image & Build Engine API operations.
// Mirrors `bollard::query_parameters::*Image*OptionsBuilder` and `BuildImageOptionsBuilder`.

const std = @import("std");
import { FilterEntry, StringPair } from "./docker_types.cp";
import {
    BuilderVersion,
    ListImagesOptions,
    CreateImageOptions,
    PruneImagesOptions,
    SearchImagesOptions,
    RemoveImageOptions,
    TagImageOptions,
    PushImageOptions,
    CommitContainerOptions,
    BuildImageOptions,
    PruneBuildOptions,
    ExportImagesOptions,
    ImportImageOptions,
} from "./image_opts.cp";

/// Fluent builder for `ListImagesOptions`.
pub struct ListImagesOptionsBuilder {
    pub opts: ListImagesOptions = ListImagesOptions {},

    pub static fn init(): ListImagesOptionsBuilder {
        return ListImagesOptionsBuilder {};
    }

    pub fn all(val: bool): ListImagesOptionsBuilder {
        let next = ListImagesOptionsBuilder { opts: _.opts };
        next.opts.all = val;
        return next;
    }

    pub fn filters(val: []const FilterEntry): ListImagesOptionsBuilder {
        let next = ListImagesOptionsBuilder { opts: _.opts };
        next.opts.filters = val;
        return next;
    }

    pub fn sharedSize(val: bool): ListImagesOptionsBuilder {
        let next = ListImagesOptionsBuilder { opts: _.opts };
        next.opts.shared_size = val;
        return next;
    }

    pub fn digests(val: bool): ListImagesOptionsBuilder {
        let next = ListImagesOptionsBuilder { opts: _.opts };
        next.opts.digests = val;
        return next;
    }

    pub fn manifests(val: bool): ListImagesOptionsBuilder {
        let next = ListImagesOptionsBuilder { opts: _.opts };
        next.opts.manifests = val;
        return next;
    }

    pub fn build(): ListImagesOptions {
        return _.opts;
    }
}

/// Fluent builder for `CreateImageOptions`.
pub struct CreateImageOptionsBuilder {
    pub opts: CreateImageOptions = CreateImageOptions {},

    pub static fn init(): CreateImageOptionsBuilder {
        return CreateImageOptionsBuilder {};
    }

    pub fn fromImage(val: []const u8): CreateImageOptionsBuilder {
        let next = CreateImageOptionsBuilder { opts: _.opts };
        next.opts.from_image = val;
        return next;
    }

    pub fn fromSrc(val: []const u8): CreateImageOptionsBuilder {
        let next = CreateImageOptionsBuilder { opts: _.opts };
        next.opts.from_src = val;
        return next;
    }

    pub fn repo(val: []const u8): CreateImageOptionsBuilder {
        let next = CreateImageOptionsBuilder { opts: _.opts };
        next.opts.repo = val;
        return next;
    }

    pub fn tag(val: []const u8): CreateImageOptionsBuilder {
        let next = CreateImageOptionsBuilder { opts: _.opts };
        next.opts.tag = val;
        return next;
    }

    pub fn message(val: []const u8): CreateImageOptionsBuilder {
        let next = CreateImageOptionsBuilder { opts: _.opts };
        next.opts.message = val;
        return next;
    }

    pub fn changes(val: []const []const u8): CreateImageOptionsBuilder {
        let next = CreateImageOptionsBuilder { opts: _.opts };
        next.opts.changes = val;
        return next;
    }

    pub fn platform(val: []const u8): CreateImageOptionsBuilder {
        let next = CreateImageOptionsBuilder { opts: _.opts };
        next.opts.platform = val;
        return next;
    }

    pub fn build(): CreateImageOptions {
        return _.opts;
    }
}

/// Fluent builder for `SearchImagesOptions`.
pub struct SearchImagesOptionsBuilder {
    pub opts: SearchImagesOptions,

    pub static fn init(term: []const u8): SearchImagesOptionsBuilder {
        return SearchImagesOptionsBuilder {
            opts: SearchImagesOptions { term: term },
        };
    }

    pub fn limit(val: i64): SearchImagesOptionsBuilder {
        let next = SearchImagesOptionsBuilder { opts: _.opts };
        next.opts.limit = val;
        return next;
    }

    pub fn filters(val: []const FilterEntry): SearchImagesOptionsBuilder {
        let next = SearchImagesOptionsBuilder { opts: _.opts };
        next.opts.filters = val;
        return next;
    }

    pub fn build(): SearchImagesOptions {
        return _.opts;
    }
}

/// Fluent builder for `RemoveImageOptions`.
pub struct RemoveImageOptionsBuilder {
    pub opts: RemoveImageOptions = RemoveImageOptions {},

    pub static fn init(): RemoveImageOptionsBuilder {
        return RemoveImageOptionsBuilder {};
    }

    pub fn force(val: bool): RemoveImageOptionsBuilder {
        let next = RemoveImageOptionsBuilder { opts: _.opts };
        next.opts.force = val;
        return next;
    }

    pub fn noprune(val: bool): RemoveImageOptionsBuilder {
        let next = RemoveImageOptionsBuilder { opts: _.opts };
        next.opts.noprune = val;
        return next;
    }

    pub fn platforms(val: []const []const u8): RemoveImageOptionsBuilder {
        let next = RemoveImageOptionsBuilder { opts: _.opts };
        next.opts.platforms = val;
        return next;
    }

    pub fn build(): RemoveImageOptions {
        return _.opts;
    }
}

/// Fluent builder for `TagImageOptions`.
pub struct TagImageOptionsBuilder {
    pub opts: TagImageOptions,

    pub static fn init(repo: []const u8): TagImageOptionsBuilder {
        return TagImageOptionsBuilder {
            opts: TagImageOptions { repo: repo },
        };
    }

    pub fn tag(val: []const u8): TagImageOptionsBuilder {
        let next = TagImageOptionsBuilder { opts: _.opts };
        next.opts.tag = val;
        return next;
    }

    pub fn build(): TagImageOptions {
        return _.opts;
    }
}

/// Fluent builder for `PushImageOptions`.
pub struct PushImageOptionsBuilder {
    pub opts: PushImageOptions = PushImageOptions {},

    pub static fn init(): PushImageOptionsBuilder {
        return PushImageOptionsBuilder {};
    }

    pub fn tag(val: []const u8): PushImageOptionsBuilder {
        let next = PushImageOptionsBuilder { opts: _.opts };
        next.opts.tag = val;
        return next;
    }

    pub fn platform(val: []const u8): PushImageOptionsBuilder {
        let next = PushImageOptionsBuilder { opts: _.opts };
        next.opts.platform = val;
        return next;
    }

    pub fn build(): PushImageOptions {
        return _.opts;
    }
}

/// Fluent builder for `CommitContainerOptions`.
pub struct CommitContainerOptionsBuilder {
    pub opts: CommitContainerOptions,

    pub static fn init(container: []const u8): CommitContainerOptionsBuilder {
        return CommitContainerOptionsBuilder {
            opts: CommitContainerOptions { container: container },
        };
    }

    pub fn repo(val: []const u8): CommitContainerOptionsBuilder {
        let next = CommitContainerOptionsBuilder { opts: _.opts };
        next.opts.repo = val;
        return next;
    }

    pub fn tag(val: []const u8): CommitContainerOptionsBuilder {
        let next = CommitContainerOptionsBuilder { opts: _.opts };
        next.opts.tag = val;
        return next;
    }

    pub fn comment(val: []const u8): CommitContainerOptionsBuilder {
        let next = CommitContainerOptionsBuilder { opts: _.opts };
        next.opts.comment = val;
        return next;
    }

    pub fn author(val: []const u8): CommitContainerOptionsBuilder {
        let next = CommitContainerOptionsBuilder { opts: _.opts };
        next.opts.author = val;
        return next;
    }

    pub fn pause(val: bool): CommitContainerOptionsBuilder {
        let next = CommitContainerOptionsBuilder { opts: _.opts };
        next.opts.pause = val;
        return next;
    }

    pub fn changes(val: []const u8): CommitContainerOptionsBuilder {
        let next = CommitContainerOptionsBuilder { opts: _.opts };
        next.opts.changes = val;
        return next;
    }

    pub fn build(): CommitContainerOptions {
        return _.opts;
    }
}

/// Fluent builder for `BuildImageOptions`.
pub struct BuildImageOptionsBuilder {
    pub opts: BuildImageOptions = BuildImageOptions {},

    pub static fn init(): BuildImageOptionsBuilder {
        return BuildImageOptionsBuilder {};
    }

    pub fn dockerfile(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.dockerfile = val;
        return next;
    }

    pub fn tag(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.t = val;
        return next;
    }

    pub fn extraHosts(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.extra_hosts = val;
        return next;
    }

    pub fn remote(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.remote = val;
        return next;
    }

    pub fn quiet(val: bool): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.q = val;
        return next;
    }

    pub fn nocache(val: bool): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.nocache = val;
        return next;
    }

    pub fn cachefrom(val: []const []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.cachefrom = val;
        return next;
    }

    pub fn pull(val: bool): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.pull = val;
        return next;
    }

    pub fn rm(val: bool): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.rm = val;
        return next;
    }

    pub fn forcerm(val: bool): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.forcerm = val;
        return next;
    }

    pub fn memory(val: i64): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.memory = val;
        return next;
    }

    pub fn buildargs(val: []const StringPair): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.buildargs = val;
        return next;
    }

    pub fn labels(val: []const StringPair): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.labels = val;
        return next;
    }

    pub fn networkmode(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.networkmode = val;
        return next;
    }

    pub fn platform(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.platform = val;
        return next;
    }

    pub fn target(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.target = val;
        return next;
    }

    pub fn outputs(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.outputs = val;
        return next;
    }

    pub fn version(val: BuilderVersion): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.version = val;
        return next;
    }

    pub fn session(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.session = val;
        return next;
    }

    pub fn buildid(val: []const u8): BuildImageOptionsBuilder {
        let next = BuildImageOptionsBuilder { opts: _.opts };
        next.opts.buildid = val;
        return next;
    }

    pub fn build(): BuildImageOptions {
        return _.opts;
    }
}

/// Fluent builder for `PruneBuildOptions`.
pub struct PruneBuildOptionsBuilder {
    pub opts: PruneBuildOptions = PruneBuildOptions {},

    pub static fn init(): PruneBuildOptionsBuilder {
        return PruneBuildOptionsBuilder {};
    }

    pub fn keepStorage(bytes: i64): PruneBuildOptionsBuilder {
        let next = PruneBuildOptionsBuilder { opts: _.opts };
        next.opts.keep_storage = bytes;
        return next;
    }

    pub fn all(val: bool): PruneBuildOptionsBuilder {
        let next = PruneBuildOptionsBuilder { opts: _.opts };
        next.opts.all = val;
        return next;
    }

    pub fn filters(val: []const FilterEntry): PruneBuildOptionsBuilder {
        let next = PruneBuildOptionsBuilder { opts: _.opts };
        next.opts.filters = val;
        return next;
    }

    pub fn build(): PruneBuildOptions {
        return _.opts;
    }
}

/// Fluent builder for `ImportImageOptions`.
pub struct ImportImageOptionsBuilder {
    pub opts: ImportImageOptions = ImportImageOptions {},

    pub static fn init(): ImportImageOptionsBuilder {
        return ImportImageOptionsBuilder {};
    }

    pub fn quiet(val: bool): ImportImageOptionsBuilder {
        let next = ImportImageOptionsBuilder { opts: _.opts };
        next.opts.quiet = val;
        return next;
    }

    pub fn platform(val: []const []const u8): ImportImageOptionsBuilder {
        let next = ImportImageOptionsBuilder { opts: _.opts };
        next.opts.platform = val;
        return next;
    }

    pub fn build(): ImportImageOptions {
        return _.opts;
    }
}
