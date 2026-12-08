// packages/epaint/src/shape_transform.cp — In-place color adjustment across Shape trees (epaint::shape_transform)
import { Color32 } from "../../ecolor/src/index.cp";
import { ColorMode } from "./color.cp";
import { Shape } from "./shapes/shape.cp";

/// Callback signature for adjusting a `Color32` in-place.
pub type AdjustColorFn = fn (color: *Color32) void;

/// Recursively apply `adjust_color` to all colors in a `Shape` tree.
pub fn adjustColors(shape: *Shape, adjust_color: AdjustColorFn) {
    switch (shape.*) {
        .Noop, .Callback, .Clear => {},
        .Vec *list => {
            for (*s of list.items) {
                adjustColors(s, adjust_color);
            }
        },
        .LineSegment *l => {
            adjust_color(&l.stroke.color);
        },
        .Path *p => {
            adjust_color(&p.fill);
            adjustColorMode(&p.stroke.color, adjust_color);
        },
        .QuadraticBezier *q => {
            adjust_color(&q.fill);
            adjustColorMode(&q.stroke.color, adjust_color);
        },
        .CubicBezier *c => {
            adjust_color(&c.fill);
            adjustColorMode(&c.stroke.color, adjust_color);
        },
        .Band *b => {
            adjust_color(&b.fill);
            adjust_color(&b.stroke.color);
        },
        .Circle *c => {
            adjust_color(&c.fill);
            adjust_color(&c.stroke.color);
        },
        .Ellipse *e => {
            adjust_color(&e.fill);
            adjust_color(&e.stroke.color);
        },
        .Rect *r => {
            adjust_color(&r.fill);
            adjust_color(&r.stroke.color);
        },
        .Text *t => {
            adjust_color(&t.underline.color);
            adjust_color(&t.fallback_color);
            if (t.override_text_color != null) {
                let c = t.override_text_color.?;
                adjust_color(&c);
                t.override_text_color = c;
            }
            for (*pr of t.galley.rows.items) {
                for (*v of pr.row.visuals.mesh.vertices.items) {
                    adjust_color(&v.color);
                }
            }
        },
        .Mesh *m => {
            for (*v of m.vertices.items) {
                adjust_color(&v.color);
            }
        },
    }
}

fn adjustColorMode(mode: *ColorMode, adjust_color: AdjustColorFn) {
    switch (mode.*) {
        .Solid *c => adjust_color(c),
        .UV => {},
    }
}

/// Multiply opacity of every color in `shape` by `factor` in gamma space.
pub fn multiplyOpacity(shape: *Shape, factor: f32) {
    switch (shape.*) {
        .Noop, .Callback, .Clear => {},
        .Vec *list => {
            for (*s of list.items) multiplyOpacity(&s, factor);
        },
        .LineSegment *l => { l.stroke.color = l.stroke.color.gammaMultiply(factor); },
        .Path *p => {
            p.fill = p.fill.gammaMultiply(factor);
            switch (p.stroke.color) {
                .Solid *c => { c.* = c.*.gammaMultiply(factor); },
                .UV => {},
            }
        },
        .QuadraticBezier *q => {
            q.fill = q.fill.gammaMultiply(factor);
            switch (q.stroke.color) {
                .Solid *c => { c.* = c.*.gammaMultiply(factor); },
                .UV => {},
            }
        },
        .CubicBezier *c => {
            c.fill = c.fill.gammaMultiply(factor);
            switch (c.stroke.color) {
                .Solid *col => { col.* = col.*.gammaMultiply(factor); },
                .UV => {},
            }
        },
        .Band *b => {
            b.fill = b.fill.gammaMultiply(factor);
            b.stroke.color = b.stroke.color.gammaMultiply(factor);
        },
        .Circle *c => {
            c.fill = c.fill.gammaMultiply(factor);
            c.stroke.color = c.stroke.color.gammaMultiply(factor);
        },
        .Ellipse *e => {
            e.fill = e.fill.gammaMultiply(factor);
            e.stroke.color = e.stroke.color.gammaMultiply(factor);
        },
        .Rect *r => {
            r.fill = r.fill.gammaMultiply(factor);
            r.stroke.color = r.stroke.color.gammaMultiply(factor);
        },
        .Text *t => {
            t.opacity_factor *= factor;
        },
        .Mesh *m => {
            for (*v of m.vertices.items) {
                v.color = v.color.gammaMultiply(factor);
            }
        },
    }
}
