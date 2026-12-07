// Lazy RGB/HSL channel container & patch descriptors (parity with npm khroma/src/channels/)
const std = @import("std");
import {
    clampR,
    clampG,
    clampB,
    clampH,
    clampS,
    clampL,
    clampA,
    hsl2rgbAll,
    rgb2hslAll,
    MAX_R,
    MAX_G,
    MAX_B,
    MAX_H,
    MAX_S,
    MAX_L,
    MAX_A,
} from "./utils.cp";

pub enum ChannelSpace {
    all,
    rgb,
    hsl,
}

pub enum ChannelKind {
    r,
    g,
    b,
    h,
    s,
    l,
    a,

    pub static fn parse(s: []const u8): ChannelKind? {
        if (s.len != 1) return null;
        const c = std.ascii.toLower(s[0]);
        if (c == 'r') return .r;
        if (c == 'g') return .g;
        if (c == 'b') return .b;
        if (c == 'h') return .h;
        if (c == 's') return .s;
        if (c == 'l') return .l;
        if (c == 'a') return .a;
        return null;
    }

    pub fn maxVal(): f64 {
        switch (_) {
            .r => return MAX_R,
            .g => return MAX_G,
            .b => return MAX_B,
            .h => return MAX_H,
            .s => return MAX_S,
            .l => return MAX_L,
            .a => return MAX_A,
        }
    }
}

pub struct ChannelPatch {
    pub r: f64? = null,
    pub g: f64? = null,
    pub b: f64? = null,
    pub h: f64? = null,
    pub s: f64? = null,
    pub l: f64? = null,
    pub a: f64? = null,
}

pub struct Channels {
    r_val: f64 = 0.0,
    g_val: f64 = 0.0,
    b_val: f64 = 0.0,
    h_val: f64 = 0.0,
    s_val: f64 = 0.0,
    l_val: f64 = 0.0,
    a_val: f64 = 1.0,
    has_rgb: bool = false,
    has_hsl: bool = false,
    space: ChannelSpace = .all,
    pub changed: bool = false,

    pub static fn fromRgba(r: f64, g: f64, b: f64, a: f64): Channels {
        return Channels {
            r_val: clampR(r),
            g_val: clampG(g),
            b_val: clampB(b),
            a_val: clampA(a),
            has_rgb: true,
            has_hsl: false,
            space: .rgb,
            changed: false,
        };
    }

    pub static fn fromHsla(h: f64, s: f64, l: f64, a: f64): Channels {
        return Channels {
            h_val: clampH(h),
            s_val: clampS(s),
            l_val: clampL(l),
            a_val: clampA(a),
            has_rgb: false,
            has_hsl: true,
            space: .hsl,
            changed: false,
        };
    }

    pub fn syncRgb(*_) {
        if (_.has_rgb && _.space != .hsl) return;
        const rgb = hsl2rgbAll(_.h_val, _.s_val, _.l_val);
        _.r_val = clampR(rgb.r);
        _.g_val = clampG(rgb.g);
        _.b_val = clampB(rgb.b);
        _.has_rgb = true;
        _.space = .all;
    }

    pub fn syncHsl(*_) {
        if (_.has_hsl && _.space != .rgb) return;
        const hsl = rgb2hslAll(_.r_val, _.g_val, _.b_val);
        _.h_val = clampH(hsl.h);
        _.s_val = clampS(hsl.s);
        _.l_val = clampL(hsl.l);
        _.has_hsl = true;
        _.space = .all;
    }

    pub fn getR(): f64 {
        if (_.has_rgb && _.space != .hsl) return _.r_val;
        return clampR(hsl2rgbAll(_.h_val, _.s_val, _.l_val).r);
    }

    pub fn getG(): f64 {
        if (_.has_rgb && _.space != .hsl) return _.g_val;
        return clampG(hsl2rgbAll(_.h_val, _.s_val, _.l_val).g);
    }

    pub fn getB(): f64 {
        if (_.has_rgb && _.space != .hsl) return _.b_val;
        return clampB(hsl2rgbAll(_.h_val, _.s_val, _.l_val).b);
    }

    pub fn getH(): f64 {
        if (_.has_hsl && _.space != .rgb) return _.h_val;
        return clampH(rgb2hslAll(_.r_val, _.g_val, _.b_val).h);
    }

    pub fn getS(): f64 {
        if (_.has_hsl && _.space != .rgb) return _.s_val;
        return clampS(rgb2hslAll(_.r_val, _.g_val, _.b_val).s);
    }

