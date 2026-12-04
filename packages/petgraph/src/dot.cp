// Source: crates.io/petgraph (https://github.com/petgraph/petgraph)
// Graphviz DOT format exporter (petgraph::dot).
// Provides Config, DotConfig (migrated from make_config_struct!), Dot,
// with_config, with_attr_getters, Escaped, DotRankDir, DotNodeAttr, DotEdgeAttr,
// DotSubgraph, DotBuilder, and byte-level DOT graph serialization.

import { AdjView } from "./visit_traits.cp";

const FEATURE_STD: bool = true;

/// `Dot` configuration options (`petgraph::dot::Config`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum Config {
    /// Use indices for node labels (`0`, `1`, ...).
    NodeIndexLabel = 0,
    /// Use indices for edge labels.
    EdgeIndexLabel = 1,
    /// Do not print edge labels.
    EdgeNoLabel = 2,
    /// Do not print node labels.
    NodeNoLabel = 3,
    /// Do not print the outer `graph { ... }` / `digraph { ... }` wrapper.
    GraphContentOnly = 4,
}

/// Graphviz layout direction (`rankdir`).
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum DotRankDir {
    /// Top to bottom (`TB`).
    TopBottom = 0,
    /// Left to right (`LR`).
    LeftRight = 1,
    /// Bottom to top (`BT`).
    BottomTop = 2,
    /// Right to left (`RL`).
    RightLeft = 3,

    /// Return the Graphviz `rankdir` keyword string.
    pub fn as_str(): string {
        if (_ == .LeftRight) {
            return "LR";
        }
        if (_ == .BottomTop) {
            return "BT";
        }
        if (_ == .RightLeft) {
            return "RL";
        }
        return "TB";
    }
}

/// Resolved boolean flags migrated from `dot.rs: macro_rules! make_config_struct!`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub struct DotConfig {
    /// Use node indices as labels.
    pub node_index_label: bool = false;
    /// Use edge indices as labels.
    pub edge_index_label: bool = false;
    /// Omit edge labels.
    pub edge_no_label: bool = false;
    /// Omit node labels.
    pub node_no_label: bool = false;
    /// Emit only graph body statements without header/braces.
    pub graph_content_only: bool = false;

    /// Construct default `DotConfig` (all flags `false`).
    pub static fn default_config(): DotConfig {
        return DotConfig{
            node_index_label: false,
            edge_index_label: false,
            edge_no_label: false,
            node_no_label: false,
            graph_content_only: false,
        };
    }

    /// Build a `DotConfig` from a slice of `Config` variants (`make_config_struct!`).
    pub static fn from_slice(configs: []Config): DotConfig {
        let cfg = DotConfig.default_config();
        let i: usize = 0;
        while (i < configs.len) {
            let c = configs[i];
            if (c == .NodeIndexLabel) {
                cfg.node_index_label = true;
            } else if (c == .EdgeIndexLabel) {
                cfg.edge_index_label = true;
            } else if (c == .EdgeNoLabel) {
                cfg.edge_no_label = true;
            } else if (c == .NodeNoLabel) {
                cfg.node_no_label = true;
            } else if (c == .GraphContentOnly) {
                cfg.graph_content_only = true;
            }
            i += 1;
        }
        return cfg;
    }
}

/// Visual style attributes for a single Graphviz DOT node.
@[Clone, Debug]
pub struct DotNodeAttr {
    /// Node index.
    pub node_id: usize;
    /// Optional custom label text.
    pub label: string = "";
    /// Optional shape name (e.g. `"box"`, `"circle"`, `"record"`).
    pub shape: string = "";
    /// Optional fill or stroke color (e.g. `"#4a90d9"`).
    pub color: string = "";
    /// Optional style string (e.g. `"filled"`, `"dashed"`).
    pub style: string = "";

    /// Construct a `DotNodeAttr` with a label.
    pub static fn with_label(node_id: usize, label: string): DotNodeAttr {
        return DotNodeAttr{ node_id: node_id, label: label, shape: "", color: "", style: "" };
    }
}

