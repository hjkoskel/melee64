/*
 *  savefmt.js - a UQM64 saved game (game/save64.h): the file's header,
 *  its check, the zero-run packing, the slot list, and the block's
 *  fields by name (layout.js: game/save64f.h's lists).  Plain script:
 *  it defines the global SaveFmt from SAVEDIT_LAYOUT.
 *
 *  "uqmsave.N" (N = 0..5), a PRG file: the load address (2 bytes), the
 *  header (8: "US", the version, the program to go on in, the stored
 *  block's size, its Fletcher-16 sum), the game block (layout.js's
 *  size, cc65's layout: little-endian, no padding) packed: a zero run
 *  as 0 and its length, other bytes as they are (or as it is, if that
 *  is not smaller); then the worlds' list (game/worlds64.h): its size
 *  and its sum (2 words), the worlds the lander took nodes on, the
 *  oldest first, each the star's, planet's and orbit's key (2 bytes),
 *  which masks follow (1) and each mask (4).  The whole file at most
 *  layout.js's format.file_max bytes.  "uqmsaves", the slot list: the
 *  load address, "UI", the version, 6 records of 32 bytes (used, the
 *  date, where, the RU, the star's name).
 */

var SaveFmt = (function (L) {
    "use strict";

    var SV_HDR = 8, SV_VERSION = L.format.version, SV_SLOTS = 6, SV_REC = 32,
        LIST_HDR = L.format.list_hdr, FILE_MAX = L.format.file_max,
        WL_SCANS = L.format.wl_scans, WL_RAM = L.format.wl_ram,
        SV_INDEX_HDR = 3, SV_NAME_LEN = 22, NAME_SIZE = 16,
        GAME = L.size, SV_INDEX = 2 + SV_INDEX_HDR + SV_SLOTS * SV_REC;
    var PRG_HYPER = 3, PRG_SOLARSYS = 4, PRG_ORBIT = 5, PRG_COMM = 6;
    var RESUME = [PRG_HYPER, PRG_SOLARSYS, PRG_ORBIT, PRG_COMM];
    var STATUS = ["good", "not a saved game", "another version's",
                  "damaged (its sum or a name)", "nowhere to go on"];
    var AT = ["HyperSpace", "QuasiSpace", "a solar system", "the starbase"];
    var KSIZE = {U8: 1, S8: 1, B: 1, NAME: 1, U16: 2, S16: 2, U16A: 2,
                 U32: 4, S32: 4, U32A: 4};
    var STRUCT = {EV: "ev", FLEET: "fleet", VEL: "vel", STAR: "star",
                  ENC: "enc"};

    /* Fletcher-16 (save64.c sv_sum) */
    function sum(p) {
        var a = 0, b = 0, i;
        for (i = 0; i < p.length; i++) {
            a += p[i];
            if (a >= 255)
                a -= 255;
            b += a;
            if (b >= 255)
                b -= 255;
        }
        return a | b << 8;
    }

    /* sv_zpack: zero runs as 0, their length (1..255) */
    function zpack(game) {
        var out = [], i = 0, r;
        while (i < GAME) {
            if (game[i]) {
                if (out.length >= GAME - 1)
                    return game.slice();
                out.push(game[i++]);
                continue;
            }
            for (r = 0; i < GAME && !game[i] && r < 255; ++i)
                ++r;
            if (out.length >= GAME - 2)
                return game.slice();
            out.push(0, r);
        }
        return new Uint8Array(out);
    }

    /* sv_zunpack: the block, or null if it does not come out at GAME */
    function zunpack(p) {
        var game = new Uint8Array(GAME), o = 0, i = 0, r;
        if (p.length === GAME) {
            game.set(p);
            return game;
        }
        while (i < p.length) {
            if (p[i]) {
                if (o === GAME)
                    return null;
                game[o++] = p[i++];
                continue;
            }
            if (i + 1 >= p.length)
                return null;
            r = p[i + 1];
            i += 2;
            if (!r || r > GAME - o)
                return null;
            o += r;
        }
        return o === GAME ? game : null;
    }

    function word(p, i) {
        return p[i] | p[i + 1] << 8;
    }

    /* sv_check on a header and its unpacked block */
    function check(h, game) {
        var s;
        if (h[0] !== 0x55 || h[1] !== 0x53)
            return 1;
        if (h[2] !== SV_VERSION || word(h, 4) > GAME)
            return 2;
        s = sum(game);
        if (h[6] !== (s & 0xFF) || h[7] !== s >> 8)
            return 3;
        if (RESUME.indexOf(h[3]) < 0)
            return 4;
        if (game[GAME - NAME_SIZE - 1] || game[GAME - 1])
            return 3;
        return 0;
    }

    /* --- the worlds' list (game/worlds64.h) -------------------------- */

    /* a world's key: star 1..511, planet 1..16, orbit 1..8 (1 the
     * planet, 2.. its moons) */
    function wlKey(w) {
        return [w.star & 0xFF, w.star >> 8 & 1 | w.planet - 1 << 1 |
                w.orbit - 1 << 5];
    }

    /* the list's bytes (wl_check: whole entries, byte 2 only its mask
     * bits and not 0, no mask 0), as worlds [{star, planet, orbit, m:
     * [minerals, energy, life]}], or null */
    function wlDecode(p) {
        var out = [], i = 0, j, b, w;
        while (i < p.length) {
            if (p.length - i < 3 || !p[i + 2] || p[i + 2] & ~7)
                return null;
            w = {star: p[i] | (p[i + 1] & 1) << 8,
                 planet: (p[i + 1] >> 1 & 15) + 1, orbit: (p[i + 1] >> 5) + 1,
                 m: [0, 0, 0]};
            b = p[i + 2];
            i += 3;
            for (j = 0; j < WL_SCANS; j++)
                if (b >> j & 1) {
                    if (p.length - i < 4)
                        return null;
                    w.m[j] = (p[i] | p[i + 1] << 8 | p[i + 2] << 16 |
                              p[i + 3] << 24) >>> 0;
                    if (!w.m[j])
                        return null;
                    i += 4;
                }
            out.push(w);
        }
        return out;
    }

    /* worlds to the list's bytes (wl_make: a world with no mask has no
     * entry) */
    function wlEncode(worlds) {
        var out = [];
        worlds.forEach(function (w) {
            var k = wlKey(w), b = 0, j, v;
            for (j = 0; j < WL_SCANS; j++)
                if (w.m[j])
                    b |= 1 << j;
            if (!b)
                return;
            out.push(k[0], k[1], b);
            for (j = 0; j < WL_SCANS; j++)
                if ((v = w.m[j] >>> 0) !== 0)
                    out.push(v & 0xFF, v >>> 8 & 0xFF, v >>> 16 & 0xFF,
                             v >>> 24);
        });
        return new Uint8Array(out);
    }

    function wlSize(w) {
        return 3 + 4 * w.m.filter(function (v) { return v; }).length;
    }

    /* how many of the newest worlds a load puts in the RAM's list
     * (wl_tail: WL_RAM bytes) */
    function wlInRam(worlds) {
        var n = 0, b = 0, i, s;
        for (i = worlds.length - 1; i >= 0; i--) {
            s = wlSize(worlds[i]);
            if (s === 3)
                continue;
            if (b + s > WL_RAM)
                break;
            b += s;
            n++;
        }
        return n;
    }

    /* a "uqmsave.N" file read (sv_load): {load, version, prg, stored,
     * sum, game (null if it does not unpack), worlds (null if its list
     * does not read), status (0: good)} */
    function parseSave(f) {
        var h = f.subarray(2, 2 + SV_HDR), n, r = {}, t, ln, l;
        r.load = word(f, 0);
        r.version = h[2];
        r.prg = h[3];
        r.stored = n = word(h, 4);
        r.sum = word(h, 6);
        r.game = null;
        r.worlds = null;
        if (f.length < 2 + SV_HDR || h[0] !== 0x55 || h[1] !== 0x53)
            r.status = 1;
        else if (h[2] !== SV_VERSION || n > GAME)
            r.status = 2;
        else if (f.length < 2 + SV_HDR + n ||
                 !(r.game = zunpack(f.subarray(2 + SV_HDR, 2 + SV_HDR + n))))
            r.status = 3;
        else if ((r.status = check(h, r.game)) === 0) {
            /* sv_list: its size within the room, its sum, its entries */
            t = 2 + SV_HDR + n;
            ln = f.length >= t + LIST_HDR ? word(f, t) : -1;
            l = f.subarray(t + LIST_HDR, t + LIST_HDR + ln);
            if (ln < 0 || ln > FILE_MAX - (2 + SV_HDR + LIST_HDR) - n ||
                    l.length !== ln || sum(l) !== word(f, t + 2) ||
                    !(r.worlds = wlDecode(l)))
                r.status = 3;
        }
        return r;
    }

    /* the file of a block and its worlds, to go on in prg (sv_header
     * after sv_zpack, sv_list_header); an Error if it would be over
     * FILE_MAX bytes */
    function buildSave(game, prg, load, worlds) {
        var p = zpack(game), l = wlEncode(worlds || []),
            f = new Uint8Array(2 + SV_HDR + p.length + LIST_HDR + l.length),
            s = sum(game), ls = sum(l), t = 2 + SV_HDR + p.length;
        if (f.length > FILE_MAX)
            throw new Error("the worlds' list is " + l.length + " bytes: " +
                            "the file would be " + f.length + " bytes, " +
                            FILE_MAX + " at most");
        f[t] = l.length & 0xFF;
        f[t + 1] = l.length >> 8;
        f[t + 2] = ls & 0xFF;
        f[t + 3] = ls >> 8;
        f.set(l, t + LIST_HDR);
        load = load === undefined ? 0xE000 : load;
        f[0] = load & 0xFF;
        f[1] = load >> 8;
        f[2] = 0x55;
        f[3] = 0x53;
        f[4] = SV_VERSION;
        f[5] = prg;
        f[6] = p.length & 0xFF;
        f[7] = p.length >> 8;
        f[8] = s & 0xFF;
        f[9] = s >> 8;
        f.set(p, 2 + SV_HDR);
        return f;
    }

    /* the slot list: {ok (the game's own), load, recs: [{used, day,
     * month, year, where, ru, name}]}; none, or another's: all empty
     * (as the game reads it) */
    function parseIndex(f) {
        var r = {ok: false, load: 0xE000, recs: []}, i, p;
        if (f && f.length >= SV_INDEX && f[2] === 0x55 && f[3] === 0x49 &&
                f[4] === SV_VERSION) {
            r.ok = true;
            r.load = word(f, 0);
        }
        for (i = 0; i < SV_SLOTS; i++) {
            p = r.ok ? f.subarray(2 + SV_INDEX_HDR + SV_REC * i,
                                  2 + SV_INDEX_HDR + SV_REC * (i + 1))
                     : new Uint8Array(SV_REC);
            r.recs.push(recordOf(p));
        }
        return r;
    }

    function recordOf(p) {
        var name = "", i;
        for (i = 10; i < 10 + SV_NAME_LEN && p[i]; i++)
            name += String.fromCharCode(p[i]);
        return {used: p[0], day: p[1], month: p[2], year: word(p, 3),
                where: p[5], ru: (p[6] | p[7] << 8 | p[8] << 16 |
                                  p[9] << 24) >>> 0, name: name};
    }

    function recordBytes(r) {
        var p = new Uint8Array(SV_REC), i;
        p[0] = r.used ? 1 : 0;
        p[1] = r.day;
        p[2] = r.month;
        p[3] = r.year & 0xFF;
        p[4] = r.year >> 8;
        p[5] = r.where;
        for (i = 0; i < 4; i++)
            p[6 + i] = r.ru >>> 8 * i & 0xFF;
        for (i = 0; i < SV_NAME_LEN && i < r.name.length; i++)
            p[10 + i] = r.name.charCodeAt(i) & 0x7F;
        return p;
    }

    function buildIndex(ix) {
        var f = new Uint8Array(SV_INDEX), i;
        f[0] = ix.load & 0xFF;
        f[1] = ix.load >> 8;
        f[2] = 0x55;
        f[3] = 0x49;
        f[4] = SV_VERSION;
        for (i = 0; i < SV_SLOTS; i++)
            f.set(recordBytes(ix.recs[i]), 2 + SV_INDEX_HDR + SV_REC * i);
        return f;
    }

    /* --- the block's fields ------------------------------------------ */

    function fieldsOf(list) {
        return L[list].fields;
    }

    function find(list, name) {
        var f = fieldsOf(list), i;
        for (i = 0; i < f.length; i++)
            if (f[i].name === name)
                return f[i];
        throw new Error("no field " + list + "." + name);
    }

    function elemSize(kind) {
        return STRUCT[kind] ? L[STRUCT[kind]].size : KSIZE[kind];
    }

    /* a value of a kind at off (a scalar kind; arrays' elements: U8 for
     * B and NAME, U16, U32) */
    function get(g, off, kind) {
        switch (kind) {
        case "U8": case "B": case "NAME":
            return g[off];
        case "S8":
            return g[off] << 24 >> 24;
        case "U16": case "U16A":
            return word(g, off);
        case "S16":
            return word(g, off) << 16 >> 16;
        case "U32": case "U32A":
            return (g[off] | g[off + 1] << 8 | g[off + 2] << 16 |
                    g[off + 3] << 24) >>> 0;
        case "S32":
            return g[off] | g[off + 1] << 8 | g[off + 2] << 16 |
                   g[off + 3] << 24;
        }
        throw new Error("no kind " + kind);
    }

    function set(g, off, kind, v) {
        var n = KSIZE[kind], i;
        v = Number(v);
        if (!isFinite(v))
            v = 0;
        v = Math.trunc(v);
        for (i = 0; i < n; i++)
            g[off + i] = (n === 4 ? v >>> 8 * i : v >> 8 * i) & 0xFF;
    }

    /* "fleet[3].loc_x", "state[5]", "day_index": {off, kind, count} */
    function at(path) {
        var list = "game", off = 0, parts = path.split("."), i, m, f;
        for (i = 0; i < parts.length; i++) {
            m = /^(\w+)(?:\[(\d+)\])?$/.exec(parts[i]);
            if (!m)
                throw new Error("bad path " + path);
            f = find(list, m[1]);
            off += f.off;
            if (m[2] !== undefined) {
                if (+m[2] >= f.count)
                    throw new Error(path + ": past the end");
                off += +m[2] * elemSize(f.kind);
            }
            if (STRUCT[f.kind])
                list = STRUCT[f.kind];
            else
                return {off: off, kind: f.kind, count: m[2] !== undefined
                        ? 1 : f.count};
        }
        throw new Error(path + " is a struct");
    }

    function getPath(g, path) {
        var a = at(path);
        return get(g, a.off, a.kind);
    }

    function setPath(g, path, v) {
        var a = at(path);
        set(g, a.off, a.kind, v);
    }

    /* a name (NAME: cc65's PETSCII) or a text (B: ASCII), NUL-ended */
    function getText(g, path) {
        var a = at(path), s = "", i, c;
        for (i = 0; i < a.count; i++) {
            c = g[a.off + i];
            if (!c)
                break;
            if (a.kind === "NAME")
                c = c >= 0xC1 && c <= 0xDA ? c - 0x80
                    : c >= 0x41 && c <= 0x5A ? c + 0x20 : c;
            s += String.fromCharCode(c);
        }
        return s;
    }

    /* a text written: at most count - 1 characters, the rest NULs */
    function setText(g, path, text) {
        var a = at(path), i, c;
        for (i = 0; i < a.count; i++) {
            c = i < a.count - 1 && i < text.length ? text.charCodeAt(i) &
                0x7F : 0;
            if (a.kind === "NAME")
                c = c >= 0x41 && c <= 0x5A ? c + 0x80
                    : c >= 0x61 && c <= 0x7A ? c - 0x20 : c;
            g[a.off + i] = c;
        }
    }

    /* the game state flags (gstate64.c getGameState, setGameState):
     * bits start .. start + n - 1, the first the value's lowest */
    var STATE = find("game", "state").off;

    function getFlag(g, start, n) {
        var v = 0, i, b;
        for (i = 0; i < n; i++) {
            b = start + i;
            v |= (g[STATE + (b >> 3)] >> (b & 7) & 1) << i;
        }
        return v >>> 0;
    }

    function setFlag(g, start, n, v) {
        var i, b;
        for (i = 0; i < n; i++) {
            b = start + i;
            if (v >> i & 1)
                g[STATE + (b >> 3)] |= 1 << (b & 7);
            else
                g[STATE + (b >> 3)] &= ~(1 << (b & 7)) & 0xFF;
        }
    }

    function flag(name) {
        var f = L.flags, i;
        for (i = 0; i < f.length; i++)
            if (f[i][0] === name)
                return f[i];
        throw new Error("no flag " + name);
    }

    /* the slot list's record of a game (save64.c sv_record) */
    function recordFromGame(g, prg) {
        var r = {used: 1, day: getPath(g, "day_index"),
                 month: getPath(g, "month_index"),
                 year: getPath(g, "year_index"), ru: getPath(g, "res_units"),
                 name: ""}, side = flag("ARILOU_SPACE_SIDE"), pre;
        if (prg === PRG_COMM)
            r.where = 3;
        else if (prg === PRG_HYPER)
            r.where = getFlag(g, side[1], side[2]) >= 2 ? 1 : 0;
        else {
            r.where = 2;
            pre = getText(g, "star_pre");
            r.name = ((pre ? pre + " " : "") + getText(g, "star_name"))
                .slice(0, SV_NAME_LEN);
        }
        return r;
    }

    /* every value as svlayout --dump prints it ("path=v" lines) */
    function dump(g) {
        var out = [];
        function walk(list, base, prefix) {
            fieldsOf(list).forEach(function (f) {
                var p = prefix + "." + f.name, off = base + f.off, i, c,
                    es = elemSize(f.kind);
                if (STRUCT[f.kind]) {
                    for (i = 0; i < f.count; i++)
                        walk(STRUCT[f.kind], off + i * es,
                             p + "[" + i + "]");
                } else if (f.kind === "B" || f.kind === "NAME" ||
                           f.kind === "U16A" || f.kind === "U32A") {
                    for (i = 0; i < f.count; i++) {
                        c = get(g, off + i * es, f.kind);
                        if (f.kind === "NAME")
                            c = c >= 0xC1 && c <= 0xDA ? c - 0x80
                                : c >= 0x41 && c <= 0x5A ? c + 0x20 : c;
                        out.push(p + "[" + i + "]=" + c);
                    }
                } else {
                    out.push(p + "=" + get(g, off, f.kind));
                }
            });
        }
        walk("game", 0, "");
        return out;
    }

    return {
        GAME: GAME, SLOTS: SV_SLOTS, NAME_LEN: SV_NAME_LEN, STATUS: STATUS,
        AT: AT, RESUME: RESUME, PRG_HYPER: PRG_HYPER, PRG_COMM: PRG_COMM,
        sum: sum, zpack: zpack, zunpack: zunpack, check: check,
        parseSave: parseSave, buildSave: buildSave,
        parseIndex: parseIndex, buildIndex: buildIndex,
        recordFromGame: recordFromGame, at: at, get: get, set: set,
        getPath: getPath, setPath: setPath, getText: getText,
        setText: setText, getFlag: getFlag, setFlag: setFlag, flag: flag,
        elemSize: elemSize, STRUCT: STRUCT, dump: dump,
        wlKey: wlKey, wlDecode: wlDecode, wlEncode: wlEncode,
        wlSize: wlSize, wlInRam: wlInRam, FILE_MAX: FILE_MAX,
        WL_RAM: WL_RAM, LIST_HDR: LIST_HDR,
        saveName: function (slot) { return "uqmsave." + slot; },
        INDEX_NAME: "uqmsaves"
    };
}(typeof SAVEDIT_LAYOUT !== "undefined" ? SAVEDIT_LAYOUT
  : require("./layout.js")));

if (typeof module !== "undefined")
    module.exports = SaveFmt;