    pub fn getL(): f64 {
        if (_.has_hsl && _.space != .rgb) return _.l_val;
        return clampL(rgb2hslAll(_.r_val, _.g_val, _.b_val).l);
    }

    pub fn getA(): f64 {
        return _.a_val;
    }

    pub fn setR(*_, v: f64) {
        _.syncRgb();
        _.r_val = clampR(v);
        _.space = .rgb;
        _.has_hsl = false;
        _.changed = true;
    }

    pub fn setG(*_, v: f64) {
        _.syncRgb();
        _.g_val = clampG(v);
        _.space = .rgb;
        _.has_hsl = false;
        _.changed = true;
    }

    pub fn setB(*_, v: f64) {
        _.syncRgb();
        _.b_val = clampB(v);
        _.space = .rgb;
        _.has_hsl = false;
        _.changed = true;
    }

    pub fn setH(*_, v: f64) {
        _.syncHsl();
        _.h_val = clampH(v);
        _.space = .hsl;
        _.has_rgb = false;
        _.changed = true;
    }

    pub fn setS(*_, v: f64) {
        _.syncHsl();
        _.s_val = clampS(v);
        _.space = .hsl;
        _.has_rgb = false;
        _.changed = true;
    }

    pub fn setL(*_, v: f64) {
        _.syncHsl();
        _.l_val = clampL(v);
        _.space = .hsl;
        _.has_rgb = false;
        _.changed = true;
    }

    pub fn setA(*_, v: f64) {
        _.a_val = clampA(v);
        _.changed = true;
    }

    pub fn get(kind: ChannelKind): f64 {
        switch (kind) {
            .r => return _.getR(),
            .g => return _.getG(),
            .b => return _.getB(),
            .h => return _.getH(),
            .s => return _.getS(),
            .l => return _.getL(),
            .a => return _.getA(),
        }
    }

    pub fn set(*_, kind: ChannelKind, v: f64) {
        switch (kind) {
            .r => _.setR(v),
            .g => _.setG(v),
            .b => _.setB(v),
            .h => _.setH(v),
            .s => _.setS(v),
            .l => _.setL(v),
            .a => _.setA(v),
        }
    }

    pub fn adjust(*_, kind: ChannelKind, delta: f64) {
        const cur = _.get(kind);
        _.set(kind, cur + delta);
    }

    pub fn applyAdjust(*_, patch: ChannelPatch) {
        if (v := patch.r) _.adjust(.r, v);
        if (v := patch.g) _.adjust(.g, v);
        if (v := patch.b) _.adjust(.b, v);
        if (v := patch.h) _.adjust(.h, v);
        if (v := patch.s) _.adjust(.s, v);
        if (v := patch.l) _.adjust(.l, v);
        if (v := patch.a) _.adjust(.a, v);
    }

    pub fn applyChange(*_, patch: ChannelPatch) {
        if (v := patch.r) _.setR(v);
        if (v := patch.g) _.setG(v);
        if (v := patch.b) _.setB(v);
        if (v := patch.h) _.setH(v);
        if (v := patch.s) _.setS(v);
        if (v := patch.l) _.setL(v);
        if (v := patch.a) _.setA(v);
    }

    pub fn applyScale(*_, patch: ChannelPatch) {
        if (w := patch.r) {
            const cur = _.getR();
            const d = if (w > 0.0) (MAX_R - cur) * w / 100.0 else cur * w / 100.0;
            _.setR(cur + d);
        }
        if (w := patch.g) {
            const cur = _.getG();
            const d = if (w > 0.0) (MAX_G - cur) * w / 100.0 else cur * w / 100.0;
            _.setG(cur + d);
        }
        if (w := patch.b) {
            const cur = _.getB();
            const d = if (w > 0.0) (MAX_B - cur) * w / 100.0 else cur * w / 100.0;
            _.setB(cur + d);
        }
        if (w := patch.h) {
            const cur = _.getH();
            const d = if (w > 0.0) (MAX_H - cur) * w / 100.0 else cur * w / 100.0;
            _.setH(cur + d);
        }
        if (w := patch.s) {
            const cur = _.getS();
            const d = if (w > 0.0) (MAX_S - cur) * w / 100.0 else cur * w / 100.0;
            _.setS(cur + d);
        }
        if (w := patch.l) {
            const cur = _.getL();
            const d = if (w > 0.0) (MAX_L - cur) * w / 100.0 else cur * w / 100.0;
            _.setL(cur + d);
        }
        if (w := patch.a) {
            const cur = _.getA();
            const d = if (w > 0.0) (MAX_A - cur) * w / 100.0 else cur * w / 100.0;
            _.setA(cur + d);
        }
    }
}