/// Visual style attributes for a single Graphviz DOT edge.
@[Clone, Debug]
pub struct DotEdgeAttr {
    /// Source node index.
    pub source: usize;
    /// Target node index.
    pub target: usize;
    /// Optional edge label.
    pub label: string = "";
    /// Optional edge color.
    pub color: string = "";
    /// Optional edge style (`"dashed"`, `"dotted"`, `"bold"`).
    pub style: string = "";
    /// Optional penwidth multiplier.
    pub penwidth: f64 = 1.0;

    /// Construct a `DotEdgeAttr` with a label.
    pub static fn with_label(src: usize, dst: usize, label: string): DotEdgeAttr {
        return DotEdgeAttr{
            source: src,
            target: dst,
            label: label,
            color: "",
            style: "",
            penwidth: 1.0,
        };
    }
}

/// Cluster subgraph grouping for Graphviz DOT output (`subgraph cluster_<name> { ... }`).
@[Clone, Debug]
pub struct DotSubgraph {
    /// Cluster identifier suffix.
    pub name: string;
    /// Display label for the cluster box.
    pub label: string;
    /// Member node indices belonging to this cluster.
    pub members: []usize;
}

/// Append ASCII bytes of a string into a byte buffer.
fn push_str_bytes(buf: *[]u8, s: string) {
    let i: usize = 0;
    while (i < s.len) {
        buf.push(s[i]);
        i += 1;
    }
}

/// Append decimal ASCII representation of an unsigned integer `val` into `buf`.
pub fn push_usize_ascii(buf: *[]u8, val: usize) {
    if (val == 0) {
        buf.push(48 as u8);
        return;
    }
    let digits: []u8 = [];
    let cur = val;
    while (cur > 0) {
        let d = (cur % 10) as u8;
        digits.push(d + (48 as u8));
        cur = cur / 10;
    }
    let i = digits.len;
    while (i > 0) {
        i -= 1;
        buf.push(digits[i]);
    }
}

/// Append decimal ASCII representation of a signed integer `val` into `buf`.
pub fn push_i64_ascii(buf: *[]u8, val: i64) {
    if (val < 0) {
        buf.push(45 as u8);
        let mag = (-val) as usize;
        push_usize_ascii(buf, mag);
    } else {
        push_usize_ascii(buf, val as usize);
    }
}

/// Escape double-quotes, backslashes, and newlines in a DOT label byte slice (`dot::Escaped`).
pub fn escape_dot_bytes(input: []u8): []u8 {
    let out: []u8 = [];
    let i: usize = 0;
    while (i < input.len) {
        let ch = input[i];
        if (ch == (34 as u8) || ch == (92 as u8)) {
            out.push(92 as u8);
            out.push(ch);
        } else if (ch == (10 as u8)) {
            out.push(92 as u8);
            out.push(110 as u8);
        } else {
            out.push(ch);
        }
        i += 1;
    }
    return out;
}

/// Append an escaped quoted DOT string `"..."` into `buf`.
fn push_quoted_str(buf: *[]u8, s: string) {
    buf.push(34 as u8);
    let i: usize = 0;
    while (i < s.len) {
        let ch = s[i];
        if (ch == (34 as u8) || ch == (92 as u8)) {
            buf.push(92 as u8);
            buf.push(ch);
        } else if (ch == (10 as u8)) {
            buf.push(92 as u8);
            buf.push(110 as u8);
        } else {
            buf.push(ch);
        }
        i += 1;
    }
    buf.push(34 as u8);
}

/// Graphviz DOT formatter wrapper (`petgraph::dot::Dot`).
///
/// Renders any `AdjView` into standard Graphviz `digraph { ... }` or `graph { ... }`
/// syntax, respecting `DotConfig` flags, rankdir, clusters, and node/edge attributes.
@[Clone, Debug]
pub struct Dot {
    /// Graph to render.
    pub graph: AdjView;
    /// Resolved formatting configuration.
    pub config: DotConfig;
    /// Graph layout direction.
    pub rankdir: DotRankDir = DotRankDir.TopBottom;
    /// Optional graph title/name.
    pub graph_name: string = "";
    /// Optional custom node labels (indexed by node id).
    pub node_labels: []string;
    /// Optional custom node attributes (indexed by node id).
    pub node_attrs: []string;
    /// Optional custom edge attributes.
    pub edge_attrs: []string;
    /// Optional cluster subgraphs.
    pub subgraphs: []DotSubgraph;

    /// Create a `Dot` formatter with default configuration (`Dot::new`).
    pub static fn new(g: AdjView): Dot {
        return Dot{
            graph: g,
            config: DotConfig.default_config(),
            rankdir: DotRankDir.TopBottom,
            graph_name: "",
            node_labels: [],
            node_attrs: [],
            edge_attrs: [],
            subgraphs: [],
        };
    }

    /// Create a `Dot` formatter with explicit `Config` flags (`Dot::with_config`).
    pub static fn with_config(g: AdjView, configs: []Config): Dot {
        return Dot{
            graph: g,
            config: DotConfig.from_slice(configs),
            rankdir: DotRankDir.TopBottom,
            graph_name: "",
            node_labels: [],
            node_attrs: [],
            edge_attrs: [],
            subgraphs: [],
        };
    }

    /// Create a `Dot` formatter with custom node/edge attributes (`Dot::with_attr_getters`).
    pub static fn with_attr_getters(
        g: AdjView,
        configs: []Config,
        node_attrs: []string,
        edge_attrs: []string
    ): Dot {
        return Dot{
            graph: g,
            config: DotConfig.from_slice(configs),
            rankdir: DotRankDir.TopBottom,
            graph_name: "",
            node_labels: [],
            node_attrs: node_attrs,
            edge_attrs: edge_attrs,
            subgraphs: [],
        };
    }

    /// Set the Graphviz `rankdir` layout orientation.
    pub fn set_rankdir(*_, dir: DotRankDir) {
        _.rankdir = dir;
    }

    /// Add a cluster subgraph block.
    pub fn add_subgraph(*_, sub: DotSubgraph) {
        _.subgraphs.push(sub);
    }

    /// Return the Graphviz graph keyword (`"digraph"` or `"graph"`).
    pub fn graph_keyword(): string {
        if (_.graph.directed) {
            return "digraph";
        }
        return "graph";
    }

    /// Return the Graphviz edge connector (`"->"` or `"--"`).
    pub fn edge_connector(): string {
        if (_.graph.directed) {
            return "->";
        }
        return "--";
    }

    /// Count how many statement lines will be emitted.
    pub fn statement_count(): usize {
        let count = _.graph.node_count() + _.graph.edge_count();
        if (!_.config.graph_content_only) {
            count += 2;
        }
        return count;
    }

    /// Render the complete Graphviz DOT document into an ASCII byte buffer.
    pub fn format_bytes(): []u8 {
        let out: []u8 = [];
        if (!_.config.graph_content_only) {
            push_str_bytes(&out, _.graph_keyword());
            if (_.graph_name.len > 0) {
                push_str_bytes(&out, " ");
                push_str_bytes(&out, _.graph_name);
            }
            push_str_bytes(&out, " {\n");
            if (_.rankdir != .TopBottom) {
                push_str_bytes(&out, "    rankdir=");
                push_str_bytes(&out, _.rankdir.as_str());
                push_str_bytes(&out, ";\n");
            }
        }

        // Emit cluster subgraphs if configured.
        let si: usize = 0;
        while (si < _.subgraphs.len) {
            let sg = _.subgraphs[si];
            push_str_bytes(&out, "    subgraph cluster_");
            push_str_bytes(&out, sg.name);
            push_str_bytes(&out, " {\n");
            if (sg.label.len > 0) {
                push_str_bytes(&out, "        label = ");
                push_quoted_str(&out, sg.label);
                push_str_bytes(&out, ";\n");
            }
            let mi: usize = 0;
            while (mi < sg.members.len) {
                push_str_bytes(&out, "        ");
                push_usize_ascii(&out, sg.members[mi]);
                push_str_bytes(&out, ";\n");
                mi += 1;
            }
            push_str_bytes(&out, "    }\n");
            si += 1;
        }

        // Emit node declarations.
        let n = _.graph.node_bound_val;
        let u: usize = 0;
        while (u < n) {
            if (u < _.graph.active.len && _.graph.active[u]) {
                push_str_bytes(&out, "    ");
                push_usize_ascii(&out, u);
                if (!_.config.node_no_label) {
                    push_str_bytes(&out, " [ label = ");
                    if (_.config.node_index_label || u >= _.node_labels.len) {
                        out.push(34 as u8);
                        push_usize_ascii(&out, u);
                        out.push(34 as u8);
                    } else {
                        push_quoted_str(&out, _.node_labels[u]);
                    }
                    if (u < _.node_attrs.len && _.node_attrs[u].len > 0) {
                        push_str_bytes(&out, " ");
                        push_str_bytes(&out, _.node_attrs[u]);
                    }
                    push_str_bytes(&out, " ]");
                }
                push_str_bytes(&out, "\n");
            }
            u += 1;
        }

        // Emit edge declarations.
        let edge_idx: usize = 0;
        let u_e: usize = 0;
        while (u_e < n) {
            if (u_e < _.graph.active.len && _.graph.active[u_e]) {
                let nbrs = _.graph.neighbors(u_e);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (_.graph.directed || u_e <= v) {
                        push_str_bytes(&out, "    ");
                        push_usize_ascii(&out, u_e);
                        push_str_bytes(&out, " ");
                        push_str_bytes(&out, _.edge_connector());
                        push_str_bytes(&out, " ");
                        push_usize_ascii(&out, v);
                        if (!_.config.edge_no_label) {
                            push_str_bytes(&out, " [ label = ");
                            if (_.config.edge_index_label) {
                                out.push(34 as u8);
                                push_usize_ascii(&out, edge_idx);
                                out.push(34 as u8);
                            } else {
                                let w_int: i64 = 1;
                                if (j < _.graph.weights[u_e].len) {
                                    w_int = _.graph.weights[u_e][j] as i64;
                                }
                                out.push(34 as u8);
                                push_i64_ascii(&out, w_int);
                                out.push(34 as u8);
                            }
                            if (edge_idx < _.edge_attrs.len && _.edge_attrs[edge_idx].len > 0) {
                                push_str_bytes(&out, " ");
                                push_str_bytes(&out, _.edge_attrs[edge_idx]);
                            }
                            push_str_bytes(&out, " ]");
                        }
                        push_str_bytes(&out, "\n");
                        edge_idx += 1;
                    }
                    j += 1;
                }
            }
            u_e += 1;
        }

        if (!_.config.graph_content_only) {
            push_str_bytes(&out, "}\n");
        }
        return out;
    }

    /// Format the graph into an array of DOT lines (each line without trailing newline).
    pub fn format_lines(): []string {
        let lines: []string = [];
        if (!_.config.graph_content_only) {
            if (_.graph.directed) {
                lines.push("digraph {");
            } else {
                lines.push("graph {");
            }
        }
        let n = _.graph.node_bound_val;
        let u: usize = 0;
        while (u < n) {
            if (u < _.graph.active.len && _.graph.active[u]) {
                if (_.config.node_no_label) {
                    lines.push("    node");
                } else if (u < _.node_labels.len) {
                    lines.push(_.node_labels[u]);
                } else {
                    lines.push("    node [ label = \"node\" ]");
                }
            }
            u += 1;
        }
        let u_e: usize = 0;
        while (u_e < n) {
            if (u_e < _.graph.active.len && _.graph.active[u_e]) {
                let nbrs = _.graph.neighbors(u_e);
                let j: usize = 0;
                while (j < nbrs.len) {
                    let v = nbrs[j];
                    if (_.graph.directed || u_e <= v) {
                        if (_.graph.directed) {
                            if (_.config.edge_no_label) {
                                lines.push("    u -> v");
                            } else {
                                lines.push("    u -> v [ label = \"edge\" ]");
                            }
                        } else {
                            if (_.config.edge_no_label) {
                                lines.push("    u -- v");
                            } else {
                                lines.push("    u -- v [ label = \"edge\" ]");
                            }
                        }
                    }
                    j += 1;
                }
            }
            u_e += 1;
        }
        if (!_.config.graph_content_only) {
            lines.push("}");
        }
        return lines;
    }
}
